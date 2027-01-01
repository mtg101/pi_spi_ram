// player.h: plays a MOD tune: steps down its rows in time and mixes its four voices.
//
// Hardware-free: it turns a tune into a stream of numbers, so the same code is built on
// the PC (where the numbers go into a sound file) and tested there.
//
// How a tracker keeps time. The smallest beat is the TICK. On the Amiga a tick was one
// repaint of the television picture, 50 a second, because that was the one steady clock
// every Amiga had. A row of a pattern lasts a few ticks: the tune's SPEED, 6 to begin with.
// So at the start a row lasts 6/50 of a second, about 8 rows a second.
//
// Later trackers let the tick itself be stretched, and called that the TEMPO: 125 means the
// Amiga's 50 ticks a second, and other numbers scale it: ticks a second = tempo x 2 / 5.
//
// Things that happen once (a note starting) happen on a row's first tick. Things that
// happen smoothly (a pitch sliding) take a small step on each of the other ticks: which is
// why a tick is the unit of time. Our sound has no television to count, so the player
// counts numbers sent out instead: at 22,050 a second and tempo 125, a tick is 441 numbers.
//
// What a cell does, on its row's first tick:
//   - a sample number: that sample becomes the channel's, and the volume goes to the
//     sample's own
//   - a note (a period): the channel's sample starts again from its beginning, at that pitch
//   - an effect: a letter or digit, 0 to F, and a two-digit value written here as xy.
//
// The effects written so far (the rest are ignored for now):
//
//   0xy  arpeggio: a chord from one channel. The pitch changes on every tick: the note,
//        then x semitones above it, then y above it, and round again. Fast enough, three
//        notes in turn sound like all three at once: the sound of a chiptune.
//   1xy  slide up: on every tick but the row's first, the period drops by xy (the note
//        rises), as far as the highest note.
//   2xy  slide down: the same the other way, as far as the lowest note.
//   Bxy  jump: when this row is done, carry on from position xy of the song's order.
//        Jumping back is how a tune loops without ending.
//   Cxy  set the channel's volume, 0 to 64 (C00 is how a tune stops a note).
//   Dxy  pattern break: when this row is done, go on to the next position, starting at row
//        xy. Here, oddly, xy is read as an ordinary number, not hex: D32 is row 32.
//        It is how a tune has a pattern shorter than 64 rows.
//   Fxy  set the speed (values 1 to 31) or the tempo (32 to 255).
//
// Left and right. The Amiga sent channels 1 and 4 to the left speaker and 2 and 3 to the
// right, and nothing in between: it had no way to put a sound in the middle. That is harsh
// to listen to, on headphones most of all, so like most players since (OpenMPT among them)
// ours lets some of each side into the other: a channel plays three quarters on its own
// side and one quarter on the far side. (Russell, 1 Jan 2027, on hearing both: "i prefer
// mpt's version".)

#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>

#include "mod.h"
#include "voice.h"

#define PLAYER_SPEED 6     // ticks in a row, until the tune says otherwise
#define PLAYER_TEMPO 125   // the Amiga's own 50 ticks a second

// How much of a channel goes to its own side, in quarters. The rest goes to the far side.
// 4 would be the Amiga's hard left and right; 2 would be everything in the middle (mono).
#define PLAYER_OWN_SIDE 3

typedef struct {
    const mod_t *mod;
    uint32_t rate;                   // numbers sent out each second, for each side
    voice_t voices[MOD_CHANNELS];
    uint8_t sample[MOD_CHANNELS];    // each channel's sample, 1 to 31, or 0 for none yet
    uint16_t period[MOD_CHANNELS];   // each channel's pitch
    uint8_t effect[MOD_CHANNELS];    // this row's effect on each channel, and its value
    uint8_t value[MOD_CHANNELS];
    int jump_to;                     // the position a B effect on this row asks for, or -1
    int break_to;                    // the row a D effect on this row asks for, or -1
    int position;                    // where in the song's order
    int row;                         // the row playing now, 0 to 63
    int tick;                        // which tick of that row, 0 to speed - 1
    int speed;                       // ticks in a row
    int tempo;
    uint32_t tick_numbers;           // how many numbers one tick lasts
    uint32_t left_in_tick;           // how many of them are still to send
    int rounds;                      // how many times the song has reached its end and begun again
} player_t;

// Gets ready to play a tune from its start. rate: numbers a second for each side.
void player_start(player_t *player, const mod_t *mod, uint32_t rate);

// Plays on: writes count pairs of 16-bit numbers to out, left then right, left then
// right... (so out must hold 2 x count). The tune goes round for ever: player->rounds
// says how many times it has finished.
void player_mix(player_t *player, int16_t *out, int count);

#endif
