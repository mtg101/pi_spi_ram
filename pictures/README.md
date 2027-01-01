# Pictures

Still pictures that are packed into the Pico's program at build time
([tools/pack_pictures.py](../tools/pack_pictures.py), [src/packed.h](../src/packed.h)). Each is a PNG the size of
the screen upright, 320 across and 480 down, using a table of at most 256 colours. They are packed in the order
of their names.

## Ours: four logos of made-up companies

Test pictures for the packing, from easy to hard. The companies are invented. All four are drawn by
[tools/make_logos.py](../tools/make_logos.py) and are ours (CC BY-SA 4.0, see
[LICENSE-ASSETS.md](../LICENSE-ASSETS.md)). The lettering is drawn with fonts that come with Windows (Bahnschrift,
Impact, Consolas): the fonts themselves are not in this repository, only pictures of words.

| File | What | Colours | Packed (of 153,600 bytes) |
|---|---|---|---|
| [1_nullwave.png](1_nullwave.png) | Two flat colours, big plain shapes | 2 | 5,528 bytes (3.6%) |
| [2_hexacore.png](2_hexacore.png) | A few flat colours, a fine grid, small writing | 7 | 7,711 bytes (5.0%) |
| [3_sundial.png](3_sundial.png) | Smooth fades, speckled to fit 256 colours | 238 | 43,556 bytes (28.4%) |
| [4_mirage.png](4_mirage.png) | A city in the rain: fades, glow, rain, hundreds of windows | 255 | 87,773 bytes (57.1%) |
