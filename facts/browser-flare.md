# The Browser's selection flare

Builds: **HDD OSD 1.10U** (canon) and **ROM 2.30**; NTSC and PAL. Every address names its build: the HDD OSD address first, the ROM 2.30 address in brackets where it differs.

*Verified* means `References/scripts/verify_browser_flare.mjs` recomputes the value from the EE memory its capture probed, and the console's value equals it bit for bit (floats) or word for word (integers and GS words). *Measured* means seen in a capture and not recomputed. *Read* means taken from the disassembly (`References/scripts/asm.mjs`, or `ida_osd.py` for ROM 2.30), address given.

The flare is the selection glow of a memory card page's device row and save grid: two textured sprites drawn at the selected item's screen position, added to the frame by a blend. Its position follows the item through three eases and a colour step, all computed once per frame by a tick.

The verifier's 42 manifest entries in `References/scripts/run_all.manifest.json` are the captures of section 1. `node References/scripts/run_all.mjs --filter flare --jobs 2` gives 42 of 42; every verdict is `FOUND`.

## 1. Captures

Columns: writes (*natural*: nothing written; *stimulated*: the capture's header lists memory writes, which the verifier reads from the `-stim-` name); modes by tick (the mode word `0x3706D0`, or ROM `0x2C8C34`, at each tick: 0 the grid, 2 the HDD device row, 1 the ROM device row); comparisons equal; draws word for word (every GS word of the draw); control differs (the verifier's control run, every input moved one step: the number of comparisons that differ). Each verdict is `FOUND`.

