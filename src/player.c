// player.c: plays a MOD tune. How a tracker keeps time, and what a cell does: player.h.

#include "player.h"

#include <string.h>

#include "pitch.h"
#include "ram.h"

// How many pairs of numbers are mixed at a time: a small workspace on the stack.
#define PIECE 64

// Works out how many numbers a tick lasts: ticks a second = tempo x 2 / 5, so
// numbers in a tick = rate x 5 / (tempo x 2). Any fraction is dropped.
static void __not_in_flash_func(set_tempo)(player_t *player, int tempo) {
    player->tempo = tempo;
    player->tick_numbers = player->rate * 5 / ((uint32_t)tempo * 2);
    if (player->tick_numbers == 0) {
        player->tick_numbers = 1;
    }
}

void __not_in_flash_func(player_start)(player_t *player, const mod_t *mod, uint32_t rate) {
    memset(player, 0, sizeof *player);
    player->mod = mod;
    player->rate = rate;
    player->speed = PLAYER_SPEED;
    set_tempo(player, PLAYER_TEMPO);
    // left_in_tick is 0, so the first number asked for begins the first row's first tick.
    player->tick = -1;
    player->jump_to = -1;
    player->break_to = -1;
    player->loop_to = -1;

    // The treble filter's strength for this rate (see soften, below): w = 2 x pi x 3,275 / rate
    // is how far the filter's turning point is along the way to the rate, and w / (1 + w) is
    // the share of each new number let through. Both are kept times 65,536.
    uint64_t w = 1348563046ull / rate;   // 2 x pi x 3,275 x 65,536, over the rate
    player->filter_share = (uint32_t)(w * 65536 / (65536 + w));
}

// Half a wave (the upward hump), drawn as 32 heights from 0 up to 255 and back: the shape a vibrato
// or a tremolo wobbles by. (The Amiga's trackers carried this same table: working out a
// sine was far too slow for a 7 MHz processor, and looking one up is still the quick way.)
static const uint8_t wave[32] = {
    0,   24,  49,  74,  97,  120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253,
    255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97,  74,  49,  24,
};

// How far the wobble has swung at this place in its wave: 0 to 63 is once round, the second
// half being the first upside down. The answer runs from -255 to 255.
//
// shape (set by E4y and E7y) picks the wave: 0 the smooth one above, 1 a ramp (a sawtooth:
// a steady climb then a sudden drop), 2 or 3 a square (flat out one way, then the other).
static int __not_in_flash_func(swing)(uint8_t place, uint8_t shape) {
    int height;
    switch (shape & 3) {
    case 0:
        height = wave[place & 31];
        break;
    case 1:
        height = (place & 31) * 8;
        if (place & 32) {
            height = 255 - height;
        }
        break;
    default:
        height = 255;
        break;
    }
    return (place & 32) ? -height : height;
}

// The channel's sample, or NULL if no sample has been named on it yet.
static const mod_sample_t *__not_in_flash_func(sample_of)(const player_t *player, int channel) {
    return player->sample[channel] != 0 ? &player->mod->samples[player->sample[channel] - 1] : NULL;
}

// Strikes a note: the channel's sample starts again from its beginning. The volume is the
// channel's, not the sample's own (that is only wanted when a cell names the sample), and
// any wobble starts again from the middle of its swing.
static void __not_in_flash_func(strike)(player_t *player, int channel) {
    voice_start(&player->voices[channel], sample_of(player, channel));
    // (Unless E4y or E7y, with 4 added to the shape, said to let the wobble run on.)
    if ((player->vibrato_shape[channel] & 4) == 0) {
        player->vibrato_place[channel] = 0;
    }
    if ((player->tremolo_shape[channel] & 4) == 0) {
        player->tremolo_place[channel] = 0;
    }
}

// Keeps a volume within 0 to 64.
static uint8_t __not_in_flash_func(volume_within)(int volume) {
    return (uint8_t)(volume < 0 ? 0 : volume > MOD_VOLUME ? MOD_VOLUME : volume);
}

