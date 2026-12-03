# Browser saves: the save grid cursor

Build: **HDD OSD 1.10U** (canon; every address is its). ROM 2.30 is not mapped for this page. View mode `0x3706F8` = 1: the save grid of a memory card page.
*Verified* means a script recomputes the statement from probed words and compares it with what the console wrote or called (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

Sources: the verifier `References/scripts/verify_browser_save_cursor.mjs` (its model is inside the script; the right title's text model is the one of `facts/browser-detail-chrome.md`, section 4). Its 23 captures are the manifest entries of `References/scripts/run_all.manifest.json` that name this verifier. Context: `facts/browser-devices.md` section 7 (the root row's Left and Right), `facts/browser-saves.md` section 11 (the busy gate and the grid's step), `facts/browser-detail-input.md` (Triangle opens the detail page, Circle closes it), `facts/browser-detail-chrome.md` section 4 (the right title in view mode 2).

Pad words: the edge word `0x3707A4`, the held word `0x3707A0`, the repeat word `0x3707AC`. Bits: Up `0x1000`, Right `0x2000`, Down `0x4000`, Left `0x8000`, Cross `0x20`, Circle `0x40`, Triangle `0x10`.

Names used below: cursor `0x3707C8`; page `0x370728` (the page record is `0x2BD420 + 0x1C0 * page`, its fields at `+0x198` first, `+0x1A0` list count, `+0x1A4` columns, `+0x1AC` saved cursor, `+0x124` and `+0x128` the page's kind word and its companion, `+0x1B4`); record count `0x370600`; busy `0x370604`; floor `0x3709A0`; device `0x370740`; control word `0x3706D0`; PAL flag `0x3706B0`; dialog `0x370820`; page-in counter `0x37072C` (full 26, or 21 when the PAL flag is set); hold byte `0x370678`; slide `0x370858` (float `0x370854`) and `0x37085C`; window base `0x370884` (direction word `0x370888`, span word `0x370860`); record base table `0x370838 + 4 * page`; save record stride `0x6A0`.

## Verifier and captures

Every capture ends `verdict: FOUND the save grid cursor` with `CLOCK_BUILD=hdd`:

`CLOCK_BUILD=hdd node References/scripts/verify_browser_save_cursor.mjs <trace.jsonl>`

Each capture is `hddosd-110U-browser-save-cursor-<name>` in the Watson captures directory (`.trace.jsonl`, with `.ps2`, `.gs` and `.png` beside it). The header of each trace lists its memory writes (`frame:address=value`, little-endian values shown as numbers) and its presses (`frame:frames:button`, as the pad field). Counts are the verifier's: `input` frames by the held direction's availability, `ease`, `appear`, `right title`, `ramp` (the guide ramp's calls), `guide` (the gate bytes after each frame), `enter` and `leave`. The control is the perturbed-words run: it must give differences above 0, and it does in every capture.

| Capture | Video | Header writes | Presses | Compared | Control |
|---|---|---|---|---|---|
| `c3` | NTSC | 4: `0x370768` = 20 | none | input idle 45; ease 45; appear 1125; right title 45; ramp 45; guide 44 | 429 |
| `c3pal` | PAL | 1: `0x3706B0` = 1, `0x37072C` = 21; 5: `0x370768` = 16 | none | input idle 46; ease 46; appear 1150; right title 46; ramp 46; guide 45 | 443 |
| `circle` | NTSC | none | 2 right, 9 right, 16 circle, 70 cross | input idle 22, right 2, circle 1, closed 100, button 1; leave 1; enter 2; ease 126; appear 1962; right title 126; ramp 126; guide 124 | 1188 |
| `circle2` | NTSC | 8: `0x2BD5CC` = 20 | as `circle` | input idle 21, right 2, circle 1, closed 100, button 1; leave 1; enter 2; ease 125; appear 1937; right title 125; ramp 125; guide 123 | 1178 |
| `circle3` | NTSC | 8: `0x2BD5CC` = 19 | as `circle` | as `circle2` | 1178 |
| `circle4` | NTSC | 8: `0x2BD5B8` = 1, `0x2BD5CC` = 0 | as `circle` | input idle 22, right 2, circle 1, closed 100, button 1; leave 1; enter 2; ease 126; appear 1962; right title 126; ramp 126; guide 124 | 1188 |
| `detail` | NTSC | none | 2 right, 10 triangle, 80 circle | input idle 23, right 1, button 1; cursor kept over the detail page (101 frames); ease 125; appear 3125; right title 25 (100 in view mode 2, not modelled here); ramp 25 (100 not modelled); guide 23 | 849 |
| `floor` | NTSC | 1: `0x3709A0` = 2, `0x3707C8` = 2; 44: `0x3707C8` = 1; 70: `0x3709A0` = 0 | 3 left, 12 right, 20 up, 28 down, 36 left, 46 left, 54 up, 62 right, 72 left, 80 left, 88 left | input idle 114, left 6, right 2, up 2, down 1; ease 125; appear 3125; right title 46; ramp 46 (79 not modelled); guide 124 | 1091 |
| `gates` | NTSC | 20/30: `0x370820` = 1/0; 40/50: `0x370678` = 1/0; 60/70: `0x37085C` = 1/0; 90/95: `0x370778` = 1/0; 100/105: `0x370780` = 1/0; 110/115: `0x3708F0` = 1/0 | 22, 42, 62, 80 right | input idle 95, closed 21, right 2; cursor across a gap 3 (not in view mode 2); ease 125; appear 1125; right title 125; ramp 125; guide 117 | 595 |
| `kinds` | NTSC | 1: `0x828090` = 4; 2: `0x8280B0` = 13; 7: `0x3708E8` = 2; 12: `0x3708E8` = 0, `0x8280B0` = 14; 22: `0x8280B0` = 1; 32: `0x8280B0` = 5, `0x2BC9D0` = 0x6B; 42: `0x8280B0` = 6, `0x2BC9D0` = 0x6D; 52: `0x2BC9D0` = 0; 62: `0x8280B0` = 0; 72: `0x8280B0` = 2; 82: `0x828090` = 0x24; 92: `0x828090` = 0x44; 102: `0x8280B0` = 0x13; 110: `0x8280B0` = 0x11 | none | input idle 125; ease 125; appear 3125; right title 117 (kind 0x13 in 8 frames, nothing drawn); ramp 125; guide 124 | 1241 |
| `pal` | PAL | 1: `0x3706B0` = 1, `0x37072C` = 21 | 3, 10, 17, 24 down; 64, 72 right; 80, 87, 94, 101 up | input idle 73, down 4, closed 26, blocked 17, right 2, up 4; ease 126; appear 3150; right title 126 (119 compared, 7 with flag 4 clear); ramp 126; guide 125 | 1377 |
| `palleave` | PAL | 1: `0x3706B0` = 1, `0x37072C` = 21 | 8 circle | input idle 24, circle 1, closed 40; leave 1; enter 1; ease 65; appear 833; right title 65; ramp 65; guide 64 | 451 |
| `scroll` | NTSC | none | 2, 11, 20, 29, 50 down; 59, 68, 77, 86, 95 right; 104, 113 up | input idle 85, down 4, closed 15, blocked 15, right 4, up 2; ease 125; appear 3125; right title 125 (118 compared, 7 with flag 4 clear); ramp 125; guide 124 | 1373 |
| `scroll2` | NTSC | 1: `0x3707C8` = 19; 40: `0x3707C8` = 5; 86: `0x3707C8` = 1 | 3 right, 42 left, 80 up, 88 left, 96 left, 104 right, 112 down | input idle 73, right 2, closed 30, blocked 15, left 3, up 1, down 1; ease 125; appear 3125; right title 117 (110 compared); ramp 125 (117 compared, 8 not modelled); guide 124 | 1357 |
| `short3` | NTSC | 90: `0x2BD780` = 0; 100: `0x2BD780` = 3; 106: `0x370600` = 0; 112: `0x370600` = 3 | 2, 9, 16 right; 23 down; 30 up; 37, 44, 51 left; 92, 108 right | input idle 105, right 4, down 1, up 1, left 2, blocked 12 (list 10, record count 2); ease 125; appear 345; right title 54; ramp 125 (54 compared, 71 not modelled); guide 124 | 482 |
| `short9` | NTSC | none | 2, 9, 16, 23 right; 30, 37 down; 44 right; 51 up; 58 left for 50 frames; 112 right for 8 | input idle 111, right 6, down 2, left 5, up 1; ease 125; appear 1125; right title 118; ramp 125 (118 compared, 7 not modelled); guide 124; repeat cadence 23, 8, 8, 8 | 610 |
| `step0` | NTSC | 30: `0x370734` = 0 | 16 circle | input idle 17, circle 1, closed 48; leave 1; ease 66; appear 1650; right title 66; ramp 66; guide 65 | 598 |
| `step0pal` | PAL | 1: `0x3706B0` = 1, `0x37072C` = 21; 18: `0x370734` = 0 | 8 circle | input idle 9, circle 1, closed 55; leave 1; ease 65; appear 1625; right title 65; ramp 65; guide 64 | 585 |
| `tail18` | NTSC | 1: `0x2BD780` = 18, `0x3707C8` = 13 | 3 down | input idle 44, down 1; ease 45; appear 817; right title 45; ramp 45; guide 44 | 229 |
| `tail22` | NTSC | 1: `0x2BD780` = 22, `0x3707C8` = 19 | 3 right | input idle 49, right 1, closed 15; ease 65; appear 1433; right title 58 (7 with flag 4 clear); ramp 65; guide 64 | 644 |
| `tail22d` | NTSC | 1: `0x2BD780` = 22, `0x3707C8` = 19 | 3 down | input idle 29, down 1, closed 15; ease 45; appear 993; right title 32 (13 with flag 4 clear); ramp 45; guide 44 | 438 |
| `tail26` | NTSC | 1: `0x2BD780` = 26, `0x370600` = 26, `0x3707C8` = 15 | 3 down | input idle 34, down 1, closed 15, blocked 15; ease 65; appear 1689; right title 58 (7 with flag 4 clear); ramp 65; guide 64 | 837 |
| `up2` | NTSC | 1: `0x3707C8` = 19; 38: `0x3707C8` = 2; 48: `0x3707C8` = 7 | 3 right; 40, 92, 99, 106, 113 down; 50 up | input idle 63, right 1, closed 41, blocked 15, down 5, up 1; ease 126; appear 3150; right title 119 (7 with flag 4 clear); ramp 126; guide 125 | 1383 |

All 23 give `FOUND the save grid cursor`. The `repeat cadence` line is printed by `short9` only.

Mutation: `node References/scripts/mutate.mjs verify_browser_save_cursor.mjs --captures 23` leaves only equivalent survivors: line 151 (`21` to `22`, `26` to `27`, and the two `c >=` to `c >`, which matter only at `c` equal to full with a negative step, a state no capture reaches: the leave writes `0x37072C` = full - 1 and `0x370734` = -1 together, `leave.words`), and line 152 NTSC `128` to `129` (with `k = c - 10` at most 15, `trunc(129k/16)` = `trunc(128k/16)`).

## 1. The grid input and its gates (`0x254840` to `0x25511C`)

*Verified* (`input` section, every frame with a press or an idle grid in view mode 1). The grid input is the function `0x254840` (read: its entry, and `jr $ra` at `0x25511C`). Each frame it does one of the following:

- **Closed.** Nothing moves and the flags stay as they were when the dialog word `0x370820` is not 0, or the page-in counter `0x37072C` is not full, or the hold byte `0x370678` is 1, or `0x370858` or `0x37085C` is not 0 (`input.closed`).
- **Blocked.** When the list count (`+0x1A0`) is 0, or the record count `0x370600` is 0, or the busy word `0x370604` is not 0, the call `0x251D60` runs with return address `0x254A24` (read: `jal` at `0x254A1C`) and all four flags are 0. Counts (`input.blocked`): busy 17 frames in `pal`, 15 in `scroll`, `scroll2`, `tail26` and `up2`; list 10 and record count 2 in `short3`.
- **Circle** (byte `0x370771` not 0 and the edge word has `0x40`). The page's kind word `+0x124` decides: when its bit 4 is clear, the leave `0x252C48` runs with return `0x254934`, and the sound `(0x6300, 1, 10)` from `0x254950` runs unless the word is `0xA` (read: the test at `0x25493C`); the flags then are all 0. When bit 4 is set nothing else runs. The kind word 0 is not modelled by the script (no capture has it).
- **Triangle or Cross** (edge `0x30`) with no direction held. The cursor, first, slide and float are compared, and the availability calls of section 2 are compared as a prefix. The flag state is not compared for these frames. Triangle opens the detail page (`facts/browser-detail-input.md`, section 1).
- **A direction held** (`0x3707AC` with `0x8000`, `0x2000`, `0x1000` or `0x4000`; Left is tested first, then Right, Up, Down). The move of section 3 runs.
- **Idle.** No change; the flags are those of section 2 (`input.idle`).

## 2. The availability of each direction

*Verified* (`availability`, the input section). Let `n` be the list count clamped to the record count and `cols` the page's columns clamped to the record count. Each availability is 0 (none), 1 (move), 2 (move with a scroll) or 3 (leave the page). Each sets or clears its flag through a call to `0x251C78` (set) or `0x251CD0` (clear), with the flag index as the first argument (0 Up, 1 Down, 2 Left, 3 Right). In the list below, "from" gives the return address of that call.

- **Left** (flag 2):
  - cursor above floor `0x3709A0` (`floor < cursor`): 2 when the cursor equals `first`, else 1 (`set` from `0x254A54`);
  - cursor equal to floor, device `0x370740` not 0, control word `0x3706D0` not 2: 3 (`set` from `0x254AA4`);
  - else 0 (`clr` from `0x254AB8`).
- **Right** (flag 3), while the cursor is below `n - 1`: with the control word not 2, 2 when the cursor is `first + 19` and 1 otherwise (`set` from `0x254AE0`); with it 2, 1 (`set` from `0x254B1C`). At or past `n - 1` the answer is 1 when the control word is 2, else 0 (`clr` from `0x254B34`).
- **Up** (flag 0): when `cursor - (first % cols) >= cols`, 2 when `cursor - cols < first` and 1 otherwise (`set` from `0x254B64`); else 3 when the cursor is floor, the device is not 0 and the control word is not 2 (`set` from `0x254BB8`); else 0 (`clr` from `0x254BD0`).
- **Down** (flag 1): the flag is always cleared first (`clr` from `0x254BDC`), then:
  - below `first`: 1 only when the control word is 2 (`set` from `0x254C84`), else nothing;
  - the control word is 2: 1 (`set` from `0x254C84`);
  - `first + 20 < n` and the cursor is at least `first + 15`: 2 (`set` from `0x254C24`);
  - the cursor is below `n - ((n - first - 1) % cols + 1)`: 1 (`set` from `0x254C64`);
  - else 0.

Every availability value occurs in the captures: Left 0, 1, 2 and 3 (0 with the control word 2 in `floor` and `short3`; 3 in `floor` 3 frames, `scroll2`, `short3` and `short9`); Right 0, 1 and 2 (0 in `short3` and `short9`; 2 in `tail22` and `up2`); Up 0, 1, 2 and 3 (3 in `floor`; 2 in `pal` and `up2`); Down 0, 1 and 2 (2 in `pal`, `scroll`, `tail22d`, `tail26` and `up2`). The sound of a Down move without a scroll and without the control word 2, availability 1 (`0x254F7C`), is in `pal`, `scroll`, `scroll2`, `short9`, `tail18` and `up2`.

The flag state after a frame is the byte `0x370BA8 + flag` times 10 plus 1 when the word `0x4DA370 + 4 * flag` is 1; an active direction reads 11.

## 3. Moves, scroll and the sound

*Verified* (`move`, the input section). The held direction moves the cursor by its availability:

- **Left.** Availability 3 leaves the page: `0x250768` with mode 2, return `0x254F44`, the cursor unchanged. Availability 2 scrolls by -1 (the record window moves back by `cols`), refills backward (section 4, return `0x254D08`), then the cursor moves by -1. Availability 1 moves the cursor by -1.
- **Right.** Availability 2 scrolls by +1 and refills forward (return `0x254DB0`). With the control word 2 the cursor goes to floor and the page change `0x250768` with mode 0 runs (return `0x254DD4`); otherwise the cursor moves by +1.
- **Up.** Availability 3 leaves the page (mode 2, return `0x254F44`). Availability 2 scrolls by -1 and refills backward (return `0x254E60`); then the cursor moves by `-cols`.
- **Down.** Availability 2 scrolls by +1, refills forward (return `0x254F20`) and moves the cursor by `+cols`, clamped to `n - 1`. With the control word 2 the cursor goes to floor and the page change `0x250768` with mode 0 runs (return `0x254F44`). Otherwise the cursor moves by `+cols`, clamped to `n - 1`, and the sound return is `0x254F7C`.

A scroll sets the slide to `-16` or `+16` on NTSC (`-14` or `+14` on PAL) and the float to `-24` or `+24`. A move with availability 1 to 3 sends the sound `(0x6300, 1, 6)` with return address `0x254F54`, except the Down move without a scroll and without the control word 2, which returns `0x254F7C`; availability 0 sends nothing. The sound gate `0x24E090` jumps to the enqueue `0x200C00` (read: `j sound_handler_queue_cmd` at `0x24E0BC`), so the enqueue sees return `0x254F54`.

## 4. The refill call (`0x249D70`)

*Verified* (`refill`, `callDisable`, `blocked` in the input and refill ranges). A scroll calls `0x249D70` with the page record, the source record, the first record and the count, and the return address:

- backward (Left and Up at availability 2): source `base + 0x6A0 * first`, first record `first`, count 5, return `0x254D08` or `0x254E60`, where `base` is the record base table entry of the page and `first` is the scrolled value;
- forward (Right and Down at availability 2): source `base + 0x6A0 * first + 0x6360`, first record `first + 15`, count `n - 15 - first` when that is below 6, else 5, return `0x254DB0` or `0x254F20`.

The call sets the busy word to 2 (read: the store at `0x249E40`). Unless the page's kind word `+0x124` is `0xA` (read: loaded at `0x249D98`, compared with `0xA` at `0x249E3C`), it then calls `0x251CA8` with flag 2 (return `0x249E4C`) and `0x251D60` (return `0x249E54`), so every flag is 0 after a queued refill. The captures compare every refill; none of them has the kind word `0xA`, and the script does not count that case separately.

## 5. The slide ease (`0x2599C8`)

*Verified* (`ease`, every call in the captures, `ease.called from 0x254690`). Every ease call comes from `0x254690` (`ease.called from 0x254690`). One step, from the slide `s` and the PAL flag:

- `s` is 0: nothing changes; the direction word is 0 and the window base is `first`.
- Otherwise the direction word is -5 when `s >= 9` (NTSC) or `s >= 8` (PAL); it is +5 when `s < -8` (NTSC) or `s < -7` (PAL); else 0.
- The new slide moves one toward 0: `s + 1` when `s <= 0`, else `s - 1`.
- The float is `slide * 24 / 16` on NTSC and `slide * 24 / 14` on PAL, each operation in single precision with the truncating rounding of the EE.
- The window base `0x370884` is `first` plus the direction word, and the direction word is stored at `0x370888`.

Verified steps: NTSC from 16 down to 0 (`scroll`, `tail22`), from -16 up to 0 (`scroll2`, `up2`); PAL from 14 down to 0 (`pal`) and from -14 up to 0 (`pal`). Each direction word and base follows the rule above in every step.

## 6. The appear counter (`0x259BE0` to `0x259D48`)

*Verified* (`appear`, every record of every ease frame). For each record whose flags `+0x90` have bit 4 and whose index lies in `[base, base + span)` (`span` is 21 when `0x370860` is 2, else 20), the counter `+0xAC` rises by 1 up to a cap of 16 (NTSC) or 14 (PAL). Otherwise the counter is kept. Captured: `c3` 1125 record checks, all kept (225 of them without flag 4); `pal` 3150 checks, 90 counted; `circle` 1962 checks, 368 counted; `scroll2` 3125 checks, 80 counted. A record with flag 8 is not modelled (Open); no capture has one.

## 7. Entering and leaving the page

**Enter** (`0x2546D8`, *verified* by `enter` in `circle`, `circle2`, `circle3`, `circle4` and `palleave`; 9 enters). The cursor is the saved `+0x1AC` when it lies in `[first, first + 19]`, else `first`. After the entry the words `0x3707DC` and `0x3707E0` are 0 (read: the stores at `0x254718` and `0x25471C`). All 9 enters restore the saved cursor.

**Leave** (`0x252C48`, *verified* by `leave` and `leave.words` in `circle`, `circle2`, `circle3`, `circle4`, `palleave`, `step0` and `step0pal`). The leave stores the cursor in the page record at `+0x1AC` (read: `sw` in the delay slot of the call at `0x252D24`, store at `0x252D28`). When the page-in counter is full it also sets `0x37072C` to full - 1, `0x370734` to -1, `0x370750` to `+0x124`, `0x370754` to `+0x128` and `0x37074C` to `+0x1B4` of the page.

## 8. The cursor across the detail page

*Verified* (`cursor across a gap`, `detail`). In view mode 2 the grid input does not run. Across the 101 frames of `detail` between the last grid input before the Triangle opening and the next grid input, the cursor and `first` are the same on both sides, with no enter or leave call between. The gap in `gates` (3 frames) is not in view mode 2 and is not counted. The detail page's own input is `facts/browser-detail-input.md`.

## 9. The right title in view mode 1 (`0x257370`)

*Verified* (`right`, every frame of `c3`, `c3pal`, `circle` and the other captures, view mode 1). The right title is the record of the cursor, `[0x370838 + 4 * page] + 0x6A0 * [0x3707C8]`. It draws nothing when the record's kind `+0xB0` is `0x13` or its flags `+0x90` lack bit 4 (`kinds`: 8 frames of kind 0x13; flag 4 clear in 7 frames of `tail22`, `tail26`, `scroll`, `scroll2`, `pal` and `up2`, and in 13 frames of `tail22d`). The text, size, pen and line placement follow `facts/browser-detail-chrome.md`, section 4, with the kinds `0x11` and `0x12` on the line path (scale `0x36FDB4`, measures `0x2140C8`) and the other kinds on the non-line path (scale `0x36FDA4`, measures `0x214018`). Verified: kind 0x11 on the line path in every capture; the non-line path for the other kinds in `kinds` (100 frames), `circle`, `circle2`, `circle3` and `circle4` (54 frames each) and `palleave` (36 PAL frames).

The alpha of the colour call in view mode 1 is:

- while the counter `0x370768` is not 0: `trunc(128 * (20 - c3) / 20)` on NTSC, `(16 - c3) * 8` on PAL;
- else, when the page-in counter `c` (`0x37072C`) is at or above 26 (21 on PAL), or the step `0x370734` is at or above 0: `8 * appear` on NTSC (the appear counter), `trunc(128 * appear / 14)` on PAL;
- else `trunc(128 * (c - 10) / 16)` on NTSC and `trunc(128 * (c - 8) / 13)` on PAL;
- the result is 0 when negative.

Captured: while the counter `0x370768` counts, alpha 0 in one frame and between in 19 (`c3`) or 15 (`c3pal`); with the counter at zero, alpha full, between and 0 (`circle`: full 46, between 60, zero 20, line and non-line records together).

## 10. The guide slots 2 and 3 in view mode 1 (`0x251DA0`)

*Verified* (`ramp`, every frame of every capture in view mode 1; `guide gate bytes`). The ramp makes no slot call while the dialog word `0x370820`, the words `0x370778`, `0x370780` or `0x3708F0` is not 0 (`gates`: 125 frames compared). Otherwise, with the page-in counter full (26, or 21 on PAL):

- **Slot 2.** `callEnable(2)` (return `0x251F38`) when the busy word `0x370604` is 0, the byte `0x370624` is 0 and the flags have `0x42`; else `callDisable(2)` (return `0x251F48`). For kind 13 with `0x3708E8` not 2, `callDisable(2)` also runs (return `0x251F70`).
- **Slot 3.** `callEnable(3)` (return `0x25217C`) when the busy word is 0, the byte `0x370761` is 0, the kind is not 1, and the record is open: its flags have `0x10020`, or the kind is 13 or 14, or the kind is 5 or 6 with the word `0x2BC9D0` = `0x6B` or `0x6D`, or the kind is 0 with the byte `0x370760` 0. Else `callDisable(3)` (return `0x25218C`).
- **Slot 1** is enabled (`callEnable(1)`) in the same full state, with the return address of the call into the ramp.

The gate bytes `0x370770 + slot` are then 1 for enable and 0 for disable, and the leave clears all four. Verified: slot 3 enabled and disabled in the captures with ramp frames in that state (`gates`: enabled 110 frames, disabled 15; `kinds`: enabled for kinds 0, 2, 13 and 14, disabled for kinds 1, 2, 5, 6 and 19, 8 to 20 frames each). Slot 2 enabled in `circle`, `circle2`, `circle3` and `circle4` (4 frames each), `palleave` (16) and `kinds` (33).

The guide ramp is not modelled when the control word `0x3706D0` is 2 or the device is 10: 79 frames of `floor`, 8 of `scroll2`, 71 of `short3` and 7 of `short9`; the other captures have none in view mode 1 (Open).

## 11. The repeat cadence (measured)

*Measured* (`short9`, the `repeat cadence` line of `verify_browser_save_cursor.mjs`). `short9` holds Left from frame 58 for 50 frames (`58:50:left`). The frames between the repeats of the held direction are `23, 8, 8, 8`: the first repeat 23 frames after the press, then every 8 frames. This is a measurement; the verifier prints it and does not compare it.

## Mutation

`mutate.mjs verify_browser_save_cursor.mjs --captures 23 --limit 100` kills 57 of 62; the five survivors are the equivalent ones of the Verifier section. The tool does not mutate the enter window (`first`, `first + 19`): a hand mutant of either still gives FOUND, since no capture takes the `first` branch (Open).

## Open

- **ROM 2.30** is not covered by this page or its verifier.
- **`c == full` with a negative step** is not reached by any capture. The leave writes the counter and the step together (section 7), so the state does not arise from it.
- **Control word `0x3706D0` = 2 and device 10 in the guide.** The guide ramp's calls are not modelled for either (section 10). The cursor with `0x3706D0` = 2 is modelled and compared (`floor`, `scroll2`, `short3`, `short9`). The cursor's device branches test device `0x370740` against 0 only; the verifier does not count device 10 frames separately, and no capture's count of them is recorded here.
- **Triangle and Cross** are compared for the cursor, first, slide, float and the availability calls only; the flag state of those frames is not compared.
- **Enter with the saved cursor outside the window** (`first` taken): the branch is read (section 7), and none of the 9 enters takes it.
- **Record flag 8** in the appear counter is not modelled; no capture has one.
- **Right title with the byte `0x370761` set** (nothing drawn, no call): read, not exercised.
- **The floor `0x3709A0`**: every writer stores 0 (`0x249BE0`, `0x249C08`, `0x249C28`, `0x249D48`), so a floor above 0 exists only through the `floor` capture's write; Up availability 3 is seen only there. Left availability 3 at floor 0 is seen without writes (`short9`, `scroll2`).
- **The leave's other paths** (*read*): `0x252C48` returns at `0x252CC0` without the store when the counter is not full, the step is -1 and the byte `0x37073C` is 1; `0x252B68` stores the cursor at `0x252BF0` on the Triangle and Cross path (called at `0x254FCC`), which the verifier does not probe.
- **PAL** is the flag `0x3706B0` written on an NTSC run (`pal`, `palleave`, `c3pal`, `step0pal`); no PAL boot is captured.
- **Repeat cadence** is measured on one capture (`short9`) and not compared.
