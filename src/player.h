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
// The effects (ProTracker's, all but the few listed at the end):
//
//   0xy  arpeggio: a chord from one channel. The pitch changes on every tick: the note,
//        then x semitones above it, then y above it, and round again. Fast enough, three
//        notes in turn sound like all three at once: the sound of a chiptune.
//   1xy  slide up: on every tick but the row's first, the period drops by xy (the note
//        rises), as far as the highest note.
//   2xy  slide down: the same the other way, as far as the lowest note.
//   3xy  glide to a note: the cell's note is not struck; the pitch slides toward it by xy a
//        tick and stops there. 300 carries on at the speed last given.
//   4xy  vibrato: the pitch wobbles, x fast and y deep, either side of the note.
//   5xy  carry on a glide (as 300) while sliding the volume (as Axy).
//   6xy  carry on a vibrato (as 400) while sliding the volume.
//   7xy  tremolo: the volume wobbles, x fast and y deep.
//   9xy  sample offset: strike the note from xy x 256 bytes into the sample, not its start.
//   Axy  slide the volume: up by x a tick, or (if x is 0) down by y.
//   Bxy  jump: when this row is done, carry on from position xy of the song's order.
//        Jumping back is how a tune loops without ending.
//   Cxy  set the channel's volume, 0 to 64 (C00 is how a tune stops a note).
//   Dxy  pattern break: when this row is done, go on to the next position, starting at row
//        xy. Here, oddly, xy is read as an ordinary number, not hex: D32 is row 32.
//        It is how a tune has a pattern shorter than 64 rows.
//   E0y  the treble filter: E00 on, E01 off. (On the Amiga, a real switch in the hardware
//        that muffled the sound; here a small sum that does the same: player.c.)
//   E1y  slide up by y, once, on the first tick only (a fine slide).   E2y  the same, down.
//   E3y  glide by whole notes: E31 makes glides step from note to note; E30 smooth again.
//   E4y  the shape of the vibrato's wave: 0 smooth, 1 a ramp, 2 or 3 a square (ProTracker
//        called 3 "random" and played a square; so do we). Add 4, and the
//        wobble is not started afresh by each new note.   E7y  the same for tremolo.
//   E5y  retune the channel: y is a fine tuning, used for this row's note and after.
//   E6y  pattern loop: E60 marks a row; E6y, lower down, goes back to it y times.
//   E9y  strike the note again every y ticks (a drum roll).
//   EAy  volume up by y, once.   EBy  volume down by y, once.
//   ECy  cut the note on tick y.
//   EDy  strike the note late, on tick y.
//   EEy  pattern delay: the row lasts y rows longer, its effects carrying on.
//   Fxy  set the speed (values 1 to 31) or the tempo (32 to 255).
//
//   8xy  a MARK for the megademo (decided by Russell, 1 Jan 2027). It does nothing to the
//        sound: ProTracker on the Amiga ignored it. The player notes the value and the
//        moment, for whoever is showing pictures to collect (player_take_mark). So the pictures
//        are worked from inside the tracker: what the values mean is in cues.h. (Later PC
//        players, OpenMPT among them, took 8xy for panning, left and right: a tune with
//        marks in it will pan about when played there.)
//
// Left out, and why:
//   EFy  "invert loop": flips bytes of the sample itself, a few more each tick. Very rare,
//        and it writes to the sample, which on the Pico sits in flash and can't be written.
//
// Left and right. The Amiga sent channels 1 and 4 to the left speaker and 2 and 3 to the
// right, and nothing in between: it had no way to put a sound in the middle. That is harsh
// to listen to, on headphones most of all, so like most players since (OpenMPT among them)
// ours lets some of each side into the other: a channel plays three quarters on its own
// side and one quarter on the far side. (Russell, 1 Jan 2027, on hearing both: "i prefer
// mpt's version".)

#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "mod.h"
#include "voice.h"

// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means, what comes back and what must be true before calling are in the
// comment above the function itself, in player.c.

#define PLAYER_SPEED 6     // ticks in a row, until the tune says otherwise
#define PLAYER_TEMPO 125   // the Amiga's own 50 ticks a second

// How much of a channel goes to its own side, in quarters. The rest goes to the far side.
// 4 would be the Amiga's hard left and right; 2 would be everything in the middle (mono).
#define PLAYER_OWN_SIDE 3

// A mark the tune has reached (effect 8xy).
typedef struct {
    uint8_t mark_value;   // the xy of 8xy, 0 to 255: what it means is in cues.h
    uint32_t when;   // the moment, counted in numbers sent out for each side since the tune
                     // began. At 22,050 numbers a second, "when" 22,050 is one second in.
} player_mark_t;

// How many marks can wait to be collected. One more than that, and the oldest is lost.
#define PLAYER_MARKS 8