// Keeps a period within the highest and lowest notes.
static uint16_t __not_in_flash_func(period_within)(int period) {
    return (uint16_t)(period < PITCH_HIGHEST ? PITCH_HIGHEST : period > PITCH_LOWEST ? PITCH_LOWEST : period);
}

// A row's first tick: reads the row's four cells and does what they say.
static void __not_in_flash_func(play_row)(player_t *player) {
    const mod_t *mod = player->mod;
    int pattern = mod->order[player->position];
    for (int channel = 0; channel < MOD_CHANNELS; channel++) {
        mod_note_t note = mod_note(mod, pattern, player->row, channel);
        voice_t *voice = &player->voices[channel];
        uint8_t x = note.value >> 4, y = note.value & 0x0F;
        player->effect[channel] = note.effect;
        player->value[channel] = note.value;
        player->waiting[channel] = 0;

        if (note.sample >= 1 && note.sample <= MOD_SAMPLES) {
            player->sample[channel] = note.sample;
            player->volume[channel] = mod->samples[note.sample - 1].volume;
            player->tuning[channel] = mod->samples[note.sample - 1].tuning;
        }
        // E5y retunes the channel, and must do it before this row's note is worked out.
        // y is the tuning as a MOD file holds it: 0 to 7, then 8 to 15 for -8 to -1.
        if (note.effect == 0xE && x == 0x5) {
            player->tuning[channel] = (int8_t)(y < 8 ? y : y - 16);
        }

        bool struck = false;
        if (note.period != 0 && player->sample[channel] != 0) {
            uint16_t period = pitch_tuned(note.period, player->tuning[channel]);
            bool gliding = (note.effect == 0x3 || note.effect == 0x5) && player->period[channel] != 0;
            bool late = note.effect == 0xE && x == 0xD && y != 0;
            if (gliding) {
                player->target[channel] = period;    // not struck: the pitch slides there
            } else if (late) {
                player->waiting[channel] = period;   // struck on a later tick (play_tick)
            } else {
                player->period[channel] = period;
                strike(player, channel);
                struck = true;
            }
        }

        switch (note.effect) {
        case 0x8:   // a mark for the megademo: note it and the moment, and play on
            if (player->marks_waiting == PLAYER_MARKS) {
                // Nobody is collecting: the oldest makes way.
                memmove(player->marks, player->marks + 1, (PLAYER_MARKS - 1) * sizeof player->marks[0]);
                player->marks_waiting--;
            }
            player->marks[player->marks_waiting].value = note.value;
            player->marks[player->marks_waiting].when = player->made;
            player->marks_waiting++;
            break;
        case 0x3:   // glide to a note: remember how fast
            if (note.value != 0) {
                player->glide_speed[channel] = note.value;
            }
            break;
        case 0x4:   // vibrato: remember how fast and how deep
        case 0x7:   // tremolo: the same
        {
            uint8_t *speed = note.effect == 0x4 ? &player->vibrato_speed[channel] : &player->tremolo_speed[channel];
            uint8_t *depth = note.effect == 0x4 ? &player->vibrato_depth[channel] : &player->tremolo_depth[channel];
            if (x != 0) {
                *speed = x;
            }
            if (y != 0) {
                *depth = y;
            }
            break;
        }
        case 0x9:   // start the sample part-way in: value x 256 bytes
            if (note.value != 0) {
                player->offset[channel] = note.value;
            }
            if (struck) {
                uint32_t start = (uint32_t)player->offset[channel] * 256;
                if (start < voice->sample->length) {
                    voice->place = (uint64_t)start * VOICE_ONE;
                } else {
                    voice->sample = NULL;   // past its end: nothing to play
                }
            }
            break;
        case 0xB:   // jump to a position, when this row is done
            player->jump_to = note.value;
            break;
        case 0xC:   // set the volume
            player->volume[channel] = volume_within(note.value);
            break;
        case 0xD:   // on to the next position at a given row, when this row is done
            player->break_to = x * 10 + y;
            break;
        case 0xE:   // the E effects: x says which, y is its value
            if (x == 0x0) {          // the treble filter: E00 on, E01 off (yes, that way round)
                player->filter_on = (y & 1) == 0;
            } else if (x == 0x3) {   // glide by whole notes, on or off
                player->glissando[channel] = y != 0;
            } else if (x == 0x4) {   // the shape of the vibrato's wave
                player->vibrato_shape[channel] = y;
            } else if (x == 0x7) {   // the shape of the tremolo's wave
                player->tremolo_shape[channel] = y;
            } else if (x == 0x6) {   // pattern loop
                if (y == 0) {
                    player->loop_row[channel] = (uint8_t)player->row;   // E60: the loop starts here
                } else {
                    // E6y: go back to the start y times. The count is set on the first time
                    // past and counted down on each return; at nothing, carry on downward.
                    if (player->loop_count[channel] == 0) {
                        player->loop_count[channel] = y;
                    } else {
                        player->loop_count[channel]--;
                    }
                    if (player->loop_count[channel] != 0) {
                        player->loop_to = player->loop_row[channel];
                    }
                }
            } else if (x == 0xE) {   // pattern delay: this row lasts y rows longer
                player->delay = y;
            } else if (x == 0x1) {   // fine slide up: once, on this tick only
                player->period[channel] = player->period[channel] != 0 ? period_within(player->period[channel] - y) : 0;
            } else if (x == 0x2) {   // fine slide down
                player->period[channel] = player->period[channel] != 0 ? period_within(player->period[channel] + y) : 0;
            } else if (x == 0xA) {   // fine volume up
                player->volume[channel] = volume_within(player->volume[channel] + y);
            } else if (x == 0xB) {   // fine volume down
                player->volume[channel] = volume_within(player->volume[channel] - y);
            }
            break;
        case 0xF:   // set the speed or the tempo; F00 is left alone
            if (note.value >= 32) {
                set_tempo(player, note.value);
            } else if (note.value != 0) {
                player->speed = note.value;
            }
            break;
        default:    // effects that work only on the other ticks (play_tick)
            break;
        }

        // The pitch and volume are set afresh on every row: an arpeggio, vibrato or tremolo
        // on the row before may have left the voice somewhere else.
        voice_pitch(voice, player->period[channel], player->rate);
        voice->volume = player->volume[channel];
    }
}

