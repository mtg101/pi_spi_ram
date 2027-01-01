// packed.h: still pictures kept small in flash, and the unpacking of them.
//
// Hardware-free. A whole 16-bit picture is 307,200 bytes, and the flash holds only 4 million,
// so a megademo's pictures are kept packed, in two steps:
//
//   1. 256 colours from a table. Each dot is one byte, a number from 0 to 255, and a table
//      (the "palette") says which real colour each number stands for. That halves the picture:
//      153,600 bytes. Every picture has its own table.
//   2. Those bytes are then squeezed the "LZ4" way. The packed bytes are a string of pieces,
//      and each piece says: "here are so many new bytes; now copy so many bytes from so far
//      back in what you have already unpacked". Pictures are full of things seen before, so
//      a flat logo shrinks to a few thousand bytes. A busy one shrinks much less.
//
// The packing is done on the PC at build time (tools/pack_pictures.py, from the PNG files in
// pictures/). Only the unpacking is here, and it is nearly all copying, so it is quick.
//
// A scene unpacks a picture into its room (one byte a dot), and turns each row into real
// colours as it is sent (packed_colour_row), through one row's worth of memory.
//
// Each function's parameters are explained above the function itself, in packed.c.

#ifndef PACKED_H
#define PACKED_H

#include <stddef.h>
#include <stdint.h>

// One packed picture, as it sits in flash.
typedef struct {
    const char *name;           // its file's name, less any number in front and the ending
    int width, height;          // its size in dots, once unpacked: width x height bytes
    const uint16_t *colours;    // the table: 256 colours, as draw_colour makes them
    const uint8_t *packed;      // the dots' numbers, packed
    size_t packed_size;         // how many bytes of packed there are
} packed_t;

// The pictures in the build, in the order of their files' names, and how many there are.
// (Made at build time: the table itself is in build/packed_data.c.)
extern const packed_t packed_pictures[];
extern const int packed_pictures_count;

// The sprite sheets in the build (sprites.h), packed the same way, in the order of their
// files' names, and how many there are. A sheet's height is one frame; its width is a whole
// number of frames.
extern const packed_t packed_sprites[];
extern const int packed_sprites_count;

// Unpacks a picture's packed bytes into memory given to it. Returns how many bytes it wrote,
// or 0 if the packed bytes make no sense or would not fit.
size_t packed_unpack(const uint8_t *packed, size_t packed_size, uint8_t *out, size_t out_size);

// Turns a run of dots' numbers into their colours, looked up in a table of 256.
void packed_colour_row(const uint8_t *numbers, const uint16_t *colours, int count, uint16_t *dots);

// Lays a run of a picture over dots already made, leaving them alone wherever the picture's
// number is the see-through one: so one of the picture's colours becomes a window on to
// whatever was made underneath (a plasma showing through a logo's background).
void packed_colour_row_over(const uint8_t *numbers, const uint16_t *colours, uint8_t see_through, int count,
                            uint16_t *dots);

#endif
