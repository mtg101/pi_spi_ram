// player.c: plays a MOD tune. How a tracker keeps time, and what a cell does: player.h.
//
// How the functions fit together, from the outside in:
//
//   player_make_sound   asked for so many numbers; makes them a tick's worth at a time
//     next_tick         moves time on by one tick
//       next_row        on a row's last tick: which row comes next
//       play_row        on a row's first tick: reads the row's four cells and obeys them
//       play_tick       on every other tick: the effects that work a little at a time
//     voice_mix         (voice.c) adds each channel's sample into the mix
//     soften, fit_16_bits   the treble filter, and the last squeeze into 16 bits
//
// Three words used all through: a PERIOD is a pitch the Amiga's way, where a smaller number
// is a higher note (voice.h); a CHANNEL is one of the tune's four voices, numbered 0 to 3
// here (the tune's channels 1 to 4); a NUMBER is one value of the sound wave, what most
// books call a sample ("sample" is kept for a recorded instrument).
//
// An effect's value is written xy in player.h: two hex digits. In this file x and y are
// those two digits (each 0 to 15), not places on a screen.

#include "player.h"

#include <string.h>

#include "pitch.h"
#include "ram.h"

// How many pairs of numbers (one for the left, one for the right) are mixed at a time: the
// size of a small workspace on the stack in player_make_sound.
#define PIECE_PAIRS 64

// set_tempo: sets how fast the ticks go.
//
// What it does: sets the tempo, and works out from it how many numbers a tick lasts. Ticks a
//   second = tempo x 2 / 5 (player.h), so numbers in a tick = rate x 5 / (tempo x 2). Any
//   fraction is dropped, and the answer is never less than 1.
// Parameters:
//   player   the player to change (written; not NULL: not checked). Its rate must already be
//            set.
//   tempo    the tracker's tempo: 32 to 255 (125 is the Amiga's own 50 ticks a second). Must
//            not be 0: it is divided by. Not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: player->tempo and player->tick_numbers changed.
// Note: a tempo set by a cell (Fxy) counts from that row's first tick: next_tick reads
//   tick_numbers only after play_row has obeyed the row.
static void __not_in_flash_func(set_tempo)(player_t *player, int tempo) {
    player->tempo = tempo;
    player->tick_numbers = player->rate * 5 / ((uint32_t)tempo * 2);
    if (player->tick_numbers == 0) {
        player->tick_numbers = 1;
    }
}

// player_start: gets a player ready to play a tune from its start.
//
// What it does: wipes the player, then sets it to row 0 of position 0, speed 6, tempo 125,
//   every channel silent, the treble filter off, no marks waiting. Works out the treble
//   filter's strength for this rate. No sound is made yet: player_make_sound does that.
// Parameters:
//   player   the player to set up (written; not NULL: not checked). Everything in it is
//            wiped first.
//   mod      the tune, already opened by mod_open (not NULL: not checked). It is not copied:
//            it (and the file's bytes it points into) must stay where it is for as long as
//            the player is used.
//   rate     how many numbers a second will be asked for, for each side (22,050, say). Must
//            not be 0: it is divided by (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(player_start)(player_t *player, const mod_t *mod, uint32_t rate) {
    memset(player, 0, sizeof *player);
    player->mod = mod;
    player->rate = rate;
    player->speed = PLAYER_SPEED;
    set_tempo(player, PLAYER_TEMPO);
    // left_in_tick is 0, so the first number asked for begins the first row's first tick.
    // A tick of -1 tells next_tick that it is the very first.
    player->tick = -1;
    // -1 in these three means "no jump, break or loop has been asked for".
    player->jump_to = -1;
    player->break_to = -1;
    player->loop_to = -1;

    // The treble filter's strength for this rate (see soften, below). The filter lets each
    // new number move its output only a share of the way toward it. For a filter that
    // starts turning sound down at a pitch of 3,275 wobbles a second (its "cutoff"), at this
    // many numbers a second, the textbook sum is:
    //
    //     w = 2 x pi x 3,275 / rate          share = w / (1 + w)
    //
    // At 22,050 numbers a second w is 0.93 and the share is 0.48: nearly half way each time.
    // Fractions are kept as whole numbers by holding both times 65,536 (so 65,536 means 1).
    // 1,348,563,046 is 2 x pi x 3,275 x 65,536, worked out beforehand.
    uint64_t cutoff_x65536 = 1348563046ull / rate;
    player->filter_share = (uint32_t)(cutoff_x65536 * 65536 / (65536 + cutoff_x65536));
}

