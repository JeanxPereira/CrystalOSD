# The Browser's 3D icon draw (EE side)

Builds: **HDD OSD 1.10U** (canon) and **ROM 2.30**; NTSC and PAL. Every address names its build (HDD / ROM in the tables).
*Verified* means `References/scripts/verify_browser_icon_draw.mjs` recomputes the value from probed inputs and it equals what the console wrote, bit for bit (floats) or word for word (integers). *Measured* means seen in a capture and not recomputed. *Read* means taken from the disassembly (`References/scripts/asm.mjs`, address range given).

This page covers the EE side of one card-row item's 3D icon: the item's world matrix, its lights, the view-projection matrix, the cull, the slot's kick and the weight tracks. The VU1 program that draws the slot's geometry is in `browser-icon-vu1.md`. The icon is not yet in the app (see `facts/README.md`).

The verifier is `References/scripts/verify_browser_icon_draw.mjs`. Its 25 captures are the manifest entries that name it in `References/scripts/run_all.manifest.json`, filtered by `icon_draw`; each runs with its entry's `CLOCK_BUILD` (and `CLOCK_VIDEO=pal` on the two PAL captures). Its verdict is `FOUND` on all 25. The counts below are the verifier's output for each capture.

## 1. Captures

Columns: items (the item mode words the verifier saw); draws (calls to the draw function, all of them); culled (HDD OSD only; ROM 2.30 has no cull); kicks (the slot's kick followed the draw); values equal (every compared value, all equal); verdict.

| Capture | Build | Video | Items (modes) | Draws | Culled | Kicks | Values equal | Verdict |
|---|---|---|---|---|---|---|---|---|
| `hddosd-110U-browser-icons-edge` | HDD OSD | NTSC | 231 (0, 1, 3, 12, 13) | 231 | 102 | 129 | 53893 | FOUND |
| `hddosd-110U-browser-icons-math` | HDD OSD | NTSC | 93 (3, 13) | 93 | 0 | 93 | 20056 | FOUND |
| `hddosd-110U-browser-icons-math-card` | HDD OSD | NTSC | 351 (-1, 3, 13) | 438 | 0 | 438 | 83874 | FOUND |
| `hddosd-110U-browser-icons-math-detail` | HDD OSD | NTSC | 468 (-1, 3, 13) | 679 | 0 | 679 | 125183 | FOUND |
| `hddosd-110U-browser-icons-math-fade` | HDD OSD | NTSC | 75 (3, 13) | 75 | 0 | 75 | 16173 | FOUND |
| `hddosd-110U-browser-icons-math-keys` | HDD OSD | NTSC | 123 (3, 13) | 123 | 0 | 123 | 26525 | FOUND |
| `hddosd-110U-browser-icons-math-light` | HDD OSD | NTSC | 87 (3, 13) | 112 | 0 | 112 | 21163 | FOUND |
| `hddosd-110U-browser-icons-math-progs-a` | HDD OSD | NTSC | 123 (3, 13) | 123 | 0 | 123 | 26813 | FOUND |
| `hddosd-110U-browser-icons-math-progs-b` | HDD OSD | NTSC | 123 (3, 13) | 123 | 0 | 123 | 27305 | FOUND |
| `hddosd-110U-browser-icons-math-reject` | HDD OSD | NTSC | 195 (3, 13) | 195 | 60 | 135 | 41994 | FOUND |
| `hddosd-110U-browser-icons-math-states` | HDD OSD | NTSC | 195 (0, 1, 3, 12, 13) | 195 | 0 | 195 | 50350 | FOUND |
| `hddosd-110U-browser-icons-math-stress` | HDD OSD | NTSC | 93 (0, 1, 12) | 140 | 0 | 140 | 30821 | FOUND |
| `hddosd-110U-browser-icons-trace` | HDD OSD | NTSC | 21 (3, 13) | 21 | 0 | 21 | 4528 | FOUND |
| `hddosd-110U-pal-browser-icons-math` | HDD OSD | PAL | 93 (3, 13) | 93 | 0 | 93 | 20056 | FOUND |
| `rom-0230A-browser-icons-edge` | ROM 2.30 | NTSC | 160 (1, 3, 12) | 160 | - | 160 | 26807 | FOUND |
| `rom-0230A-browser-icons-math` | ROM 2.30 | NTSC | 56 (3) | 56 | - | 56 | 7643 | FOUND |
| `rom-0230A-browser-icons-math-keys` | ROM 2.30 | NTSC | 76 (3) | 76 | - | 76 | 10372 | FOUND |
| `rom-0230A-browser-icons-math-light` | ROM 2.30 | NTSC | 52 (3) | 77 | - | 77 | 10731 | FOUND |
| `rom-0230A-browser-icons-math-progs-2` | ROM 2.30 | NTSC | 78 (3) | 78 | - | 78 | 10724 | FOUND |
| `rom-0230A-browser-icons-math-progs-4` | ROM 2.30 | NTSC | 78 (3) | 78 | - | 78 | 10880 | FOUND |
| `rom-0230A-browser-icons-math-progs-6` | ROM 2.30 | NTSC | 78 (3) | 78 | - | 78 | 11036 | FOUND |
| `rom-0230A-browser-icons-math-progs-8` | ROM 2.30 | NTSC | 76 (3) | 76 | - | 76 | 10905 | FOUND |
| `rom-0230A-browser-icons-math-states` | ROM 2.30 | NTSC | 124 (0, 1, 3, 12) | 124 | - | 124 | 24337 | FOUND |
| `rom-0230A-browser-icons-math-stress` | ROM 2.30 | NTSC | 56 (0, 1, 12) | 83 | - | 83 | 17495 | FOUND |
| `rom-0230E-pal-browser-icons-math` | ROM 2.30 | PAL | 56 (3) | 56 | - | 56 | 7643 | FOUND |

Every kick has its weights compared (kicks and weights counts are equal in all 25). Draws whose view-projection argument is not the page's own VP (the verifier's "another matrix" count: HDD card 87, detail 126, light 25, stress 47; ROM light 25, stress 27) are culled and kicked through their own VP, which the verifier uses as given; that VP is not recomputed. Lights called from other callers (85 in the HDD detail capture) are counted and not compared.

