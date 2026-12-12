# sprite_poc

Standalone PSP program that proves the generated sprites
(`assets/sprite-poc/`) render correctly: loads all 5 PNGs from the memstick,
converts them RGBA → ABGR4444 + pow2-pad + 8x8 swizzle (identical copies of
`src/graphics.c` `convert_8888_to_4444` / `swizzle_fast` /
`get_closest_power_of_2`), draws them on a 480x272 dark-gray screen via PSPGU,
runs ~300 frames, then exits cleanly. Zero changes to game code.

```
make            # build EBOOT.PBP
make deploy     # copy EBOOT.PBP + PNGs to ~/.config/ppsspp/PSP/GAME/SpritePoc/
make run        # launch in PPSSPP
make run        # launch in PPSSPP (dumps framebuffer to frame.raw on memstick)
make clean
```

Proof: the program dumps its own rendered framebuffer (frame 10) to
`ms0:/PSP/GAME/SpritePoc/frame.raw`; convert with
`magick -size 480x272 -depth 8 RGBA:frame.raw framebuffer.png` — shows
player_ship, enemy, coin, tile, powerup. File list is generated from
`assets/manifest.json` (gen_filelist.py), not hardcoded.