// Half a wave (the upward hump), drawn as 32 heights from 0 up to 255 and back: the shape a
// vibrato or a tremolo wobbles by. (The Amiga's trackers carried this same table: working
// out a sine was far too slow for a 7 MHz processor, and looking one up is still the quick
// way.)
static const uint8_t half_wave[32] = {
    0,   24,  49,  74,  97,  120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253,
    255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97,  74,  49,  24,
};

// swing: how far a wobble has swung at one place in its wave.
//
// What it does: looks up the height of a vibrato's or a tremolo's wave at one place round it,
//   for one of three shapes of wave. Changes nothing.
// Parameters:
//   place   where in the wave: 0 to 63 is once round, 0 to 31 the half above the middle and
//           32 to 63 the half below. Only its low six bits are looked at, so 64 is 0 again.
//   shape   which wave, as E4y and E7y set it. Only its low two bits are looked at:
//           0 the smooth one (half_wave, above; its second half is the first upside down);
//           1 a ramp (a sawtooth): a steady climb from 0 to 248, a sudden drop to -255,
//             then a steady climb back to -7;
//           2 or 3 a square: 255 for the first half, -255 for the second.
// Returns: how far the wobble has swung, from -255 to 255.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int __not_in_flash_func(swing)(uint8_t place, uint8_t shape) {
    int height;
    switch (shape & 3) {
    case 0:
        height = half_wave[place & 31];
        break;
    case 1:
        // 32 steps of 8 go from 0 to 248.
        height = (place & 31) * 8;
        if (place & 32) {
            height = 255 - height;
        }
        break;
    default:
        height = 255;
        break;
    }
    // Bit 32 of the place says "second half": below the middle.
    return (place & 32) ? -height : height;
}

// sample_of: finds the sample a channel is using.
//
// What it does: looks the channel's sample up in the tune's list. (player->sample counts from
//   1, with 0 for none; the tune's list of samples counts from 0.) Changes nothing.
// Parameters:
//   player    the player (read only; not NULL: not checked)
//   channel   which channel: 0 to 3 (not checked)
// Returns: the sample, or NULL if no cell has named a sample on that channel yet.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static const mod_sample_t *__not_in_flash_func(sample_of)(const player_t *player, int channel) {
    return player->sample[channel] != 0 ? &player->mod->samples[player->sample[channel] - 1] : NULL;
}

// strike: strikes a note on a channel.
//
// What it does: the channel's sample starts again from its beginning, and any wobble starts
//   again from the middle of its swing (unless E4y or E7y, with 4 added to the shape, said to
//   let the wobble run on). A channel with no sample yet, or whose sample has no sound
//   (length 0), is silenced.
// Parameters:
//   player    the player (read and written; not NULL: not checked)
//   channel   which channel: 0 to 3 (not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the channel's voice started or silenced, and the channel's vibrato_place and
//   tremolo_place back at 0 (unless told to run on).
// Note: the pitch is not set here. Nor, in the end, is the volume: voice_start sets the voice
//   to the sample's own volume, and the caller (play_row or play_tick) then puts back the
//   channel's, which is the sample's own only when a cell has just named the sample.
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

// volume_within: keeps a volume within 0 to 64.
//
// What it does: cuts a volume off at either end of what a MOD allows: 0 to 64 (MOD_VOLUME).
// Parameters:
//   volume   the volume wanted. Any number: anything below 0 comes back as 0, anything above
//            64 as 64.
// Returns: the volume, 0 to 64.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static uint8_t __not_in_flash_func(volume_within)(int volume) {
    return (uint8_t)(volume < 0 ? 0 : volume > MOD_VOLUME ? MOD_VOLUME : volume);
}