| Capture | Build | Video | Writes | Modes by tick | Comparisons equal | Draws word for word | Control differs |
|---|---|---|---|---|---|---|---|
| `hddosd-110U-browser-flare-focus` | HDD OSD | NTSC | natural | 0: 39, 2: 91 | 2327 | 129 | 1170 |
| `hddosd-110U-browser-flare-open` | HDD OSD | NTSC | natural | 0: 93 | 1860 | 93 | 1080 |
| `hddosd-110U-browser-flare-pal-open` | HDD OSD | PAL | natural | 0: 93 | 1860 | 93 | 1080 |
| `hddosd-110U-browser-flare-root` | HDD OSD | NTSC | natural | 0: 76, 2: 49 | 2353 | 125 | 1133 |
| `hddosd-110U-browser-flare-scroll` | HDD OSD | NTSC | natural | 0: 125 | 2500 | 125 | 1261 |
| `hddosd-110U-browser-flare-stim-clear` | HDD OSD | NTSC | stimulated | 0: 75 | 1448 | 62 | 692 |
| `hddosd-110U-browser-flare-stim-clear2` | HDD OSD | NTSC | stimulated | 0: 46 | 920 | 46 | 455 |
| `hddosd-110U-browser-flare-stim-early` | HDD OSD | NTSC | stimulated | 0: 45 | 900 | 45 | 446 |
| `hddosd-110U-browser-flare-stim-float` | HDD OSD | NTSC | stimulated | 0: 35 | 700 | 35 | 362 |
| `hddosd-110U-browser-flare-stim-mramp` | HDD OSD | NTSC | stimulated | 0: 35, 2: 90 | 2230 | 125 | 1071 |
| `hddosd-110U-browser-flare-stim-mwrap` | HDD OSD | NTSC | stimulated | 0: 75 | 1500 | 75 | 739 |
| `hddosd-110U-browser-flare-stim-sheet` | HDD OSD | NTSC | stimulated | 0: 35 | 700 | 35 | 345 |
| `hddosd-110U-browser-flare-stim-size` | HDD OSD | NTSC | stimulated | 0: 77 | 1540 | 77 | 701 |
| `hddosd-110U-browser-flare-stim-tail` | HDD OSD | NTSC | stimulated | 0: 55 | 1100 | 55 | 561 |
| `hddosd-110U-browser-flare-stim-tint` | HDD OSD | NTSC | stimulated | 0: 45 | 900 | 45 | 578 |
| `hddosd-110U-browser-flare-pal-stim-clear` | HDD OSD | PAL | stimulated | 0: 76 | 1520 | 76 | 752 |
| `hddosd-110U-browser-flare-pal-stim-early` | HDD OSD | PAL | stimulated | 0: 46 | 920 | 46 | 457 |
| `hddosd-110U-browser-flare-pal-stim-focus` | HDD OSD | PAL | stimulated | 0: 126 | 2520 | 125 | 1216 |
| `hddosd-110U-browser-flare-pal-stim-focus2` | HDD OSD | PAL | stimulated | 0: 39, 2: 86 | 2242 | 124 | 1092 |
| `hddosd-110U-browser-flare-pal-stim-mwrap` | HDD OSD | PAL | stimulated | 0: 76 | 1520 | 76 | 751 |
| `hddosd-110U-browser-flare-pal-stim-scroll` | HDD OSD | PAL | stimulated | 0: 125 | 2500 | 125 | 1235 |
| `rom-0230A-browser-flare-open` | ROM 2.30 | NTSC | natural | 0: 95 | 1900 | 95 | 1094 |
| `rom-0230A-browser-flare-root` | ROM 2.30 | NTSC | natural | 0: 76, 1: 49 | 2500 | 125 | 1359 |
| `rom-0230A-browser-flare-scroll` | ROM 2.30 | NTSC | natural | 1: 125 | 2500 | 125 | 1625 |
| `rom-0230A-browser-flare-stim-aim` | ROM 2.30 | NTSC | stimulated | 0: 76, 1: 54 | 2600 | 130 | 1427 |
| `rom-0230A-browser-flare-stim-clear` | ROM 2.30 | NTSC | stimulated | 0: 75 | 1472 | 68 | 704 |
| `rom-0230A-browser-flare-stim-early` | ROM 2.30 | NTSC | stimulated | 0: 50 | 1000 | 50 | 484 |
| `rom-0230A-browser-flare-stim-gate` | ROM 2.30 | NTSC | stimulated | 0: 76, 1: 54 | 2600 | 130 | 1390 |
| `rom-0230A-browser-flare-stim-m` | ROM 2.30 | NTSC | stimulated | 0: 87, 1: 38 | 2455 | 114 | 1280 |
| `rom-0230A-browser-flare-stim-mramp` | ROM 2.30 | NTSC | stimulated | 0: 75 | 1500 | 75 | 718 |
| `rom-0230A-browser-flare-stim-mwrap` | ROM 2.30 | NTSC | stimulated | 0: 75 | 1500 | 75 | 724 |
| `rom-0230A-browser-flare-stim-sheet` | ROM 2.30 | NTSC | stimulated | 0: 35 | 700 | 35 | 350 |
| `rom-0230A-browser-flare-stim-size` | ROM 2.30 | NTSC | stimulated | 0: 77 | 1540 | 77 | 699 |
| `rom-0230A-browser-flare-stim-slide` | ROM 2.30 | NTSC | stimulated | 0: 35 | 612 | 13 | 271 |
| `rom-0230A-browser-flare-stim-tint` | ROM 2.30 | NTSC | stimulated | 0: 50 | 1000 | 50 | 637 |
| `rom-0230A-browser-flare-pal-stim-clear` | ROM 2.30 | PAL | stimulated | 0: 75 | 1500 | 75 | 750 |
| `rom-0230A-browser-flare-pal-stim-early` | ROM 2.30 | PAL | stimulated | 0: 50 | 1000 | 50 | 483 |
| `rom-0230A-browser-flare-pal-stim-gate` | ROM 2.30 | PAL | stimulated | 0: 71, 1: 59 | 2600 | 130 | 1409 |
| `rom-0230A-browser-flare-pal-stim-m` | ROM 2.30 | PAL | stimulated | 0: 87, 1: 38 | 2435 | 109 | 1264 |
| `rom-0230A-browser-flare-pal-stim-mwrap` | ROM 2.30 | PAL | stimulated | 0: 75 | 1500 | 75 | 729 |
| `rom-0230E-browser-flare-open` | ROM 2.30 | PAL | natural | 0: 91, 1: 4 | 1900 | 95 | 1103 |
| `rom-0230E-browser-flare-root` | ROM 2.30 | PAL | natural | 0: 71, 1: 54 | 2500 | 125 | 1380 |

The stimulated captures run with the same probes as the natural ones; their state is written by memory writes inside the counters' domain (section 9). The PAL stimulated captures set the PAL flag by a write on the NTSC run (`CLOCK_VIDEO=pal`). The natural PAL captures are the PAL boots: `hddosd-110U-browser-flare-pal-open` and `rom-0230E-browser-flare-open`, `-root`.

