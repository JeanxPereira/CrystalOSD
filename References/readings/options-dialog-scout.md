# System Configuration Options dialog (HDD OSD 1.10U, read)

Scratch: lab/scout/options_*.txt, config_io.txt, list_build.txt, asm_2316b8.txt, asm_22af60.txt, asm_b3a8.txt, asm_b5f8.txt, asm_b790.txt, options_rows.mjs, names.mjs.

## Entries that take Triangle (`0x2316B8`, item 0x13 = remote control gate)

| List | Clock Adjustment | Mouse | Keyboard |
|---|---|---|---|
| item 0x13 = 0 (7 entries) | sel 0 -> `0x2B3240` | sel 5 -> `0x2B4660` | sel 6 -> `0x2B44D0` |
| item 0x13 != 0 (8 entries) | sel 0 | sel 6 | sel 7 |

Other entries: no page. Triangle sound `(0x6300, 1, 4)`, then the list ramp falls (`0x234AE0(0x2B2E04)`). Japanese Input (`0x2B4348`) is unreachable.

## Rows (strings: `Text::languageString`)

| Page (title id) | Row id, item | Values (string id = item word) |
|---|---|---|
| Clock Adjustment (0x6A) | 0x8C Time Format, 13 | 0x8D 12 hour = 1, 0x8E 24 hour = 0 |
| | 0x8F Date Format, 14 | 0x90 MM/DD/YYYY = 1, 0x91 DD/MM/YYYY = 2, 0x92 YYYY/MM/DD = 0 |
| | 0x97 Time Zone, 15 | runtime city list `0x20C758` (count), `0x20C788(i)`; draws `0x22CE38`, `0x22CFA0`; input hook `0x22CDB0` (Left/Right repeat while held, Up/Down toggle `0x3701FC[1]`) |
| | 0x93 Daylight Savings Time, 16 | 0x95 Standard (Winter Time) = 0, 0x96 Daylight Savings (Summer Time) = 1; draw hooks `0x22D3E0`, `0x22D480` (0x94 "(Summer Time)") |
| Mouse (0x1F9) | 0x1FE Mouse Cursor Speed, 25; 0x1FF Double Click Speed, 26 | 0x1EC Slow = 2, 0x1ED Normal = 1, 0x1EE Fast = 0 |
| Keyboard (0x1D7) | 0x1E7 Delay Until Repeat, 23 | 0x1E8 Short = 0, 0x1E9 Normal = 1, 0x1EA Long = 2 |
| | 0x1EB Repeat Rate, 24 | 0x1EF Slow = 2, 0x1F0 Normal = 1, 0x1F1 Fast = 0 |

Rows 0, 1, 3 and Time Zone write the item on every change through `0x22CC58`. Config block item n at `0x409130 + 4n`.

## Input (edge word `0x370334`, held `0x370330`; only when the page alpha is 128)

- List mode (`0x22B5F8`): Up/Down move with wrap, sound 5 (when count >= 2); Cross enters the row (level 1), sound 4; Circle closes (`0x22AD58`); Left/Right, Square, Triangle nothing.
- Value mode (`0x22B790`): Left/Right index -1/+1 with wrap, sound 6; Cross confirms (item = value word, config dirty, level 2), sound 4; Circle cancels (reload the block, index from the item, level 3), sound 0xA. Levels 2 and 3 wait for the config save, then level 0.

## Open, tick, close

- Push `0x22D558`: dialog ramp `0x2B46B8` = 50 (41 PAL), rising; page ramp length 10 (8 PAL). At dialog counter 40 (33 PAL) `0x22ABC8` opens the page: page ramp rising, crossfade ramps `0x2B3010`/`0x2B3020` length 16 (13 PAL), glow 0, each row's index from its item.
- Tick `0x22B3A8`: crossfade ramps, page ramp, glow += 310 (wrap at P = fps * 0x7AA8 / 60: new >= P -> new - 2P), then by level.
- Close: Circle in list mode sets the page ramp falling; the same frame `0x22D5A0` drops the dialog ramp, restarts the list ramp (length 90, counter 39; PAL 74, 32) and sends `(0x6300, 1, 0xA)`. At page alpha 0 the focus clears; at dialog 0 the list is back.

## Draw (`0x22AF60`; NTSC, PAL in brackets)

- Title: `menuItem(430, 88 [101])`, colour `0x2B2570` (110,110,0), alpha = page ramp * 128 / length.
- Selected row name centred at x 430 (clamped 24..W-24), y 112 [128]. Colour `0x2B2540` (30,110,156) at level 0, else `0x2B2560` (96,96,96). The new row fades in on `0x2B3020`, the old one fades out on `0x2B3010`.
- Pulse glyph (aO018) at x = clamped 430 + widest/2 + 16, y 112 [128], colour `0x2B2560`, alpha `|trunc(128 * sinf(g / 10000))|`, g = trunc(glow * 31400 / P). Shown only when count >= 2, level != 1 and the page is held.
- Value line y 130 [149]. At level 1 (`0x22BED0`), all values when they fit in 24..W-24, starting at x = 430 - (sum of widths + 16(n-1) + 1)/2 with a step of 16 + width; the chosen value in `0x2B2540`, the others in `0x2B2550` (44,44,44). Otherwise only the chosen value between the arrows aO005/aO006 (`0x22C450`). At other levels only the chosen value, in `0x2B2560`.
- Guide (`0x2266E0`): Circle "Back" (0x55), Cross "Enter" (0x56).

## Reuse

`ConfigPage` and `ConfigEntry` in `Source/Scene/Menus/MenuTypes.hpp` have this layout. `Menus.cpp` has the dialog ramp (unmodelled, around line 319 and 562) and the Triangle hook ("not modelled", around line 283). `Text.cpp:828` (`0x2284F8`) is a value row of the same shape as `0x22BED0`.

## Open

Time Zone city list and its draws (`0x20C7xx`, `0x22CE38`, `0x22CFA0`); the city to offset rule (`SettingsStore.timeZone` keeps an offset); the DST draws; glyphs aO005, aO006, aO018; page+56; the order of config save and reload after a confirm; Mouse and Keyboard have no capture.