// One tick's step of a volume slide: up by x if x is given, else down by y.
static void __not_in_flash_func(slide_volume)(player_t *player, int channel, uint8_t value) {
    int step = (value >> 4) != 0 ? (value >> 4) : -(value & 0x0F);
    player->volume[channel] = volume_within(player->volume[channel] + step);
}

// One tick's step of a glide: the period moves toward the note aimed at, and stops on it.
static void __not_in_flash_func(glide)(player_t *player, int channel) {
    int period = player->period[channel], target = player->target[channel];
    if (period == 0 || target == 0) {
        return;
    }
    if (period < target) {
        period += player->glide_speed[channel];
        period = period > target ? target : period;
    } else {
        period -= player->glide_speed[channel];
        period = period < target ? target : period;
    }
    player->period[channel] = (uint16_t)period;
}

// What a glide sounds at this tick. Usually just where it has got to (-1: "the channel's
// own period"). With E31 the glide is heard stepping from note to note, like a finger run
// along piano keys, though underneath it still moves smoothly: so, the note it has reached.
static int __not_in_flash_func(stepped)(const player_t *player, int channel) {
    if (!player->glissando[channel] || player->period[channel] == 0) {
        return -1;
    }
    int tuning = player->tuning[channel];
    return pitch_of_note(pitch_note(player->period[channel], tuning), tuning);
}

// One tick's step of a vibrato: the pitch wobbles either side of the channel's own note,
// which is not changed. Answers the period to play for this tick.
static uint16_t __not_in_flash_func(vibrato)(player_t *player, int channel) {
    int delta = swing(player->vibrato_place[channel], player->vibrato_shape[channel]) * player->vibrato_depth[channel] / 128;
    player->vibrato_place[channel] = (uint8_t)((player->vibrato_place[channel] + player->vibrato_speed[channel]) & 63);
    return (uint16_t)(player->period[channel] + delta);
}