Controls, from the same runs. The item's control (one input moved by one step) and the draw's VP control differ from the console on every item: the item control in all 25 captures; the draw's VP control in every draw except 2 (HDD card), 2 (HDD detail), 26 (HDD light) and 26 (HDD stress). The weights' time control (the frame counter moved by one) differs only where the tracks depend on time: HDD edge 59 of 129 kicks, HDD keys 20 of 123, HDD progs-a 107 of 123, HDD progs-b 108 of 123; ROM edge 123 of 160, ROM keys 36 of 76, ROM progs-2 65 of 78, progs-4 67 of 78, progs-6 67 of 78, progs-8 65 of 76.

Mutation: `node References/scripts/mutate.mjs verify_browser_icon_draw.mjs --captures 40 --limit 600` kills 97 of 115 mutants. The 18 survivors are on lines 106, 107, 126, 128, 157, 200, 216, 217, 249 and 290 (section 9).

## 2. Call chain

*Read* (`asm.mjs`; the call sites are the `jal`/`j` addresses):

- The page root, HDD `0x002527A8` (ROM `0x0024C238`), calls `0x00254690` at `0x00252824` (`0x254690..0x2546D0`), which jumps to the card row `0x002599C8` (`0x2599C8..0x259FAC`; ROM `0x00252E48`) at `0x002546C0`.
- `0x002599C8` calls the page lights `0x00256450` at `0x00259B3C` (ROM `0x0024FB78`), the visible list `0x00259820` at `0x00259DBC`, the angle setter `0x00257860` (`0x257860..0x257FCC`) at `0x00259CE4`, and the item loop's `0x00259770` at `0x00259EE4` (`0x259770..0x259818`).
- `0x00259770` calls the mesh entry `0x00259240` (`0x259240..0x25941C`; ROM `0x00252100`) at `0x002597F0` when the item's flag at `+0x680` is 1, and `0x00259420` (`0x259420..0x25953C`) at `0x00259808` otherwise. `0x00259420` reaches `0x00248D48` (`0x248D48..0x249158`). **That path is not covered by any verifier here.**
- `0x00259240` calls the item lights `0x00256520` (ROM `0x0024FC60`) at `0x0025930C` and `0x0025931C` (section 3), and the draw `0x002567D0` (`0x2567D0..0x2569BC`; ROM `0x0024FF30`) when the page is near (section 6).

