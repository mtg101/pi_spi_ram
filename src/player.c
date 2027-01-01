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
}

// A row's first tick: reads the row's four cells and does what they say.
static void __not_in_flash_func(play_row)(player_t *player) {
    const mod_t *mod = player->mod;
    int pattern = mod->order[player->position];
    for (int channel = 0; channel < MOD_CHANNELS; channel++) {
        mod_note_t note = mod_note(mod, pattern, player->row, channel);
        voice_t *voice = &player->voices[channel];

        if (note.sample >= 1 && note.sample <= MOD_SAMPLES) {
            player->sample[channel] = note.sample;
            voice->volume = mod->samples[note.sample - 1].volume;
        }
        if (note.period != 0 && player->sample[channel] != 0) {
            // Starting the sample sets the volume to the sample's own, which is only wanted
            // when the cell named a sample: so keep the volume across the start.
            uint8_t volume = voice->volume;
            voice_start(voice, &mod->samples[player->sample[channel] - 1]);
            voice->volume = volume;
            player->period[channel] = pitch_tuned(note.period, voice->sample->tuning);
        }
        // The pitch is set afresh on every row: an arpeggio on the row before may have left
        // the voice on one of its other notes.
        voice_pitch(voice, player->period[channel], player->rate);
        player->effect[channel] = note.effect;
        player->value[channel] = note.value;

        switch (note.effect) {
        case 0xC:   // set the volume
            voice->volume = note.value > MOD_VOLUME ? MOD_VOLUME : note.value;
            break;
        case 0xF:   // set the speed or the tempo; F00 is left alone
            if (note.value >= 32) {
                set_tempo(player, note.value);
            } else if (note.value != 0) {
                player->speed = note.value;
            }
            break;
        case 0xB:   // jump to a position, when this row is done
            player->jump_to = note.value;
            break;
        case 0xD:   // on to the next position at a given row, when this row is done
            player->break_to = (note.value >> 4) * 10 + (note.value & 0x0F);
            break;
        default:    // effects that work on the other ticks (play_tick), or aren't written yet
            break;
        }
    }
}

// Every tick of a row but its first: the effects that work a little at a time.
static void __not_in_flash_func(play_tick)(player_t *player) {
    for (int channel = 0; channel < MOD_CHANNELS; channel++) {
        voice_t *voice = &player->voices[channel];
        uint8_t value = player->value[channel];
        uint16_t period = player->period[channel];
        if (period == 0) {
            continue;   // nothing has played on this channel yet
        }

        switch (player->effect[channel]) {
        case 0x0:   // arpeggio: the note, x semitones up, y semitones up, in turn
            if (value != 0) {
                int tuning = voice->sample != NULL ? voice->sample->tuning : 0;
                int up = player->tick % 3 == 1 ? value >> 4 : player->tick % 3 == 2 ? value & 0x0F : 0;
                uint16_t now = up == 0 ? period : pitch_of_note(pitch_note(period, tuning) + up, tuning);
                voice_pitch(voice, now, player->rate);   // the channel's own period is kept
            }
            break;
        case 0x1:   // slide up: a smaller period
            period = (uint16_t)(period > PITCH_HIGHEST + value ? period - value : PITCH_HIGHEST);
            player->period[channel] = period;
            voice_pitch(voice, period, player->rate);
            break;
        case 0x2:   // slide down: a bigger period
            period = (uint16_t)(period + value < PITCH_LOWEST ? period + value : PITCH_LOWEST);
            player->period[channel] = period;
            voice_pitch(voice, period, player->rate);
            break;
        default:
            break;
        }
    }
}

// Moves on to the next row: the one below, or wherever a jump (B) or pattern break (D) on
// the row just played said to go.
static void __not_in_flash_func(next_row)(player_t *player) {
    int position = player->position;
    int row = player->row + 1;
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
        if (player->tick >= player->speed) {
            player->tick = 0;
            next_row(player);
        }
    }
    if (player->tick == 0) {
        play_row(player);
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

void __not_in_flash_func(player_mix)(player_t *player, int16_t *out, int count) {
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
            *out++ = fit((left[i] * PLAYER_OWN_SIDE + right[i] * (4 - PLAYER_OWN_SIDE)) / 2);
            *out++ = fit((right[i] * PLAYER_OWN_SIDE + left[i] * (4 - PLAYER_OWN_SIDE)) / 2);
        }
        player->left_in_tick -= (uint32_t)piece;
        count -= piece;
    }
}