The control run moves every input one step; the comparisons it makes differ from the console. The verifier prints, per capture, the kinds that the control does not move ("not sensitive to the control"), which are not controlled in that capture; they are listed in each capture's verifier output.

## 2. The tick (HDD OSD `0x00250A40`, ROM `0x00249E60`)

*Read*: the card page root `0x002527A8` (ROM `0x0024C238`) calls the tick at `0x002527B0`. The tick is the first call of the frame's flare work and does, in order:

1. Byte `0x003706D4` [ROM `0x002C8C38`] := 1; this byte gates the draw (section 7).
2. `prev` `0x002BD280` [ROM `0x002AD7F0`] := `cur` `0x002BD270` [ROM `0x002AD7E0`] (`sceVu0CopyVector`).
3. The counter (section 3), at `0x00250980` [ROM `0x00249D20`].
4. The three eases (section 4) and the colour step (section 4).
5. The device row or the grid by the mode word (section 5).

*Verified* (`copy`, `counter`, `ease`, `colour`, `dispatch` in the verifier's count lines) on every capture of section 1.

## 3. The counter

The counter words: the m counter `E0` at `0x003706E0` [ROM `0x002C8C44`], the appear counter `E4` at `0x003706E4` [ROM `0x002C8C48`]. The mode word `0x003706D0` [ROM `0x002C8C34`], the byte `0x00370761` [ROM `0x002C8CFD`], the PAL flag `0x003706B0` [ROM `0x002C8C08`].

- **E4** := min(E4 + 1, 94) on every tick.
- **E0** (*verified*): 0 stays 0; the wrap value (30 NTSC, 25 PAL) goes to 0; any other nonzero value adds 1.
- **HDD OSD**: mode 0 with the byte `0x00370761` nonzero calls the page change `0x00250768` with mode 2. That path is a detour: the verifier counts it and does not compare E0 (E4 is still compared). No HDD OSD capture of section 1 reaches it.
- **ROM 2.30**: mode 1 with the byte `0x002C8CFD` == 0 and E0 == 0 sets E0 := 2 when E4 on entry is 94 or more, otherwise E0 stays 0. Mode 1 with the byte 0 and E0 at the wrap value calls the page change (a detour, counted).
- **Reset** (*read*): E4 is stored 0 by `0x00250628` (store at `0x002506DC`), called from `0x0024EA80` at `0x0024EB0C` in the Browser module's init `0x0024EB38`. Natural captures count E4 up to 94 after the Browser opens (`hddosd-110U-browser-flare-open`, `-pal-open`, `rom-0230A-browser-flare-open`, `rom-0230E-browser-flare-open`), then it stays at 94.

**m (E0) starts on neither build in play.** On HDD OSD no store makes it nonzero: the stores of zero are `0x002506D8`, `0x00250970` and `0x00250A10` (*read*), and the advance in `0x00250980` only increments a nonzero value. Every HDD OSD m branch is reached by writes only. On ROM 2.30 the start is the rule above; in the captures' navigation the byte `0x002C8CFD` is 1, so only the `-stim-m` captures reach it.

## 4. The eases and the colour step

Ease (*verified*, the `ease` count): `ease(n, cur, tgt) = tgt - ((tgt - cur) * (n - 1)) / n`, every operation in single precision (`0x0024DA40`; ROM `0x00247560`; the tick passes the literal counts below, the guard `n < 1` is not reached and not modelled).

| Word | HDD OSD | ROM 2.30 | Target | Frames n |
|---|---|---|---|---|
| D8 | `0x003706D8` | `0x002C8C3C` | DC `0x003706DC` (ROM `0x002C8C40`) | 24 |
| E8 | `0x003706E8` | `0x002C8C4C` | EC `0x003706EC` (ROM `0x002C8C50`) | 44 |
| F0 | `0x003706F0` | `0x002C8C54` | F4 `0x003706F4` (ROM `0x002C8C58`) | 44 |

The ROM word `0x002C8C3C` is also the drift step of the ROM device row (section 5); the tick writes it as D8 first.

Colour step (*verified*, the `colour` count; `0x0024DC00`, ROM `0x00247720`): each of the R, G, B and A words of the colour `0x002BD2C0` [ROM `0x002AD820`] moves toward the target word `0x002BD2D0` [ROM `0x002AD830`] by 2: `cur < tgt ? min(cur + 2, tgt) : max(cur - 2, tgt)` (signed words; the step is `0x0024DBD8`, read).

## 5. The device row and its position

**HDD OSD `0x0024FEB0`** (mode 2; *verified*):

- Position `(-106, -58 + (aspect [0x00370668] == 1 ? -12 : 0), 400, 1)`. Aspect 1 is reached only by `hddosd-110U-browser-flare-stim-mramp`.
- EC (`0x003706EC`, the target of E8): `EC = cvt.w.s(sinf(angle [0x00370850]) * 240) + 928`, with the HDD OSD `sinf` (`References/model/opening-libm.mjs`); the angle is section 5c.
- The ramps of section 5a.

**ROM 2.30 `0x00248FF0`** (mode 1; *verified*): the position drifts toward a target.

- Every frame the counter qword `0x002C8BF0` is read. When it is a multiple of 300 (the gate `0x00249014` takes the result of `0x00263CE0`, which returns 0 then), a new target is drawn: `(rand1 % 80 - 40, rand2 % 40 - 20, 200, 1)`, the two random numbers from the generator `0x00267760` (state * `0x41C64E6D` + `0x3039`, masked `0x7FFFFFFF`; probed at `0x00249024` and `0x00249058`). The target is stored at `0x002AD800`.
- `aim`: out = target - position on x, y, z; distance = the square root of the sum of their squares. The branch for a sum of absolute values above 4000 is not modelled apart: it gives the same answer as the square root (the verifier's comment).
- If the distance is above 64, the velocity `0x002AD810` is normalized (`sceVu0Normalize`) and eased toward the direction over 36 frames (`0x00247680`, the ease at `0x00247560`) on x, y and z. Otherwise the velocity is kept.
- position += velocity * step on x, y and z (`step` is the word `0x002C8C3C`); w is kept; the copy to `cur` `0x002AD7E0`.

### 5a. The E8 and F0 ramps (both device rows)

Applied after the position (*verified*, the `devrow` count):

1. If the page-in counter `[0x0037072C]` [ROM `[0x002C8CCC]`] is below 26 (NTSC) or 21 (PAL): E8 := E8 * q with q = (page-in - c) / c, c = 13 NTSC or 10 PAL; E8 := 0 when q is negative.
2. Otherwise, if m is not zero and E4 is 94 or more: q = (n - m) / n with n = 30 NTSC or 25 PAL; E8 := E8 * q (0 when q is negative). If F4 is above 0: F0 := ((n - m) / d) * `[0x0036FDF0]` (ROM `[0x002C83D8]`) with d = 60 NTSC or 50 PAL, and F0 := 0 when the quotient is negative.

The F0 ramp is reached only by HDD OSD captures (section 9); no ROM 2.30 capture has F4 above 0.

### 5b. The page-in counter (HDD OSD `0x0037072C`; ROM 2.30 not read)

*Read*:

- The Browser init `module_browser_253770` (`0x00253770..0x0025385C`) stores the counter at `0x002537B4`: 26 when the PAL flag `0x003706B0` is 0, 21 when it is not (the `movn` at `0x002537A0`).
- The per-frame update `func_00253488` (section 5c) stores at `0x002534F8` the value `0x0037072C := clamp(0x0037072C + [0x00370734], 0, full)`, where `clamp(x, lo, hi)` is the function `0x0024DFA8` and `full` is 26 (flag 0) or 21 (flag nonzero), set at `0x002534D4`.
- The leave paths store it too: `func_00252B68` at `0x00252BC0` (the counter minus 1, with the step `0x00370734` := -1 at `0x00252BBC`), and `func_00252C48` at `0x00252CE8` (`browser-save-cursor.md`, section 7).

*Measured* (`hddosd-110U-browser-flare-open`): the counter is 26 at each of its 93 ticks. `References/scripts/verify_browser_flare.mjs` reads it at every tick; the E8 it checks in sections 5a and 6 depends on it, and that capture compares equal (`FOUND`).

### 5c. The angle (HDD OSD `0x00370850`; ROM 2.30 not read)

*Read*: `func_00253488` (`0x00253488..0x0025376C`) computes the angle as `wrap(angle + [0x0036FE6C])` (`add.s` at `0x00253498`; the wrap `0x0024DFC8` as in `browser-icon-draw.md`, section 3) and stores it at `0x002534CC`. The only other store to the word is the zeroing at `0x0025A050` (`module_browser_259FB0`). The function is entered by a jump at `0x002539A0` from `align_054860` (`0x00253860..0x002539A4`), the frame's update.

*Measured* (`hddosd-110U-browser-flare-open`, the angle probed at each grid entry): 0 at the first tick, 0.029999999329447746 at the second and 2.7599973678588867 at the 93rd: a step of 0.03 in single precision per tick. `References/scripts/verify_browser_flare.mjs` reads the angle at every grid entry and compares the grid's EC with `cvt.w.s(sinf(angle) * 288) + 1088` (section 6): 651 grid comparisons equal, none differ. No script prints the probed sequence (section 11).

*Derived* from that step: the grid's EC oscillates with a period of 2π / 0.03 ≈ 209.4 ticks.

*Verified*: the eased E8 of that capture (the `ease` check, 279 comparisons equal, three per tick) rises from 24.727294921875 at the second tick to 1101.810546875 at the 93rd, and it is still rising there (section 11).

## 6. The grid (HDD OSD `0x002501B8`, ROM `0x002494D8`)

*Verified* (the `grid` count). The page record is `P = P0 + stride * page` (HDD `P0` `0x002BD420`, stride `0x1C0`; ROM `P0` `0x002ADA20`, stride `0x160`); the cursor item is `item = bases[page] + 0x6A0 * cursor` (bases `0x00370838 + 4 * page` [ROM `0x002C8DA8`]). The slide word is `0x00370858` [ROM `0x002C8DC0`], its float `0x00370854` [ROM `0x002C8DBC`] (the offsets of the verifier from the angle word `0x00370850` [ROM `0x002C8DB8`]).

- **Slide word 0** (the cursor's item vector): if the item flag `+0x90` has bit 4 and the index is below the page's count, the position is `item + 0x10`. The index is `((base - item) * 0x8C13521D) >> 5` (signed), which is `-cursor`. Otherwise the clear path: byte `0x003706D4` := 0, E8 and EC kept, the return is `cur`.
- **Slide word nonzero**: d = cursor - first; rem = d mod cols; quo = (d - rem) / cols; x = ((-P[+0xF0] + 3) + 12) + rem * 24; y = ((-P[+0xF4] + 2) + 12) + quo * 24, plus the slide float when d < (rows - 1) * cols and cursor + cols >= count.
- `cur` = ApplyMatrix(P + 0x30, position); EC = `cvt.w.s(sinf(angle) * 288) + 1088` (HDD `sinf`).
- E8 (by the item's appear counter a1 = record `+0xAC`): a1 below 16 (NTSC) or 14 (PAL): E8 := E8in * (a1 * 0.0625) NTSC, or E8in * (a1 / 14) PAL, 0 when negative. Otherwise the page-in ramp of section 5a (the page-in part). Otherwise, if m is 0: E8 kept; else q = (m - 1) / n with n = 30 NTSC or 25 PAL, E8 := E8in * q (0 when negative).

The ROM pointer path (`[0x002C8C28]` nonzero) returns before any of this; no capture has it nonzero (section 11).

### 6a. The grid items' appear counter (`+0xAC`)

*Read*: the item's appear counter a1 is the record word `+0xAC` (section 6). It is the counter of `browser-save-cursor.md`, section 6, which rises by 1 per ease frame up to 16 (NTSC) or 14 (PAL).

*Measured* (`hddosd-110U-browser-flare-open`): a1 is 0 at the first tick and the drawn E8 is 0. At the second tick the drawn E8 is 1.5454559326171875, the eased E8 24.727294921875 times a1 × 0.0625 with a1 = 1. At the third it is 3.302459716796875, the eased E8 26.419677734375 times a1 × 0.0625 with a1 = 2. So a1 increases by 1 after each tick.

*Verified*: `References/scripts/verify_browser_flare.mjs` checks the grid's E8 with this a1: on that capture its grid comparisons are 651 equal and none differ, and the branch of a1 below 16 is reached 16 times.

## 7. The draw (HDD OSD `0x00250B00`, ROM `0x00249F20`)

*Verified* (`draw`, `draw culled`, `draw off`, `chain`; every GS word). Called from the card row's item code `0x002599C8` (ROM `0x00252E48`) at four sites: `0x00259E74`, `0x00259E94`, `0x00259F08`, `0x00259F78` (*read*).

- Byte `0x003706D4` zero: no packets.
- Otherwise the state: TEST_1 `0x30000`; ALPHA_1 from the blend table row 0 (`0x002BCFC0`, ROM `0x002AD500`): A = 0, B = 2, C = 0, D = 1, FIX `0x80` (additive); CLAMP_1 5.
- `v` = ApplyMatrix(VP, `cur`) with VP `0x002BB360` [ROM `0x0029BD90`]; `s` = v.xyz / w. Culled (no packets after the state) unless 0 < z < `[0x0036FDBC]` [ROM `[0x002C83AC]`], 0 < x < 4096 and 0 < y < 4096.
- X = trunc(16 * x), Y = trunc(16 * y) (1/16 px).
- Sprite 1 if F0 > 0: TEX0 from the sheet TEXBNAV1 (tbp `0x2800`, the sheet table `0x002BD910` [ROM `0x002ADE80`]), CLAMP 5, TEX1 `0x61`; PRIM `0x156`; RGBAQ from the colour words R, G, B, A; UV 0 at (trunc(X - F0), trunc(Y - F0 * 0.5)); UV `0x3F0` at (trunc(X + F0), trunc(Y + F0 * 0.5)); z 7.
- Sprite 2 if E8 > 0: the same with TEXBNAV2 (tbp `0x2840`) and size E8.

## 8. The words

| Word | HDD OSD 1.10U | ROM 2.30 |
|---|---|---|
| block (mode, byte, D8, DC, E0, E4, E8, EC, F0, F4) | `0x003706D0` | `0x002C8C34` (the offsets are the same: byte +4, D8 +8, DC +0xC, E0 +0x10, E4 +0x14, E8 +0x18, EC +0x1C, F0 +0x20, F4 +0x24) |
| PAL flag | `0x003706B0` | `0x002C8C08` |
| page-in counter | `0x0037072C` | `0x002C8CCC` |
| page | `0x00370728` | `0x002C8CC8` |
| byte 0x370761 | `0x00370761` | `0x002C8CFD` |
| cursor | `0x003707C8` | `0x002C8D64` |
| bases | `0x00370838` | `0x002C8DA8` |
| angle | `0x00370850` | `0x002C8DB8` |
| angle step | `0x0036FE6C` | not read |
| aspect | `0x00370668` | none (no aspect term) |
| factor | `0x0036FDF0` | `0x002C83D8` |
| limit | `0x0036FDBC` | `0x002C83AC` |
| position | `0x002BD250` | `0x002AD7C0` |
| prev | `0x002BD280` | `0x002AD7F0` |
| cur | `0x002BD270` | `0x002AD7E0` |
| colour | `0x002BD2C0` (target `0x002BD2D0`) | `0x002AD820` (target `0x002AD830`) |
| view-projection | `0x002BB360` | `0x0029BD90` |
| blend table | `0x002BCFC0` | `0x002AD500` |
| sheets | `0x002BD910` | `0x002ADE80` |
| page records P0 | `0x002BD420` (stride `0x1C0`) | `0x002ADA20` (stride `0x160`) |
| drift target / velocity / step | none | `0x002AD800` / `0x002AD810` / `0x002C8C3C` |
| gate / random numbers | none | `0x00249014` / `0x00249024`, `0x00249058` |

The field offsets inside the block are the same on both builds. The two builds' blocks sit at different addresses; the rows of this table are the verifier's own probe ranges.

## 9. Coverage

The natural captures (no writes): `hddosd-110U-browser-flare-focus`, `-open`, `-pal-open`, `-root`, `-scroll`; `rom-0230A-browser-flare-open`, `-root`, `-scroll`; `rom-0230E-browser-flare-open`, `-root`.

What the natural captures reach: the device row on both builds (HDD OSD mode 2 in `-focus` and `-root`; ROM 2.30 mode 1 in `-root` and both 0230E captures, and mode 1 only in `rom-0230A-browser-flare-scroll`); the grid with its item vector, the m counter idle, the appear ramp, the page-in ramp, both sides of the page-in threshold; the HDD OSD slide in `-scroll` (slide row kept 16 frames, last row 16 frames, slide 32 frames); the ROM drift with the distance both above and below 64 and the same target.

Reached only by the stimulated captures:

- **m** (E0 nonzero): the m counts, the m wraps, the device row's m ramp, the grid's m ramp. HDD OSD: `-stim-mramp`, `-stim-mwrap`, `-pal-stim-focus`, `-pal-stim-focus2`, `-pal-stim-mwrap`. ROM 2.30: `-stim-m`, `-stim-mramp`, `-stim-mwrap`, `-pal-stim-m`, `-pal-stim-gate`.
- **F4 above 0** (the F0 ramp): HDD OSD `-stim-mramp` (27 frames) and `-pal-stim-focus2` (24 frames). No ROM 2.30 capture.
- **Item flags and count**: the grid's clear by flag (HDD OSD `-stim-clear` 7 frames; ROM 2.30 `-stim-clear` 7, `-stim-slide` 22, `-stim-m` 11, `-pal-stim-m` 16) and clear by index (HDD OSD `-stim-clear` 6).
- **Slide rows**: the slide row float (HDD OSD `-stim-float`, 12 frames), the slide on ROM 2.30 (`-stim-slide`, 12 frames; the natural captures of ROM 2.30 do not slide).
- **Aspect 1**: `hddosd-110U-browser-flare-stim-mramp` only.
- **Tint and sheet**: the colour targets and the sheet words written in `-stim-tint` and `-stim-sheet`.
- **Page-in values** of the `-stim-early` captures.
- **ROM 2.30 300-frame gate and random target**: `rom-0230A-browser-flare-stim-gate` and `-pal-stim-gate` (9 new targets each); the natural captures cross no multiple of 300.
- **Sprite size boundaries**: `hddosd-110U-browser-flare-stim-size` (sprite 2 only; the HDD OSD size writes do not hold), `rom-0230A-browser-flare-stim-size`, `rom-0230A-browser-flare-stim-aim`.

## 10. Mutation

`mutate.mjs verify_browser_flare.mjs --captures 42 --limit 143 --jobs 2`: killed 130 of 143 (23 by crash, 107 by wrong verdict). The 13 survivors:

- 11 at the page-in and m ramps (lines 113, 182, 186, 324 and 330 of the verifier): `<` against `<=` where the factor is exactly 0; the constant 0 replaced by 1 in the negative-factor branch, dead because m never exceeds its wrap.
- 2 at line 286: the index `((base - item) * 0x8C13521D) >> 5` is `-cursor`; the mutants change the shift from 5 to 6 and the constant's `0` to `1`; they differ only for negative counts, out of the domain.

## 11. Open

- **ROM 2.30 pointer path** (`[0x002C8C28]` nonzero): no capture has it nonzero; the path is not modelled.
- **ROM 2.30 300-frame gate in natural play**: no natural capture crosses a multiple of 300; the gate is verified only in the stimulated captures.
- **m starting in play**: no natural capture starts m on either build (section 3).
- **Drift toward (60, 0, 400, 1)**: HDD OSD mode 3 (`0x0024FDA0`) and ROM 2.30 mode 2 (`0x002493C8`) are counted, not modelled. On HDD OSD only `browser_transition_start_execute_app` (`0x0024EC50`, the hand-off to a program) sets mode 3 (*read*); no navigation of the Browser reaches it.
- **The page change detours**: `0x00250768` (HDD OSD) and `0x00249B58` (ROM 2.30) are counted, not compared. The HDD OSD page change applies `sceVu0ApplyMatrix` in place to the device position `0x002BD250` (read: the calls at `0x00250824`, `0x00250878` and `0x002508FC`, the mode 2 call's rule in `browser-save-cursor.md`, section 12); that transform is not compared here. The detour occurs once in each of `rom-0230A-browser-flare-stim-m` and `-pal-stim-m`, and in no HDD OSD capture.
- **Page-in reset**: no store of 0 to `0x0037072C` is read on entering a card page or returning to the root (`asm.mjs` writers of that word: section 5b). The counter reaches 0 only through the clamp when the step is negative. Whether an entry or the return to the root resets it is not established.
- **E8 steady state**: the open capture runs 93 ticks, less than one period of 209, and E8 is still rising at its last tick (section 5c). No captured range of E8 over a full period exists. Script that would settle it: `verify_browser_flare.mjs` on a grid capture of more than 209 ticks.
- **The angle's sequence**: the step of section 5c is read from the probe of the grid entry; no script prints it. Script that would settle it: `verify_browser_flare.mjs` with the probed angle printed per grid entry.
- **ROM 2.30 angle**: its writer is not read; section 5c is HDD OSD only.
- **ROM 2.30 F0 ramp**: no ROM 2.30 capture has F4 above 0; the F0 ramp is *read* for ROM 2.30 and not exercised.