## 3. The item's world matrix

Verified on all 25 captures (`item: L, R, P`, `item: W = page matrix x L`, `item: scale`, `item: S`).

Item record, 0x6A0 bytes in both builds; the item pointer is `a0` at the entry:

| Field | Offset | Content |
|---|---|---|
| angles R | `+0x00`, `+0x04`, `+0x08` | x, y, z; wrapped as below |
| position P | `+0x10` | x, y, z |
| scale | `+0x60` | float |
| flags | `+0x90` | word |
| stamp | `+0x94` | word; the draw's fifth argument (`t0`) |
| mode | `+0x130` (HDD) / `+0x110` (ROM) | word |
| world matrix W | `+0x20` | written by the entry |
| slot | `+0x684` | word |
| index | `+0x694` | word |

With `L = TransMatrix(RotMatrix(unit, R), P)` and `W = MulMatrix(page matrix, L)`:

1. `R` = the three angles, each wrapped to [-pi, pi] by `0x0024DFC8` (HDD `0x24DFC8..0x24E064`; ROM `0x00247AE8`). The wrap tests the angle against a bound (HDD: `0 < x ? c0 < x : c1 < -x`; ROM: `|x|` against a double at `0x002C5768`), subtracts `trunc(x / turn) * turn` when outside, then if `high < y` returns `y - back`, and if `y < low` returns `y + forth`. The constants are seven words at HDD `0x0036FDC0` (ROM `0x002C83B0`, five words).
2. Mode 1 or 12: `P.y -= drop` (`drop` = 6.4, HDD `0x0036FEFC`), `item+0x60 *= grow` (`grow` = 1.1, HDD `0x0036FF00`), stored back every call; `R.y` is the item's `+0x04` wrapped.
3. Mode 0: `R.y = wrap(R.y + eighth)` with `eighth` = pi/8 (HDD `0x0036FF04`).
4. HDD only: `S` = `(128 - [0x004E70FC]) * 2^-7` when `[0x00310CE8] != 5`, else 1.0; `S` is the return of `0x00264498` (`0x264498..0x2644E4`, *read*). `S` differs from 1 only in `hddosd-110U-browser-icons-math-fade` among the captures (*measured*, `item: S`). ROM 2.30 has no `S`.
5. Scale: `item+0x60`, times `S` on HDD OSD. Rows 0 to 2 of `L` are multiplied by it.
6. `W` = `MulMatrix(root+0x30, L)`, written to `item+0x20`; `root` is the entry's `a1` (0x100 bytes probed). The page matrix at `root+0x30` is a probed input; its writer is `0x00254578`, see `browser-transition.md`. `root.z` is `root+0x08`.

Item lights: `0x00256520` (HDD `0x256520..0x2565D0`; ROM `0x0024FC60`) is called exactly when the mode is 1 or 12 (verified, all items). Its argument is `index - 1` when `flags & 0x4000`, or when `(stamp - [0x003709A0]) < [0x00370960]` (signed), or when `[0x003706F8]` is 3 (ROM: `0x002C8E44`, `0x002C8DF8`, `0x002C8CE0` and the value 2); otherwise 23. Verified: `item: 256520 argument`, 58 of 58 in the edge capture.

## 4. Angles

*Measured*: the item record probed at the entry (`0x259240`, ROM `0x252100`, `a0:0x6a0` in `verify_browser_icon_draw.mjs`). Every captured item has `z = 0` and `|x| <= pi`. The x lane is pi/2 for every item except 25 items each in the HDD card and detail captures, which have flags `0x406` (flag `0x400` set) and a nonzero y lane (samples -0.060, -0.121, -0.181, -0.242). No ROM capture has a nonzero y lane. The verifier's `item: L, R, P` compares the wrapped angles of every item, so the values above are the inputs of verified outputs; no script prints this histogram (Open).

*Read*: `0x0025A458` (`0x25A458..0x25A4EC`) zeroes the angles at creation; `0x00257860` sets `(pi/2, 0, 0)` for visible items with flag 4 and without `0x400`; flag `0x800` rewrites `item+4`; flag `0x400` interpolates the angles through `0x002577A8` (`0x2577A8..0x25785C`) over 26 frames (21 in PAL).