// Every tick of a row but its first: the effects that work a little at a time.
static void __not_in_flash_func(play_tick)(player_t *player) {
    for (int channel = 0; channel < MOD_CHANNELS; channel++) {
        voice_t *voice = &player->voices[channel];
        uint8_t value = player->value[channel];
        uint8_t x = value >> 4, y = value & 0x0F;
        const mod_sample_t *sample = sample_of(player, channel);

        // What the voice plays this tick: the channel's own note and volume, unless the
        // effect says otherwise for the moment (now) or for good (player->period, ->volume).
        int now = -1;
        int loud = -1;

        switch (player->effect[channel]) {
        case 0x0:   // arpeggio: the note, x semitones up, y semitones up, in turn
            if (value != 0 && player->period[channel] != 0 && sample != NULL) {
                int up = player->tick % 3 == 1 ? x : player->tick % 3 == 2 ? y : 0;
                if (up != 0) {
                    int tuning = player->tuning[channel];
                    now = pitch_of_note(pitch_note(player->period[channel], tuning) + up, tuning);
                }
            }
            break;
        case 0x1:   // slide up: a smaller period
            if (player->period[channel] != 0) {
                player->period[channel] = period_within(player->period[channel] - value);
            }
            break;
        case 0x2:   // slide down: a bigger period
            if (player->period[channel] != 0) {
                player->period[channel] = period_within(player->period[channel] + value);
            }
            break;
        case 0x3:   // glide to a note
            glide(player, channel);
            now = stepped(player, channel);
            break;
        case 0x4:   // vibrato
            now = vibrato(player, channel);
            break;
        case 0x5:   // carry on the glide, and slide the volume
            glide(player, channel);
            now = stepped(player, channel);
            slide_volume(player, channel, value);
            break;
        case 0x6:   // carry on the vibrato, and slide the volume
            now = vibrato(player, channel);
            slide_volume(player, channel, value);
            break;
        case 0x7:   // tremolo: the volume wobbles either side of the channel's own
            loud = volume_within(player->volume[channel] +
                                 swing(player->tremolo_place[channel], player->tremolo_shape[channel]) *
                                     player->tremolo_depth[channel] / 64);
            player->tremolo_place[channel] = (uint8_t)((player->tremolo_place[channel] + player->tremolo_speed[channel]) & 63);
            break;
        case 0xA:   // slide the volume
            slide_volume(player, channel, value);
            break;
        case 0xE:
            if (x == 0x9 && y != 0 && player->tick % y == 0) {   // strike the note again every y ticks
                strike(player, channel);
            } else if (x == 0xC && player->tick == y) {          // cut the note on tick y
                player->volume[channel] = 0;
            } else if (x == 0xD && player->tick == y && player->waiting[channel] != 0) {   // the late note
                player->period[channel] = player->waiting[channel];
                player->waiting[channel] = 0;
                strike(player, channel);
            }
            break;
        default:
            break;
        }

        voice_pitch(voice, (uint16_t)(now >= 0 ? now : player->period[channel]), player->rate);
        voice->volume = (uint8_t)(loud >= 0 ? loud : player->volume[channel]);
    }
}

// Moves on to the next row: the one below, or wherever a jump (B) or pattern break (D) on
// the row just played said to go.
static void __not_in_flash_func(next_row)(player_t *player) {
    int position = player->position;
    int row = player->row + 1;
    if (player->loop_to >= 0) {
        // A pattern loop (E6y) goes back up the same pattern, and wins over a jump or break.
        player->row = player->loop_to;
        player->loop_to = -1;
        player->jump_to = -1;
        player->break_to = -1;
        return;
    }
    if (player->jump_to >= 0 || player->break_to >= 0) {
        // A break alone means the next position; a jump names one. Either starts at row 0
        // unless a break names a row.
        position = player->jump_to >= 0 ? player->jump_to : position + 1;
        row = player->break_to >= 0 && player->break_to < MOD_ROWS ? player->break_to : 0;
        // Jumping to where the song already is, or back, is the song going round.
        if (player->jump_to >= 0 && player->jump_to <= player->position) {
            player->rounds++;
        }
        player->jump_to = -1;
        player->break_to = -1;
    } else if (row >= MOD_ROWS) {
        row = 0;
        position++;
    }
    if (position >= player->mod->positions) {
        position = 0;
        player->rounds++;
    }
    player->position = position;
    player->row = row;
}

