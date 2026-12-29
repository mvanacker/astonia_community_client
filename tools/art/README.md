# Astonia 4 art pipeline: 3D characters

The male warrior player character is drawn live as a skinned, animated 3D model over the existing 2D world, with free 360 degree facing. Everything is built from scripts in this folder; nothing is downloaded.

## One command

From the repository root (Blender 4.4 or newer, tested with 5.3):

```
"C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --factory-startup --python tools/art/warrior.py
```

This builds the model, rig and actions procedurally and writes:

- `res/models/warrior.a4m`: the baked model the client loads (about 250 KB, committed).
- `tools/art/out/warrior.blend`: the scene, with the measured camera and key light, to open and tweak in Blender.
- `tools/art/out/warrior.glb`: the same rig and actions as glTF, for other tools.

It takes about 3 seconds. `tools/art/out/` is gitignored.

## Files

- `measure_projection.py`: measures the original art in `res/gx1.zip` and writes `projection.json` (camera elevation, pixels per tile, sprite anchor, figure height, light direction). Plain Python with Pillow and numpy.
- `projection.json`: the measured values (committed).
- `warrior.py`: Blender script: model, armature, actions, bake to `.a4m`, `.blend` and `.glb`.
- `proof.c`, `proof.py`: render proof pictures through the client's own model code without starting the game (see below).

## What was measured

- Floor tiles are 40x20 diamonds (the engine steps 20 px right and 10 px down per tile along a map axis), so the camera is orthographic at 30 degrees elevation, looking along a diagonal of the tile grid, at 28.28 px per tile edge (40 / sqrt 2) at 1x. One world unit is one tile edge.
- Character sprites are 120x240 PNGs whose centre is drawn on the tile centre. The old warrior stands 45 to 47 px tall above that point, which makes him 1.84 tiles tall; the model is 1.86.
- The old art is brighter on the left and on top: the key light defaults to the upper left (azimuth -60, elevation 50).
- At 1280x720 the client runs at scale 1 (it needs 1600 px of width for scale 2), so the 1x size is what you see.

## Model and actions

Low-poly stylized warrior: plate armour over a tunic, trousers, boots, hair, a sword in the right hand and a round shield on the left arm. 17 bones: root, hips, spine, chest, head, and per side upper arm, forearm, hand, thigh, shin, foot. Every part is weighted fully to one bone (rigid skinning), which suits the faceted style.