## 5. The page's view-projection

`0x00248BA0` (HDD `0x248BA0..0x248CE0`; ROM `0x00242DA8`) builds the view-projection into `0x002BB360` (ROM `0x0029BD90`). Verified: `VP: camera matrix (CameraMatrix)`, `VP: view-screen matrix (ViewScreenMatrix)`, `VP: view-projection (MulMatrix)` and `VP: camera directions (sinf, cosf)`, equal in all 25 captures.

- The camera block: position at `0x002BB2C0` (ROM `0x0029BCF0`), three angles at block `+0x10`. `zd = (cos a * sin b, sin a, cos a * cos b)`, `yd = (sin c, cos c, 0)`; `CameraMatrix(block+0x20, position, zd, yd)`. `sinf` and `cosf` are the libm model (`References/model/opening-libm.mjs`).
- `ViewScreenMatrix(f12, 1, yScale, 2048, 2048, 1, [0x0036FD8C], 1, 65536)` with `f12 = [0x003705D8]` (ROM `[0x002C8B18]`) and `yScale` = `[0x0036FD88]` when the PAL flag `[0x003706B0]` is set, else `[0x0036FD84]` (ROM `[0x002C8370]`; PAL flag `[0x002C8C08]`).
- `VP = MulMatrix(screen, camera)`.
- *Read*: `0x00248CF0` (HDD `0x248CF0..0x248D44`) is the only writer of the camera block: it sets the camera angles and position to 0 and `[0x003705D8] = 1024.0`, then jumps to `0x00248BA0`.
- *Measured*: the camera angles are 0 in the HDD edge, card, reject and stress captures and in the ROM edge and stress captures (the verifier's probes of the draw's camera block). So `sinf` and `cosf` are exercised only at 0. The angle control (one ulp) differs, but at 0 that step is a denormal, so the control is weak.

## 6. The draw: cull and kick