// Everything the player remembers about the tune it is playing. Set up by player_start and
// kept up to date by player_make_sound. Where a field is a list of MOD_CHANNELS, there is
// one for each of the tune's four channels. A "period" is a pitch, the Amiga's way
// (voice.h): 113 (the highest note) to 856 (the lowest), a little past either end for a
// sample with fine tuning, or 0 for "no note yet".
typedef struct {
    const mod_t *mod;                // the tune being played, as mod_open opened it
    uint32_t rate;                   // numbers sent out each second, for each side
    voice_t voices[MOD_CHANNELS];    // each channel's voice: the sample playing, and where in it
    uint8_t sample[MOD_CHANNELS];    // each channel's sample, 1 to 31, or 0 for none yet
    uint16_t period[MOD_CHANNELS];   // each channel's pitch, as a period
    uint8_t volume[MOD_CHANNELS];    // each channel's volume, 0 to 64
    uint16_t glide_target[MOD_CHANNELS];   // the note a glide is heading for, as a period; 0 for none
    uint16_t late_period[MOD_CHANNELS];  // a late note (EDy) not yet struck, as a period, or 0
    uint8_t glide_speed[MOD_CHANNELS];   // how far a glide moves the period each tick (3xy)
    // Vibrato (4xy) and tremolo (7xy). Speed: how many places round the wave the wobble
    // moves each tick, 0 to 15 (once round is 64 places). Depth: how wide the wobble is, 0
    // to 15. Place: where in the wave the wobble has got to, 0 to 63.
    uint8_t vibrato_speed[MOD_CHANNELS], vibrato_depth[MOD_CHANNELS], vibrato_place[MOD_CHANNELS];
    uint8_t tremolo_speed[MOD_CHANNELS], tremolo_depth[MOD_CHANNELS], tremolo_place[MOD_CHANNELS];
    uint8_t sample_offset[MOD_CHANNELS];    // the last sample offset given (9xy), in steps of 256 bytes
    int8_t tuning[MOD_CHANNELS];     // each channel's fine tuning, -8 to 7 in eighths of a
                                     // semitone: its sample's, unless E5y changed it
    uint8_t vibrato_shape[MOD_CHANNELS], tremolo_shape[MOD_CHANNELS];   // the waves' shapes (E4y, E7y)
    bool glissando[MOD_CHANNELS];    // glides step from note to note (E31)
    uint8_t loop_row[MOD_CHANNELS];  // where each channel's pattern loop starts (E60)
    uint8_t loop_count[MOD_CHANNELS];   // how many more times it is to go back
    int loop_to;                     // the row a pattern loop on this row goes back to, or -1
    int row_delay;                   // extra rows' worth of time this row lasts (EEy)
    int row_ticks;                   // how many ticks this row lasts in all: speed x (1 + row_delay)
    bool filter_on;                  // the treble filter (E00 on, E01 off)
    uint32_t filter_share;           // how much of each new number the filter lets through, x 65,536
    int32_t filter_left[2], filter_right[2];   // the filter's memory, for each side (player.c, soften)
    uint8_t effect[MOD_CHANNELS];    // this row's effect on each channel, 0 to 15 (0 to F)...
    uint8_t effect_value[MOD_CHANNELS];   // ...and that effect's value, the xy, 0 to 255
    int jump_to;                     // the position a B effect on this row asks for, or -1
    int break_to;                    // the row a D effect on this row asks for, or -1
    int position;                    // where in the song's order, 0 to the song's length - 1
    int row;                         // the row playing now, 0 to 63
    int tick;                        // which tick of that row, counting from 0: up to speed - 1,
                                     // or row_ticks - 1 on a row made longer by EEy. It is -1
                                     // from player_start until the first sound is made.
    int speed;                       // ticks in a row (Fxy, values 1 to 31)
    int tempo;                       // how fast the ticks go (Fxy, 32 to 255): 125 is 50 a second
    uint32_t tick_numbers;           // how many numbers, for each side, one tick lasts
    uint32_t left_in_tick;           // how many of them are still to send in the tick playing now
    int rounds;                      // how many times the song has reached its end and begun again
    uint32_t numbers_made;           // how many numbers have been sent out for each side, in all
    player_mark_t marks[PLAYER_MARKS];   // the marks waiting to be collected, oldest first
    int marks_waiting;               // how many of marks[] are in use, 0 to PLAYER_MARKS
} player_t;

// Gets ready to play a tune from its start, at so many numbers a second for each side.
void player_start(player_t *player, const mod_t *mod, uint32_t rate);

// Plays on: writes the next pairs of 16-bit numbers (left, right, left, right...) to out.
// The tune goes round for ever: player->rounds says how many times it has finished.
void player_make_sound(player_t *player, int16_t *out, int pairs);

// Collects the oldest mark (8xy) the tune has reached and nobody has collected yet; true if
// there was one. Marks can be collected a little before their sound is heard.
bool player_take_mark(player_t *player, player_mark_t *mark);

#endif