// Moves time on by one tick: the next tick of this row, or the first tick of the next row,
// the next pattern in the order, or the song all over again.
static void __not_in_flash_func(next_tick)(player_t *player) {
    if (player->tick < 0) {
        player->tick = 0;   // the very first tick of the tune: row 0 of position 0
    } else {
        player->tick++;
        if (player->tick >= player->row_ticks) {
            player->tick = 0;
            next_row(player);
        }
    }
    if (player->tick == 0) {
        player->delay = 0;
        play_row(player);
        // How long this row lasts: its ticks, and as many again for each row of delay (EEy).
        // The cells are not read again in that time, but the tick effects go on working.
        player->row_ticks = player->speed * (1 + player->delay);
    } else {
        play_tick(player);
    }
    player->left_in_tick = player->tick_numbers;
}

// Fits a sum into 16 bits. Four voices flat out reach 32,512 either way once shared between
// the sides and doubled, which fits, so this is only a safety net.
static int16_t __not_in_flash_func(fit)(int32_t sum) {
    if (sum > 32767) {
        return 32767;
    }
    if (sum < -32768) {
        return -32768;
    }
    return (int16_t)sum;
}

// The treble filter. The Amiga had a switch, worked by the tune (E00 and E01), that took the
// top off the sound: everything above about 3,300 wobbles a second was turned down, which
// hid the roughness of 8-bit samples and made everything a bit muffled. Tunes flip it for
// effect. Ours is the simplest filter there is, done twice over: each new number moves the
// output only part of the way toward it, so quick changes (treble) are smoothed away and
// slow ones (bass) get through.
//
// state holds the two stages' outputs, each times 256 to keep some fraction. It is kept up
// to date even while the filter is off, so that switching it on makes no click.
static int32_t __not_in_flash_func(soften)(const player_t *player, int32_t *state, int32_t in) {
    state[0] += (int32_t)((((int64_t)in * 256 - state[0]) * player->filter_share) >> 16);
    state[1] += (int32_t)((((int64_t)state[0] - state[1]) * player->filter_share) >> 16);
    return player->filter_on ? state[1] / 256 : in;
}

void __not_in_flash_func(player_make_sound)(player_t *player, int16_t *out, int count) {
    while (count > 0) {
        if (player->left_in_tick == 0) {
            next_tick(player);
        }
        // As much as fits in the workspace, and no further than the end of this tick.
        int piece = count < PIECE ? count : PIECE;
        if ((uint32_t)piece > player->left_in_tick) {
            piece = (int)player->left_in_tick;
        }

        // The Amiga's two sides: channels 1 and 4, and channels 2 and 3.
        int32_t left[PIECE] = {0};
        int32_t right[PIECE] = {0};
        voice_mix(&player->voices[0], left, piece);
        voice_mix(&player->voices[1], right, piece);
        voice_mix(&player->voices[2], right, piece);
        voice_mix(&player->voices[3], left, piece);
        // Each speaker gets its own side's share plus the far side's, in quarters, and the
        // whole is doubled to fill 16 bits: (own x 3 + far x 1) / 4 x 2.
        for (int i = 0; i < piece; i++) {
            int32_t to_left = (left[i] * PLAYER_OWN_SIDE + right[i] * (4 - PLAYER_OWN_SIDE)) / 2;
            int32_t to_right = (right[i] * PLAYER_OWN_SIDE + left[i] * (4 - PLAYER_OWN_SIDE)) / 2;
            *out++ = fit(soften(player, player->filter_left, to_left));
            *out++ = fit(soften(player, player->filter_right, to_right));
        }
        player->left_in_tick -= (uint32_t)piece;
        player->made += (uint32_t)piece;
        count -= piece;
    }
}

bool __not_in_flash_func(player_take_mark)(player_t *player, player_mark_t *mark) {
    if (player->marks_waiting == 0) {
        return false;
    }
    *mark = player->marks[0];
    player->marks_waiting--;
    memmove(player->marks, player->marks + 1, (size_t)player->marks_waiting * sizeof player->marks[0]);
    return true;
}