`0x002567D0` (HDD) / `0x0024FF30` (ROM) receives `a0` = slot, `a1` = W, `a2` = VP, `a3` = time (the frame counter's low word), `t0` = the item's stamp (`+0x94`). Verified: `2567D0 arguments (slot, W, VP, offset)`, `2567D0 time argument is the frame counter`.

- Called exactly when `40.0 < root.z` (verified in all 25 captures). In every capture `root.z` is 200 (HDD) or 160 (ROM), so the other branch is not reached (*measured*).
- The loaded flag is the byte `0x004DA780 + slot` (HDD) or `0x002ADDD0 + slot` (ROM). The kick follows the draw exactly when the flag is nonzero and the slot is not culled (verified, all 25).
- **HDD only: the cull.** `M = MulMatrix(VP, W)` (`draw: M = VP x W`). The eight corners of the slot's box, read at `0x00426D40 + 32 * slot` (min at +0, max at +16): c0 = (maxx, maxy, maxz), c1 = (minx, maxy, maxz), c2 = (minx, miny, maxz), c3 = (maxx, miny, maxz), c4 to c7 the same with minz. Each corner is transformed by `M`, divided by its w, and x, y, z, w are multiplied by 16 and converted with `cvt.w` (`sceVu0RotTransPersN`; `draw: corners through RotTransPersN`). Culled when any corner has x or y above `0xFFFF`, or z above `0xFFFFFFF`, compared unsigned.
  - Culling is exercised: edge culls 102 of 231, reject 60 of 195 (`draw: cull outcome`, all equal).
  - The exact boundary is not exercised: the mutant `>` to `>=` at line 249 survives.
- ROM 2.30 has no cull test.
- The kick `0x0023A7F8` (HDD `0x23A7F8..0x23A890`; ROM `0x00236E38`). After the cull, `0x002567D0` calls, in order: `0x0024C200(1, 2)` (`0x256954`), `0x0023A708(0x3A98)` (`0x25695C`), `0x0023A478(VP)` (`0x256964`), `0x0023A898(slot, W)` (`0x256970`), `0x0023ACC0(slot, time, offset)` (`0x256980`), `0x0023A7F8(slot)` (`0x256988`). *Read*.

The header card icon at the top left of a memory card page is drawn by this same function, with its own record, world matrix and view-projection; see `browser-icon-header.md`.

## 7. Weights and tracks

`0x0023ACC0` (HDD `0x23ACC0..0x23AEB4`; ROM `0x00237300`) writes the slot's weights to `0x002A8100 + 0xE0 * slot` (ROM `0x00277280 + 0xE0 * slot`). Verified: `weights: shape weights at the kick`, every kick in every capture.

- The track count of slot `s` is the word at `0x0041EEB4 + 4s` (ROM `0x0038AE84`). The tracks start at `tr = 0x0041EF64 + 0x2D8 * s` (ROM `0x0038AF34`); the track used is `A = tr + [tr+4] * 0x2D0`, with divisor `[A+8]`, speed `[A+0xC]` (float), offset `[A+0x10]` and shape count `[A+0x14]`.
- Phase: `(cvt.w(time * speed) + offset + t0) mod divisor`, unsigned. A negative `time` is halved and doubled before the product (`0x0023ADB8`, *read*).
- Shape `i` has an index and a key count at `A + 0x18 + 0x58 i`, and its keys (time, value pairs, up to 0x50 bytes) at `A + 0x20 + 0x58 i`. `0x0023AEB8` (HDD `0x23AEB8..0x23AFC4`; ROM `0x002374F8`) gives the value: `t < time0` gives value0; a key count of 0 gives 0; otherwise `s * v(a+1) + (1 - s) * v(a)` between the keys around `t`. The index receives the value.
- Frame counter dependence (*measured* from the time control): the weights depend on the frame counter in the HDD edge (59 of 129 kicks), keys (20 of 123), progs-a (107 of 123) and progs-b (108 of 123) captures, and in the ROM edge (123 of 160), keys (36 of 76), progs-2 (65 of 78), progs-4 (67 of 78), progs-6 (67 of 78) and progs-8 (65 of 76) captures. Negative counters occur in HDD keys (48 kicks) and stress (58), and ROM keys (32) and stress (40); they are verified like the rest.

Frame counter: 64-bit at `0x00370698` (HDD; ROM `0x002C8BF0`). *Read* at `0x0024F084` (inside the browser thread proc `0x0024F008`): `ld`, `daddiu` +1, `bgez` skips the store when the value is non-negative, otherwise `sd` stores 0. The draw takes the low word. Verified: `frame counter: +1 per frame` on every pair of consecutive frames of the captures. The counter written by a capture is counted as stimulated and its jump skipped (one jump in each of the HDD keys, ROM keys and ROM stress captures).

## 8. Lights

Two paths compute the normal light matrix (libvu0 `NormalLightMatrix`) and the colour matrix (`LightColorMatrix`, with the ambient in its fourth row), then call `0x0023A580` (HDD `0x23A580..0x23A700`; ROM `0x00236BC0`), which stores the colour matrix at `0x002A7F88` and the normal matrix at `0x002A7FD0` (ROM `0x00277108`, `0x00277150`). Verified in every capture: `lights: NormalLightMatrix`, `lights: LightColorMatrix with ambient`, `lights: 0x0023A580 stores the colour matrix` and `... the normal matrix`.

- **Row path** `0x00256450` (ROM `0x0024FB78`), called by the card row (`0x00259B3C`): `k = (a0 == 10)` (HDD) or `(a0 == 1)` (ROM). Directions at `0x002BD7B0 + 0x30 k + 0x10 i` (ROM `0x002ADCE0`), colours at `0x002BD810` (ROM `0x002ADD40`), ambient at `0x002BD870 + 0x10 k` (ROM `0x002ADDA0 + 0x10 k`). ROM 2.30 with `a0 == 0` and `a1 == 6` takes its ambient from `0x002ADDC0` (exercised in `rom-0230A-browser-icons-math-stress`).
- **Item path** `0x00256520` (ROM `0x0024FC60`), modes 1 and 12 (section 3). Its argument `a0` (the index of section 3) is wrapped to `slot = a0 < 0x64 ? a0 : 0`. Three colour steps are `cycle(slot + 46)`, `cycle(slot + 58)`, `cycle(slot + 70)` (stored at the draw's `sp+0x90`, `0x0023FDB8`; verified `lights: 0x0023FDB8 colour steps`, 174 of 174 in the edge capture), where `cycle(n)` is the 36-step cycle `0x0023FD40`: `r = n mod 36`; `128 - trunc(r * 128 / 15)` for `r < 15`; 0 for `r < 21`; `trunc((r - 21) * 128 / 15)` otherwise. The ambient is `[c1 * 2^-7, c2 * 2^-7, c3 * 2^-7, 1]`. Directions and colours of the page tables are at `0x002BD7E0` and `0x002BD840` (ROM `0x002ADD10`, `0x002ADD70`).

## 9. Mutation and what is unexercised

`mutate.mjs` kills 97 of 115. The 18 survivors, by line:

- Lines 106 and 107 (`<` to `<=` in the wrap): `|x|` never exceeds pi, so the wrap's boundary branches are not reached.
- Lines 126 and 128 (the angle lanes of modes 1, 12 and 0): the y lane is nonzero in 25 items of two HDD captures only; the mode 0 items of the HDD edge and stress captures have a zero y lane.
- Line 157 (the cycle's bounds): four survivors. Each changes the value only at `r = 15` or `r = 21`, where both branches give 0: output-neutral.
- Lines 200, 216, 217 (phase at or above 2^31, and the halving for a negative time): run in the captures, output-neutral.
- Line 249 (the cull's boundary): the exact boundary value is not reached.
- Line 290 (the `40.0 < root.z` test): the false branch is never reached (`root.z` is 200 on HDD, 160 on ROM).

The survivors are unexercised inputs, not unreachable code.

## 10. The .ico decode verifier

The device icons' member decode is a separate step, verified by `References/scripts/verify_ico_decode.mjs` against the model `References/model/browser_icons.mjs`. It expands the `.ico` member, parses it and decodes it (RLE16 where the member uses it) to the vertex packet, texture packet, shape count, header float, keyframe table and position box (HDD OSD), and compares every 128 x 128 PSMCT16 upload to DBP `0x3A98` with a loaded texture and with the GS memory. Its 24 captures are the manifest entries that name it. Every one gives `FOUND`:

| Build | Captures | Loads per capture (rejected) | Uploads per capture | Negative controls per capture |
|---|---|---|---|---|
| HDD OSD 1.10U (15 captures) | `hddosd-110U-browser-icons-*` | 1 to 4 (the five `stim-rej` captures: 4 rejected each) | 0 to 126 | 35 to 66 |
| ROM 2.30 (9 captures) | `rom-0230A-browser-icons-*` | 2 to 3 (the five `stim-rej` captures: 3 rejected each) | 0 to 78 | 32 to 61 |

GS memory is compared in every capture that uploads (`GS memory equal`). The `stim-*` captures write their stimulus into memory; the counts describe that stimulated state. Negative controls repeat every comparison on a copy of the records with one value changed, and each changed copy must be refused.

## 11. Open

- The page root's matrix (`root+0x30`) is a probed input here; its writer and ease are in `browser-transition.md`.
- Mode 0's path `0x00259420` (via `0x00248D48`) is not covered by any verifier here; the mode 0 items of the HDD edge, states and stress captures enter at `0x00259240`.
- The y lane and the angle histogram of section 4 are measured from the item probe; no script prints them. Script that would settle the counts: `verify_browser_icon_draw.mjs` with a counting line added to its probe read, on the HDD card and detail captures.
- Angles: `z` is never nonzero and `|x|` never exceeds pi in any capture, so the wrap's boundary branches (section 3) and the z lane are unexercised. Script that would settle it: `verify_browser_icon_draw.mjs` on a capture with an item whose angles lie outside [-pi, pi] or whose z is nonzero.
- The cull's exact boundary (`>` against `>=`) and the `40.0 < root.z` false branch: unexercised (section 9).
- The camera angles are 0 in the captures checked (section 5); `sinf` and `cosf` are verified only at 0. Script that would settle it: `verify_browser_icon_draw.mjs` on a capture with a moved camera block.
- The wrap of the item path's argument at 0x64 (section 8, `a0 < 0x64 ? a0 : 0`): whether any capture reaches an argument of 0x64 or more is not measured. Script that would settle it: `verify_browser_icon_draw.mjs` with a count of the `0x00256520` argument added to its probe read.
