# The Browser's header card icon

Builds: **HDD OSD 1.10U** (canon) and **ROM 2.30**; NTSC and PAL. Every address names its build (the HDD OSD address, then the ROM 2.30 address in brackets where it differs).
*Verified* means `References/scripts/verify_browser_icon_header.mjs` recomputes the value from the EE memory the capture probed and it equals what the console wrote, bit for bit (floats) or word for word (integers). *Measured* means seen in a capture and not recomputed. *Read* means taken from the disassembly (`References/scripts/asm.mjs`, or `ida_osd.py` for ROM 2.30), address range given.

The icon sits at the top left of a memory card page. It is drawn by the same item draw as the card row's 3D icons (`0x002567D0`, `browser-icon-draw.md` section 6), with its own record, its own world matrix and its own view-projection. Its VU1 program is `browser-icon-vu1.md`.

The verifier's manifest entries are the 17 `verify_browser_icon_header.mjs` captures in `References/scripts/run_all.manifest.json`: `node References/scripts/run_all.mjs --filter icon_header --jobs 3` gives 17 of 17 pass. Its verdict is `FOUND` on all 17.

## 1. Captures

Columns: updates (per-frame update calls the verifier checked; in the `-stim` captures 67 of 78 have the record's bit 4 set, in the others all); gate skips (the world code and the draw skipped by the gate of section 5); world code (the world code ran); draws (calls to the item draw); draw suppressed (40.0 not below root.z, section 6); lights (calls to the item light of section 6); values equal (every compared value, all equal). Counts are the verifier's output for each capture, run with the entry's `CLOCK_BUILD` (and `CLOCK_VIDEO=pal`).

| Capture | Build | Video | Updates | Gate skips | World code | Draws | Draw suppressed | Lights | Values equal | Verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| `hddosd-110U-browser-icon-header-detail` | HDD OSD | NTSC | 100 | 1 | 99 | 99 | 0 | 0 | 95873 | FOUND |
| `hddosd-110U-browser-icon-header-detail-equal` | HDD OSD | NTSC | 90 | 0 | 90 | 90 | 0 | 0 | 86760 | FOUND |
| `hddosd-110U-browser-icon-header-detail-short` | HDD OSD | NTSC | 75 | 0 | 75 | 75 | 0 | 0 | 72300 | FOUND |
| `hddosd-110U-browser-icon-header-enter` | HDD OSD | NTSC | 66 | 0 | 66 | 66 | 0 | 0 | 63624 | FOUND |
| `hddosd-110U-browser-icon-header-page` | HDD OSD | NTSC | 85 | 0 | 85 | 85 | 0 | 0 | 81940 | FOUND |
| `hddosd-110U-browser-icon-header-stim` | HDD OSD | NTSC | 78 | 0 | 78 | 77 | 1 | 7 | 75092 | FOUND |
| `hddosd-110U-pal-browser-icon-header-detail` | HDD OSD | PAL | 105 | 1 | 104 | 104 | 0 | 0 | 100693 | FOUND |
| `hddosd-110U-pal-browser-icon-header-enter` | HDD OSD | PAL | 66 | 0 | 66 | 66 | 0 | 0 | 63624 | FOUND |
| `hddosd-110U-pal-browser-icon-header-stim` | HDD OSD | PAL | 78 | 0 | 78 | 77 | 1 | 7 | 75092 | FOUND |
| `rom-0230A-browser-icon-header-detail` | ROM 2.30 | NTSC | 100 | 0 | 100 | 100 | 0 | 0 | 96300 | FOUND |
| `rom-0230A-browser-icon-header-enter` | ROM 2.30 | NTSC | 85 | 0 | 85 | 85 | 0 | 0 | 81855 | FOUND |
| `rom-0230A-browser-icon-header-gate` | ROM 2.30 | NTSC | 100 | 1 | 99 | 99 | 0 | 0 | 95774 | FOUND |
| `rom-0230A-browser-icon-header-page` | ROM 2.30 | NTSC | 85 | 0 | 85 | 84 | 1 | 0 | 81818 | FOUND |
| `rom-0230A-browser-icon-header-stim` | ROM 2.30 | NTSC | 78 | 0 | 78 | 76 | 2 | 7 | 74977 | FOUND |
| `rom-0230E-pal-browser-icon-header-enter` | ROM 2.30 | PAL | 90 | 0 | 90 | 90 | 0 | 0 | 86670 | FOUND |
| `rom-0230E-pal-browser-icon-header-gate` | ROM 2.30 | PAL | 105 | 1 | 104 | 104 | 0 | 0 | 100589 | FOUND |
| `rom-0230E-pal-browser-icon-header-stim` | ROM 2.30 | PAL | 78 | 0 | 78 | 76 | 2 | 7 | 74977 | FOUND |

The controls (the verifier's `control` lines, one input moved by one step) differ from the console in every capture: the pose angle in every update, the view-projection and the Y in every view, and the angle in every world but one in each `-stim` capture (77 of 78).

Frames of the counter's appear ramp (the counter below its cap, 16 NTSC or 14 PAL, the verifier's "counter not yet full"): 15 in `hddosd-110U-browser-icon-header-detail`, `-detail-equal`, `-detail-short` and `-enter`, 16 in `-page`, 18 in `-stim`; 13 in `hddosd-110U-pal-browser-icon-header-detail` and `-enter`, 16 in `-stim`; 15 in `rom-0230A-browser-icon-header-detail`, `-enter` and `-gate`, 16 in `-page`, 18 in `-stim`; 13 in `rom-0230E-pal-browser-icon-header-enter` and `-gate`, 16 in `-stim`.

Frames of the leave ramp (the page-in counter below its limit with its step negative): 25 in `hddosd-110U-browser-icon-header-enter`, 20 in `hddosd-110U-pal-browser-icon-header-enter`, 17 in both `-stim` PAL captures, 22 in `hddosd-110U-browser-icon-header-stim` and `rom-0230A-browser-icon-header-stim`, 25 in `rom-0230A-browser-icon-header-detail`, 18 in `rom-0230A-browser-icon-header-gate` and `rom-0230E-pal-browser-icon-header-gate`. Zero in the other captures, including both ROM 2.30 `-enter` captures.

## 2. The caller and the record

*Read.* The card row's caller `0x002599C8` calls the header update at `0x00259DE0` (ROM `0x00252E48`), and only while the device word `[0x00370740]` is not 0 (ROM `[0x002C8CE4]`; *verified*, the caller check in every capture). It passes the record `[0x00370840 + 4 * page]` (ROM `[0x002C8DA0 + 4 * page]`) and the page record as root. The page word is `[0x00370728]` (ROM `[0x002C8CC8]`). The table is filled once by `0x00259FB0` at `0x00259FF4`: `0x004DA7B0` for page 0 and `0x004DAE50` for page 1 (ROM `0x00410000` and `0x004106A0`). The card page is page 1; page 0 is reached only by a capture that writes the page word (`hddosd-110U-browser-icon-header-page`, `rom-0230A-browser-icon-header-page`).

*Read.* The record is built by `0x00249AB8`, which calls `0x0025A120` and then `0x0025A1A8`, with kind `[page + 0x124]` and index `[page + 0x128]`:

- `0x0025A120` sets `+0x90 = 0`, `+0x690 = kind`, `+0x694 = index`, `+0xB0 = 0x0025A070(kind, index)`, which returns 0 to 7, 0xD or 0xE. It clamps the icon id with `0x00253F90` (`id < 0x10 ? id : 0xB`) and loads the OSDPIC icon (id at `+0x14C`, handle at `+0x150`).
- `0x0025A1A8` copies the slot `+0x684 = [record + 0x150]` (`0x0025A1FC`) and the mode `+0x130 = [record + 0x14C]` (`0x0025A208`). It ORs the flags `+0x90` with 0x4 (`0x0025A404`, `0x0025A408`), and with 0x2, 0x40, 0x80 and 0x800 under the conditions of the read code.

The record's words on the card page, *measured* in the `-enter` captures (the verifier takes them as its inputs from the `a0:0x6a0` probe; no script prints them):

| Word | HDD OSD 1.10U | ROM 2.30 |
|---|---|---|
| flags `+0x90` | 0x6 | 0x6 |
| mode `+0x130` (ROM `+0x110`) | 3 | 3 |
| index `+0x694` | 2 | 2 |
| slot `+0x684` | 3 | 1 |
| stamp `+0x94` | 0x01F64EF8 | 0 |
| root z (`root + 8`) | 240 | 160 |

The stamp's writer is not identified (section 9).

## 3. The mode

The record's mode word selects the jump table's entry (section 6). On the card page it is 3. The record builder cannot produce modes 15 and 16 (`0x0025A070` returns 0 to 7, 0xD or 0xE, and the clamp keeps ids below 0x10); the stimulated captures write every mode from 0 to 16 (section 7).

## 4. The per-frame update

*Verified* (`verify_browser_icon_header.mjs`, the `update:` checks: the whole record, the scale, the counter, the pose and P, in every capture).

`0x00259540` (ROM `0x00251ED0`, identical 116 instructions) acts only when `flags & 4`:

- The counter `+0xAC` becomes `min(c + 1, 16)` on NTSC and `min(c + 1, 14)` on PAL, unless `flags & 8`; with bit 8 set the counter is kept.
- The pose: `R = (pose, 0, 0)` with `pose = [0x0036FF10]` = pi/4 (float `0x3F490FDB`) on HDD OSD (ROM `[0x002C84F4]`); `P = (0, 0, 400, 1)`.
- The scale `+0x60`: let `s` be 1, or, while the page-in counter `[0x0037072C]` (ROM `[0x002C8CCC]`) is below 26 (PAL 21) and its step `[0x00370734]` (ROM `[0x002C8CD4]`) is below 0, `s = (pagein - 13) / 13` (PAL `(pagein - 10) / 10`), and `s = 0` when that quotient is negative. Then `+0x60 = s * (c * 0.0625)` on NTSC and `s * (c / 14)` on PAL (divide first). The multiply is skipped when the counter is at its cap (16 NTSC, 14 PAL); the skipped factor is exactly 1.0 there.

## 5. The gate

*Verified* (`verify_browser_icon_header.mjs`, the `gate:` check: the world code and the draw are skipped exactly when the gate holds). The gate skips one update in each of `hddosd-110U-browser-icon-header-detail`, `hddosd-110U-pal-browser-icon-header-detail`, `rom-0230A-browser-icon-header-gate` and `rom-0230E-pal-browser-icon-header-gate`, and no update in the other 13 captures.

`0x00259710` (ROM `0x002520A0`): the world code and the draw are skipped when:

- HDD OSD: device `[0x00370740]` = 10, the detail counter `[0x00370730]` = 30 (PAL 25), the view word `[0x003706F8]` = 2, and `[0x00370460]` is not equal to the view word. The branch to the return is `bne` at `0x00259754` (*read*).
- ROM 2.30: device `[0x002C8CE4]` = 1, the counter `[0x002C8CD0]` = 30 (PAL 25), the view word `[0x002C8CE0]` = 1, and the byte `[0x002C8A41]` = 0.

## 6. The world matrix, the light and the view

*Verified* in every capture (the `world:`, `light:`, `view:` and `draw:` checks).

`0x00258F38` (ROM `0x00251C10`):

1. `R` = the record's angles, each wrapped to [-pi, pi] by `0x0024DFC8` (ROM `0x00247AE8`) with the constants at `0x0036FDC0` (7 words; ROM `0x002C83B0`, 5 words).
2. In modes 1 and 12: `P.y -= 6.4` (`[0x0036FEE8]`; ROM `[0x002C84E4]`), and the scale is multiplied by 1.1 (`[0x0036FEEC]`; ROM `[0x002C84E8]`), the result stored back. The light `0x00256520` (ROM `0x0024FC60`) is called with `a0 = [record + 0x694] - 1` on the index path, else 23. The index path is taken when `flags & 0x4000`, or when `(stamp - [0x003709A0]) < [0x00370960]` (signed), or when the view word equals 3 (HDD) or 2 (ROM). ROM's words are `[0x002C8E44]`, `[0x002C8DF8]` and `[0x002C8CE0]`.
3. `L = TransMatrix(Scale(RotMatrix(TransMatrix(I, (0, 10, 0)), R), size * S), P)`. `S` is `0x00264498`'s return on HDD OSD: `(128 - [0x004E70FC]) * 2^-7` when `[0x00310CE8]` is not 5, else 1.0. ROM 2.30 has no `S`.
4. `W = MulMatrix(I, L)`, stored at `record + 0x20`. The page matrix is not used here.

The Y of the mode comes from the jump table at `0x00366570` (HDD OSD, 15 entries, modes 0 to 14) or `0x002C57E0` (ROM 2.30, 7 entries; modes 7 to 14 take the fallback):

| Mode | HDD OSD Y | ROM 2.30 Y |
|---|---|---|
| 0 | -84 | -84 |
| 1 | -70 | -70 |
| 2, 3 | -81 | -81 |
| 4 | -80 | -80 |
| 5, 6 | -84 | -83 |
| 7 to 12 | -70 (fallback) | -70 (fallback) |
| 13 | -77 | -70 (fallback) |
| 14 | -79 | -70 (fallback) |

`Y' = Y - 14` when the aspect word `[0x00370668]` is 1 (ROM `[0x002C8BB8]`), then `Y' *= 1.15` on PAL (`[0x0036FEF8]`; ROM `[0x002C84F0]`; PAL word `[0x003706B0]`, ROM `[0x002C8C08]`). The translation is `T = (-271, Y', 400, 1)` with `-271` at `[0x0036FEF4]` (ROM `[0x002C84EC]`), and `VPp = MulMatrix(TransMatrix(I, T), VP)` with `VP` at `0x002BB360` (ROM `0x0029BD90`).

The draw `0x002567D0` (ROM `0x0024FF30`) is called exactly when `40.0 < root.z` (the immediate of the `lui` before the compare). It receives slot `[+0x684]`, `W`, `VPp`, the frame counter `[0x00370698]` (ROM `[0x002C8BF0]`) and the stamp `[+0x94]`.

## 7. Coverage

- *Natural* (no capture writes a word): the four `-enter` captures and `rom-0230A-browser-icon-header-detail`. They show the appear ramp, the counter at its cap and the record values of section 2.
- *Stimulated* (the capture writes the word): the device and gate words of `hddosd-110U-browser-icon-header-detail`, `-detail-equal` and `-detail-short` and of the ROM 2.30 `-gate` captures; the page word (`-page`); the record's flags, mode, angles, stamp, aspect, view and S words (`-stim`); and the 40.0 immediate, patched in code to 239.0 and 240.0 (`-stim`).
- The PAL captures are real PAL boots: the PAL word is not written, and the verifier rejects a capture whose PAL word differs from its video mode (`video: the PAL word equals the capture's video mode`).
- Modes 1 and 12 (the light and the P.y and size steps) and flag bit 8 and the bit 4 clear are reached only by stimulus; their reachability in the game is not proven.
- The draw's 40.0 boundary is crossed naturally once: the ROM 2.30 page capture (`rom-0230A-browser-icon-header-page`), page-0 root z 36.1998, where the draw is suppressed (one draw suppressed, verified). On HDD OSD the boundary is crossed only through the patched immediate (the `-stim` captures: one draw suppressed).

## 8. Mutation

`node References/scripts/mutate.mjs verify_browser_icon_header.mjs --captures 17` kills 38 of 41 mutants. The 3 survivors are equivalent for every input (not only the captured ones):

- `q < 0` against `q <= 0` at `q = 0` (the scale's zero branch): both give `s * 0`.
- The cap guard 16 to 17 and 14 to 15 (the counter's multiply): the skipped factor is exactly 1.0.

## 9. Open

- The header stamp `+0x94` (HDD `0x01F64EF8` on the card page, ROM 0): its writer is not identified. Script that would settle it: `verify_browser_icon_header.mjs` with a write watch on the stamp's address, on `hddosd-110U-browser-icon-header-enter`.
- Flag bit 8 and the bit 4 clear on the header record: reached only by `-stim`; their natural reachability is not measured. Script that would settle it: `verify_browser_icon_header.mjs` on a capture of the header's natural flag writes.
- The 40.0 boundary on HDD OSD: no natural capture crosses it; only the patched immediate does. Script that would settle it: `verify_browser_icon_header.mjs` on a page whose root z is naturally near 40.0.
- Whether `hddosd-110U-pal-browser-icon-header-detail` reaches the gate naturally: its gate skips one update, and the capture is not listed among the stimulated captures of section 7. Script that would settle it: `verify_browser_icon_header.mjs` with a write watch on the device word `[0x00370740]` in that capture.
- The ROM 2.30 device word `[0x002C8CE4]` and view word `[0x002C8CE0]`, and the byte `[0x002C8A41]`: the gate's reads are verified, but the code that writes these words is not identified. Script that would settle it: `verify_browser_icon_header.mjs` with a write watch on each word, on `rom-0230A-browser-icon-header-gate`.
- The record's natural values of section 2 are measured, but no script prints them. Script that would settle it: `verify_browser_icon_header.mjs` with a counting line added to its record probe, on the four `-enter` captures.