// period_within: keeps a period within the highest and lowest notes.
//
// What it does: cuts a period off at the highest note's (113, PITCH_HIGHEST) and the lowest
//   note's (856, PITCH_LOWEST). A smaller period is a higher note, so "highest" is the small
//   end.
// Parameters:
//   period   the period wanted. Any number: anything below 113 comes back as 113, anything
//            above 856 as 856.
// Returns: the period, 113 to 856.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static uint16_t __not_in_flash_func(period_within)(int period) {
    return (uint16_t)(period < PITCH_HIGHEST ? PITCH_HIGHEST : period > PITCH_LOWEST ? PITCH_LOWEST : period);
}

// play_row: obeys a row's four cells, on the row's first tick.
//
// What it does: reads the four cells of the row the player has reached (player->position and
//   player->row) and does what they say, channel by channel. Sample numbers, notes and the
//   once-only effects are dealt with here; the effect and its value are also remembered
//   (player->effect, player->effect_value) for play_tick to carry on with on the row's other ticks.
// Parameters:
//   player   the player (read and written; not NULL: not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: player->position must be a position of the song (next_row keeps it so; not
//   checked here).
// Leaves: every voice with the pitch and volume it is to play for this tick. Whatever the
//   cells asked for is left in the player: a jump, break or loop for next_row (jump_to,
//   break_to, loop_to), a delay, a new speed or tempo, a mark.
static void __not_in_flash_func(play_row)(player_t *player) {
    const mod_t *mod = player->mod;
    int pattern = mod->order[player->position];
    for (int channel = 0; channel < MOD_CHANNELS; channel++) {
        mod_cell_t cell = mod_cell_at(mod, pattern, player->row, channel);
        voice_t *voice = &player->voices[channel];
        // The effect's value as its two hex digits: x the first, y the second.
        uint8_t x = cell.effect_value >> 4, y = cell.effect_value & 0x0F;
        player->effect[channel] = cell.effect;
        player->effect_value[channel] = cell.effect_value;
        player->late_period[channel] = 0;

        // A sample number: that sample becomes the channel's, and the channel's volume and
        // tuning go to the sample's own.
        if (cell.sample >= 1 && cell.sample <= MOD_SAMPLES) {
            player->sample[channel] = cell.sample;
            player->volume[channel] = mod->samples[cell.sample - 1].volume;
            player->tuning[channel] = mod->samples[cell.sample - 1].tuning;
        }
        // E5y retunes the channel, and must do it before this row's note is worked out.
        // y is the tuning as a MOD file holds it: 0 to 7, then 8 to 15 for -8 to -1.
        if (cell.effect == 0xE && x == 0x5) {
            player->tuning[channel] = (int8_t)(y < 8 ? y : y - 16);
        }

        // A note: usually struck at once. Two effects say otherwise.
        bool struck = false;
        if (cell.period != 0 && player->sample[channel] != 0) {
            uint16_t period = pitch_tuned_period(cell.period, player->tuning[channel]);
            bool gliding = (cell.effect == 0x3 || cell.effect == 0x5) && player->period[channel] != 0;
            bool late = cell.effect == 0xE && x == 0xD && y != 0;
            if (gliding) {
                player->glide_target[channel] = period;    // not struck: the pitch slides there
            } else if (late) {
                player->late_period[channel] = period;   // struck on a later tick (play_tick)
            } else {
                player->period[channel] = period;
                strike(player, channel);
                struck = true;
            }
        }

        switch (cell.effect) {
        case 0x8:   // a mark for the megademo: note it and the moment, and play on
            if (player->marks_waiting == PLAYER_MARKS) {
                // Nobody is collecting: the oldest makes way.
                memmove(player->marks, player->marks + 1, (PLAYER_MARKS - 1) * sizeof player->marks[0]);
                player->marks_waiting--;
            }
            player->marks[player->marks_waiting].mark_value = cell.effect_value;
            player->marks[player->marks_waiting].when = player->numbers_made;
            player->marks_waiting++;
            break;
        case 0x3:   // glide to a note: remember how fast
            if (cell.effect_value != 0) {
                player->glide_speed[channel] = cell.effect_value;
            }
            break;
        case 0x4:   // vibrato: remember how fast and how deep
        case 0x7:   // tremolo: the same
        {
            uint8_t *speed = cell.effect == 0x4 ? &player->vibrato_speed[channel] : &player->tremolo_speed[channel];
            uint8_t *depth = cell.effect == 0x4 ? &player->vibrato_depth[channel] : &player->tremolo_depth[channel];
            // A digit of 0 means "as it was last time".
            if (x != 0) {
                *speed = x;
            }
            if (y != 0) {
                *depth = y;
            }
            break;
        }
        case 0x9:   // start the sample part-way in: value x 256 bytes
            if (cell.effect_value != 0) {
                player->sample_offset[channel] = cell.effect_value;   // 900 uses the offset last given
            }
            if (struck) {
                uint32_t start_byte = (uint32_t)player->sample_offset[channel] * 256;
                // (Striking a sample with no sound leaves the voice with none: nothing to move.)
                if (voice->sample == NULL) {
                    break;
                }
                if (start_byte < voice->sample->length) {
                    // The voice keeps its place in 65,536ths of a byte (VOICE_ONE, voice.h).
                    voice->place = (uint64_t)start_byte * VOICE_ONE;
                } else {
                    voice->sample = NULL;   // past its end: nothing to play
                }
            }
            break;
        case 0xB:   // jump to a position, when this row is done
            player->jump_to = cell.effect_value;
            break;
        case 0xC:   // set the volume
            player->volume[channel] = volume_within(cell.effect_value);
            break;
        case 0xD:   // on to the next position at a given row, when this row is done
            // The two digits are read as an ordinary number, not hex: D32 is row 32.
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
                player->row_delay = y;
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
            if (cell.effect_value >= 32) {
                set_tempo(player, cell.effect_value);
            } else if (cell.effect_value != 0) {
                player->speed = cell.effect_value;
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

// slide_volume: one tick's step of a volume slide.
//
// What it does: moves a channel's volume up or down a step (Axy, and the second half of 5xy
//   and 6xy).
// Parameters:
//   player    the player (read and written; not NULL: not checked)
//   channel   which channel's volume to move: 0 to 3 (not checked)
//   value     the effect's value, xy, 0 to 255: the volume goes up by x if x is not 0,
//             otherwise down by y
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: player->volume[channel] changed. It stays within 0 to 64.
static void __not_in_flash_func(slide_volume)(player_t *player, int channel, uint8_t value) {
    int step = (value >> 4) != 0 ? (value >> 4) : -(value & 0x0F);
    player->volume[channel] = volume_within(player->volume[channel] + step);
}

// glide: one tick's step of a glide to a note.
//
// What it does: moves a channel's period toward the note aimed at (player->glide_target) by
//   player->glide_speed, and stops on it (3xy, 5xy). Does nothing if the channel has no note
//   yet, or no note to aim at.
// Parameters:
//   player    the player (read and written; not NULL: not checked)
//   channel   which channel: 0 to 3 (not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: player->period[channel] changed.
static void __not_in_flash_func(glide)(player_t *player, int channel) {
    int period = player->period[channel], target = player->glide_target[channel];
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

// stepped_period: the period a glide should sound at this tick.
//
// What it does: usually a glide sounds just where it has got to. With E31 (player->glissando)
//   the glide is heard stepping from note to note, like a finger run along piano keys, though
//   underneath it still moves smoothly: then what sounds is the note it has reached. Changes
//   nothing.
// Parameters:
//   player    the player (read only; not NULL: not checked)
//   channel   which channel: 0 to 3 (not checked)
// Returns: -1, meaning "the channel's own period", when E31 is off or the channel has no note
//   yet. Otherwise the period of the note the glide has reached, for the channel's tuning.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int __not_in_flash_func(stepped_period)(const player_t *player, int channel) {
    if (!player->glissando[channel] || player->period[channel] == 0) {
        return -1;
    }
    int tuning = player->tuning[channel];
    return pitch_period_of_note(pitch_note_of_period(player->period[channel], tuning), tuning);
}

// vibrato: one tick's step of a vibrato.
//
// What it does: the pitch wobbles either side of the channel's own note, which is not changed
//   (4xy, 6xy). Works out the period to play for this tick, and moves the channel's place in
//   the wobble on by its speed.
// Parameters:
//   player    the player (read and written; not NULL: not checked)
//   channel   which channel: 0 to 3 (not checked)
// Returns: the period to play for this tick: the channel's own, moved by at most 29 either
//   way. It is not kept within the highest and lowest notes. A channel with no note yet
//   (period 0) gives 0, which is "no note" to voice_pitch too.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: player->vibrato_place[channel] moved on, within 0 to 63.
static uint16_t __not_in_flash_func(vibrato)(player_t *player, int channel) {
    // The swing is -255 to 255 and the depth 0 to 15, so dividing by 128 gives a wobble of
    // at most 29 either way. (The lowest two notes are 48 apart and the highest two only 7,
    // so the same depth is a much wider wobble on a high note.)
    int delta = swing(player->vibrato_place[channel], player->vibrato_shape[channel]) * player->vibrato_depth[channel] / 128;
    // Once round the wave is 64 places: "& 63" brings 64 and over back to the start.
    player->vibrato_place[channel] = (uint8_t)((player->vibrato_place[channel] + player->vibrato_speed[channel]) & 63);
    if (player->period[channel] == 0) {
        return 0;   // no note yet: nothing to wobble either side of
    }
    return (uint16_t)(player->period[channel] + delta);
}

// play_tick: carries on a row's effects, on every tick of the row but its first.
//
// What it does: for each channel, does one tick's worth of the effects that work a little at a
//   time (slides, glides, wobbles, arpeggios, and the E effects that wait for a certain tick).
//   Works from the effect and value that play_row remembered, and from player->tick.
// Parameters:
//   player   the player (read and written; not NULL: not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: play_row has been called for this row.
// Leaves: every voice with the pitch and volume it is to play for this tick.
static void __not_in_flash_func(play_tick)(player_t *player) {
    for (int channel = 0; channel < MOD_CHANNELS; channel++) {
        voice_t *voice = &player->voices[channel];
        uint8_t value = player->effect_value[channel];
        // The effect's value as its two hex digits: x the first, y the second.
        uint8_t x = value >> 4, y = value & 0x0F;
        const mod_sample_t *sample = sample_of(player, channel);

        // What the voice plays this tick: the channel's own note and volume, unless the
        // effect says otherwise. An effect can change them for this tick only (by setting
        // one of these two; -1 means "not set") or for good (player->period, ->volume).
        int period_now = -1;
        int volume_now = -1;

        switch (player->effect[channel]) {
        case 0x0:   // arpeggio: the note, x semitones up, y semitones up, in turn
            if (value != 0 && player->period[channel] != 0 && sample != NULL) {
                int semitones_up = player->tick % 3 == 1 ? x : player->tick % 3 == 2 ? y : 0;
                if (semitones_up != 0) {
                    int tuning = player->tuning[channel];
                    period_now = pitch_period_of_note(pitch_note_of_period(player->period[channel], tuning) + semitones_up, tuning);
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
            period_now = stepped_period(player, channel);
            break;
        case 0x4:   // vibrato
            period_now = vibrato(player, channel);
            break;
        case 0x5:   // carry on the glide, and slide the volume
            glide(player, channel);
            period_now = stepped_period(player, channel);
            slide_volume(player, channel, value);
            break;
        case 0x6:   // carry on the vibrato, and slide the volume
            period_now = vibrato(player, channel);
            slide_volume(player, channel, value);
            break;
        case 0x7:   // tremolo: the volume wobbles either side of the channel's own
            // The swing is -255 to 255 and the depth 0 to 15, so dividing by 64 gives a
            // wobble of at most 59 either way, out of a full volume of 64.
            volume_now = volume_within(player->volume[channel] +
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
            } else if (x == 0xD && player->tick == y && player->late_period[channel] != 0) {   // the late note
                player->period[channel] = player->late_period[channel];
                player->late_period[channel] = 0;
                strike(player, channel);
            }
            break;
        default:
            break;
        }

        voice_pitch(voice, (uint16_t)(period_now >= 0 ? period_now : player->period[channel]), player->rate);
        voice->volume = (uint8_t)(volume_now >= 0 ? volume_now : player->volume[channel]);
    }
}

// next_row: moves the player on to the next row.
//
// What it does: the next row is the one below, or wherever a pattern loop (E6y), a jump (Bxy)
//   or a pattern break (Dxy) on the row just played said to go. Off the end of the song's
//   order, the song starts again. Plays nothing itself.
// Parameters:
//   player   the player (read and written; not NULL: not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: player->row and player->position changed; the three requests (loop_to, jump_to,
//   break_to) cleared back to -1; and one added to player->rounds each time the song ends and
//   begins again.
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
        // unless a break names a row (one past the pattern's end, 64 or more, counts as 0).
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
    // Off the end of the song's order (by running on, or by a jump too far): start again.
    if (position >= player->mod->positions) {
        position = 0;
        player->rounds++;
    }
    player->position = position;
    player->row = row;
}

// next_tick: moves the player's time on by one tick.
//
// What it does: goes to the next tick of this row, or the first tick of the next row (which
//   may be in the next pattern of the order, or the song all over again). Calls play_row on a
//   row's first tick and play_tick on the others.
// Parameters:
//   player   the player (read and written; not NULL: not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the voices set for the tick, and player->left_in_tick set to a whole tick's worth of
//   numbers.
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
        player->row_delay = 0;
        play_row(player);
        // How long this row lasts: its ticks, and as many again for each row of delay (EEy).
        // The cells are not read again in that time, but the tick effects go on working.
        // Worked out after play_row, so a new speed (Fxy) on this row counts for this row.
        player->row_ticks = player->speed * (1 + player->row_delay);
    } else {
        play_tick(player);
    }
    player->left_in_tick = player->tick_numbers;
}

// fit_16_bits: fits a number of sound into 16 bits.
//
// What it does: cuts the number off at the most and the least that 16 bits hold. Without
//   this, a number too big for 16 bits would wrap round from the top of the wave to the
//   bottom: a loud click.
// Parameters:
//   sum   the number of sound to fit. Any number: anything over 32,767 comes back as 32,767,
//         anything under -32,768 as -32,768.
// Returns: the number, -32,768 to 32,767.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: it is only a safety net. Four voices flat out reach 32,512 upward and 32,768 downward
//   once shared between the sides and doubled, which just fits, and the filter only ever
//   moves its output toward the number it is given, never past it.
static int16_t __not_in_flash_func(fit_16_bits)(int32_t sum) {
    if (sum > 32767) {
        return 32767;
    }
    if (sum < -32768) {
        return -32768;
    }
    return (int16_t)sum;
}

// soften: the treble filter, for one number of one side.
//
// What it does: ours is the simplest filter there is (a "low-pass" filter: it lets low pitches
//   pass), done twice over. Each new number moves the output only a share of the way toward
//   it, so quick changes (treble) are smoothed away and slow ones (bass) get through. The
//   share is player->filter_share, out of 65,536; player_start works it out so that each of
//   the two goes begins to turn the sound down near 3,275 wobbles a second (its "cutoff").
// Parameters:
//   player      where the share and the on-off switch (player->filter_on) are read from
//               (read only; not NULL: not checked)
//   stages      this side's memory: the outputs of the first and second goes, stages[0] and
//               stages[1], each held times 256 to keep some fraction. Pass
//               player->filter_left or player->filter_right, the same one every time for the
//               same side. Both are read and updated. Not NULL (not checked).
//   number_in   the new number of sound for this side. It is meant to be one that fits in 16
//               bits or near it; bigger is not checked.
// Returns: the filtered number if the filter is switched on, otherwise number_in untouched.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the memory kept up to date even while the filter is off, so that switching it on
//   makes no click.
// Why: the Amiga had a switch, worked by the tune (E00 and E01), that took the top off the
//   sound: everything above about 3,300 wobbles a second was turned down, which hid the
//   roughness of 8-bit samples and made everything a bit muffled. Tunes flip it for effect.
static int32_t __not_in_flash_func(soften)(const player_t *player, int32_t *stages, int32_t number_in) {
    // "Move a share of the way from where the output is to the new number": the gap, times
    // the share, and ">> 16" divides by the 65,536 the share is held times. 64 bits for a
    // moment, because gap x share can pass what 32 bits hold.
    stages[0] += (int32_t)((((int64_t)number_in * 256 - stages[0]) * player->filter_share) >> 16);
    stages[1] += (int32_t)((((int64_t)stages[0] - stages[1]) * player->filter_share) >> 16);
    return player->filter_on ? stages[1] / 256 : number_in;
}

// player_make_sound: plays on, making the next stretch of the tune's sound.
//
// What it does: makes pairs of 16-bit numbers, a tick's worth at a time: moves the tune on a
//   tick, mixes the four channels into a left and a right side, filters them and fits them
//   into 16 bits. The tune never ends: after its last position it goes round again, and
//   player->rounds says how many times it has done so.
// Parameters:
//   player   a player set up by player_start (read and written; not NULL: not checked)
//   out      where the sound goes (written; not NULL: not checked): 16-bit numbers, -32,768
//            to 32,767, left then right, left then right... It must have room for 2 x pairs
//            numbers.
//   pairs    how many pairs (one left, one right) to make. 0 or less makes none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the player moved on by that much time (player->numbers_made goes up by pairs), and perhaps
//   marks added for player_take_mark to collect.
// Note: uses about 512 bytes of stack for its workspace.
void __not_in_flash_func(player_make_sound)(player_t *player, int16_t *out, int pairs) {
    while (pairs > 0) {
        if (player->left_in_tick == 0) {
            next_tick(player);
        }
        // As much as fits in the workspace, and no further than the end of this tick: the
        // voices' pitches and volumes only change between ticks.
        int pairs_now = pairs < PIECE_PAIRS ? pairs : PIECE_PAIRS;
        if ((uint32_t)pairs_now > player->left_in_tick) {
            pairs_now = (int)player->left_in_tick;
        }

        // The Amiga's two sides: channels 1 and 4, and channels 2 and 3. Each voice adds
        // its numbers (up to 8,128 upward, 8,192 downward) into its side's workspace, which
        // starts as zeros.
        int32_t left[PIECE_PAIRS] = {0};
        int32_t right[PIECE_PAIRS] = {0};
        voice_mix(&player->voices[0], left, pairs_now);
        voice_mix(&player->voices[1], right, pairs_now);
        voice_mix(&player->voices[2], right, pairs_now);
        voice_mix(&player->voices[3], left, pairs_now);
        // Each speaker gets its own side's share plus the far side's, in quarters, and the
        // whole is doubled to fill 16 bits: (own x 3 + far x 1) / 4 x 2. Dividing by 4 and
        // doubling is the "/ 2" below.
        for (int i = 0; i < pairs_now; i++) {
            int32_t to_left = (left[i] * PLAYER_OWN_SIDE + right[i] * (4 - PLAYER_OWN_SIDE)) / 2;
            int32_t to_right = (right[i] * PLAYER_OWN_SIDE + left[i] * (4 - PLAYER_OWN_SIDE)) / 2;
            *out++ = fit_16_bits(soften(player, player->filter_left, to_left));
            *out++ = fit_16_bits(soften(player, player->filter_right, to_right));
        }
        player->left_in_tick -= (uint32_t)pairs_now;
        player->numbers_made += (uint32_t)pairs_now;
        pairs -= pairs_now;
    }
}

// player_take_mark: collects the oldest mark the tune has reached.
//
// What it does: copies out the oldest mark (effect 8xy) that the tune has reached and nobody
//   has collected, and takes it off the player's list.
// Parameters:
//   player   the player (read and written; not NULL: not checked)
//   mark     where the mark is copied to (written; not NULL: not checked): its value (the xy
//            of 8xy), and "when", the moment it belongs to, counted in pairs of numbers made
//            since the tune began. Left alone if no mark is waiting.
// Returns: true if there was a mark, false if none is waiting.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: the player makes its sound a little before it is heard, so a mark can be collected
//   early: its "when" says the moment to act on it.
bool __not_in_flash_func(player_take_mark)(player_t *player, player_mark_t *mark) {
    if (player->marks_waiting == 0) {
        return false;
    }
    *mark = player->marks[0];
    player->marks_waiting--;
    // The marks left move up one place, so the oldest is always first.
    memmove(player->marks, player->marks + 1, (size_t)player->marks_waiting * sizeof player->marks[0]);
    return true;
}
