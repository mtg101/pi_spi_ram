# Sprites

Sprite sheets that are packed into the Pico's program at build time, beside the still pictures
([tools/pack_pictures.py](../tools/pack_pictures.py), [src/sprites.h](../src/sprites.h)). A sheet is a PNG holding
every frame of one sprite side by side: each frame is a square as tall as the sheet. It uses a table of at most
256 colours, and colour number 0 means see-through. They are packed in the order of their names.

## Ours: two test sheets

Both are drawn by [tools/make_sprites.py](../tools/make_sprites.py) and are ours (CC BY-SA 4.0, see
[LICENSE-ASSETS.md](../LICENSE-ASSETS.md)).

| File | What | Frames |
|---|---|---|
| [1_diamond.png](1_diamond.png) | A gem turning | 8 of 32 x 32 |
| [2_orb.png](2_orb.png) | A glowing ball with a ring pulsing out of it | 8 of 32 x 32 |