Actions (24 fps samples; the client stretches each over the server's duration for it):

| model action | frames | client actions |
|---|---|---|
| idle | 48, loops | 0 idle, 60 idle animated (runs on real time) |
| walk | 16, loops | 1 walk (one stride cycle per tile step) |
| attack1 | 16 | 4 (overhead chop) |
| attack2 | 16 | 5 (horizontal slash) |
| attack3 | 16 | 6 (thrust) |
| use | 16 | 7 use, 24 give |
| take | 16 | 2 take, 3 drop |
| cast | 16 | 10/11 fireball, 12/13 lightning ball, 17/18 bless other, 20/21 heal other (the two server actions are the two halves) |
| cast_self | 16 | 14 magic shield, 15 flash, 16 bless self, 19 heal self, 22 freeze, 23 warcry, 25/26 earth, 27/28 pulse |
| die | 24 | 50 |

Player colours: the tunic, trousers and hair carry colour keys 1, 2 and 3, replaced by the character's chosen colours c1, c2, c3, like the green, blue and red areas of the old sprites.

## The .a4m format (version 1)

Little-endian throughout. Matrices are 3x4 row-major floats (rotation and scale in the first three columns, translation in the fourth), model space, Z up, one unit per tile edge, the rest pose facing -Y.

Header (32 bytes):

| offset | type | field |
|---|---|---|
| 0 | char[4] | magic `A4M\0` |
| 4 | u16 | version (1) |
| 6 | u16 | header size (32; readers skip to this offset, so later versions can grow the header) |
| 8 | u32 | vertex count (at most 65535) |
| 12 | u32 | index count (a multiple of 3) |
| 16 | u16 | bone count (at most 64) |
| 18 | u16 | action count |
| 20 | f32 | sample rate of the actions (fps) |
| 24 | 8 bytes | reserved, zero |

Then, in order:

1. Vertices, 40 bytes each: position f32[3], normal f32[3], colour u8[4] (sRGB, alpha 255), bone indices u8[4], bone weights u8[4] (sum 255), colour key u8 (0 fixed, 1..3 player colour c1..c3), part u8 (0 body, 1 sword, 2 shield), 2 bytes padding. Vertices are not shared between faces, so normals are flat.
2. Indices: u16 per index, three per triangle, faces counter-clockwise seen from outside; 2 bytes of padding if the count is odd.
3. Bones, 84 bytes each, parents before children: name char[32] (zero padded), parent i16 (-1 for the root), 2 bytes padding, bind matrix f32[12] (the bone's rest pose in model space).
4. Actions, each: name char[32], frame count u16, flags u16 (bit 0: loops), then frame count x bone count pose matrices f32[12] (each bone's posed matrix in model space). The skinning matrix is pose x inverse(bind). Looping actions do not repeat their first frame at the end.

The loader (`src/game/model3d.c`) checks every count and index against the file size and rejects anything out of range.

## In the client

- `src/game/model3d.c`: pure code, no SDL: parse, sample (interpolating between frames), CPU skinning, the iso projection, per-vertex lighting, back-face culling and a back-to-front triangle sort. Tested in `tests/test_model3d.c`.
- `src/sdl/sdl_model.c`: draws the triangle list with `SDL_RenderGeometry`, into an offscreen texture at 3x and scaled down with linear filtering for smooth edges.
- `src/game/model3d_game.c`: the hook. The map code still queues the character's sprite on the display list, so it sorts with walls and objects exactly as before; for male warriors (base sprites 80 to 89) the entry becomes a model draw. The action phase follows the client's step and duration plus the smooth camera's sub-tick fraction, so a walk still takes the tile step time. Facing follows the direction of motion or action and turns at a limited rate (720 degrees per second) instead of snapping; your own character looks at the mouse cursor while idle.
- What the hands hold follows the server's sprite choice: sword for 86, 87 and 89, shield for 86, nothing for 85. Torches (88, 89) are not modelled yet.

## Try it live

Type these in the chat line (they stay until the client restarts):

- `#model`: toggle 3D model / classic sprites (also `#model on`, `#model off`).
- `#model elev 30`: camera elevation in degrees for the model (the 2D world stays as it is).
- `#model zoom 1`: model size.
- `#model light -60 50`: key light azimuth (0 = from the camera, -90 = from screen left) and elevation.
- `#model key 0.75`, `#model amb 0.45`: key and ambient light strength.
- `#model ss 3`: edge smoothing (1 = off, up to 4).
- `#model turn 720`: turn rate in degrees per second.
- `#model cursor 0`: stop facing the mouse cursor when idle.
- `#model info`, `#model reset`.

A god character keeps its creation sprite (2), which is not a male warrior sprite; `#ps 86` makes your own character use the male warrior sprite locally.

## Proof pictures without the game

```
python tools/art/proof.py [--variants] [--elevation 30] [--zoom 1] [--light -60 50] [--key 0.75] [--amb 0.45] [--ss 3]
```

Builds `proof.c` with the MSYS2 clang64 toolchain and draws the model through `model3d.c` and `sdl_model.c` with SDL's software renderer onto real floor tiles from `gx1.zip`, next to the original warrior sprites. Writes `tools/art/out/proof.png` (and with `--variants`: `proof_ss1.png` without edge smoothing, and three elevations times two lightings). Rows: old idle in its 8 directions, the model at the same 8 facings, the model at 16 facings, old and new walk, old and new attack, then slash, cast and die.
