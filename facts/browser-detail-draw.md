# Browser saves: the detail page's draw

Build: **HDD OSD 1.10U** (canon; every address is its). ROM 2.30 is not mapped for this page.
*Verified* means a script recomputes the statement from probed words and compares it with what the console called (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

Sources: the verifier `References/scripts/verify_browser_detail_draw.mjs` (its model, `pageText`, `textAlpha`, `shadeAfter` and `sizeText`, is inside the script; the language table is `References/model/clock_text.mjs`'s). The page's words come from its opening, `facts/browser-detail.md`. The text primitives (Font_PutsPackets, the font state, measuring) are `facts/text.md`'s. The capture driver is `tools/mc/capture_saves.mjs --verifier verify_browser_detail_draw.mjs`; the card images are `tools/mc/make_saves.mjs`'s.

## Verifier and captures

Every capture is verified by `verify_browser_detail_draw.mjs` with `CLOCK_BUILD=hdd`; each ends `verdict: FOUND the save detail page draw`. Each presses Cross to enter the first card, then Triangle on a save. The verifier compares every draw of the page (sections `frames`, `counter`, `blend`, `gradient`, `shade`), and the text of every draw whose words the model covers (section `text`: each colour, size, measured string, placement and string with its pen, in the console's order).

| Capture | Card image | Driven | Covers |
|---|---|---|---|
| `hddosd-110U-browser-detail-draw` | `saves-3` | Triangle, Down, Down, Up, Circle, Right, Triangle, Circle | the opening and closing ramps, options 0 to 2 selected, the option flash |
| `hddosd-110U-browser-detail-draw-9` | `saves-9` | two openings, the second on a two-line title | a two-line title at size 1 |
| `hddosd-110U-browser-detail-draw-bad` | `saves-bad` | Triangle on an error record | kind 16 |
| `hddosd-110U-browser-detail-draw-wide` | `saves-3` | written into the page's words while it is open: the title (30 and 40 characters, break 0 and 20), the sizes -5, 999, 1000, 9999, 10000, 1234, 12345, 1022976, 1022977 and 2000000 KB, a 48-character date, a 47-character page name, `0x370B50` = 15, `0x4E7154` = 100 | the title at size 7, the right-aligned date, the name cut with an ellipsis, every size form, the shade box falling |
| `hddosd-110U-browser-detail-draw-pal` | `saves-3` | `0x3706B0` = 1 written before the card is entered | PAL: the 25-frame ramp, the timers of 25, the scaled rows |
| `hddosd-110U-browser-detail-draw-pal9` | `saves-9` | `0x3706B0` = 1, a 48-character date | PAL with a two-line title and the right-aligned date |
| `hddosd-110U-browser-detail-draw-menus` | `saves-3` | Cross on the first and third options | the option states 0 and 7 (text not compared, section 6) |
| `hddosd-110U-browser-detail-draw-shade` | `saves-3` | `0x370440` = 1 and `0x370470` = 4 written for 20 frames | the shade box rising to 15 and holding there |

The written words are inputs: the verifier reads every word at the draw's entry and recomputes from it.

Mutation: `node References/scripts/mutate.mjs verify_browser_detail_draw.mjs --captures 8` kills 56 of 60 mutants. The 4 survivors are in the brightness factor of section 4, which is 1.0 in every frame of every capture (`0x310CE8` is 5 whenever the Browser is idle, *measured*).

## 1. The call and the page counter

*Read* (`0x242F38..0x2432CC`). In view mode 2 the master draw calls `0x242F38`. It draws the icon block (`0x242C80`), sets the draw environment, then the background, the shade box, the tile layers of device 10 (when `0x370740` is 10), the 3D icon (`0x242D38`) and the text (`0x2414F8`, called at `0x2431E8`).

*Verified* (section `counter`). After each draw, `0x253488` writes the page counter `0x370730 := clamp(0x370730 + 0x370738, 0, 30)`, 25 when `0x3706B0` is set (`0x24DFA8`). The opening sets the step `0x370738` to 1 (`facts/browser-detail.md` section 1). After Circle the step is -1, and the last draw of a closing page has the counter at 1 (*measured*).

## 2. The background

*Verified* (sections `blend`, `gradient`):

- Blend. `0x24C2F0(3, 1, trunc(0x370730 * 0x370B44 / 30))`, with 25 in place of 30 on PAL, from the call that returns to `0x242FE4`.
- Gradient. `0x24F890(0, 0, w, h, 0x471AF0, 0x471B00, 0x471B10, 0x471B20)`, from the call that returns to `0x24302C`. `w` and `h` are the words `0x1F0CB4` and `0x1F0CB8`, and the four pointers are the page's four colours (`facts/browser-detail.md` section 5).

What the two calls put on the GS is *read* (`0x242F90..0x24302C`, `0x24F890..0x24FBAC`):

- Both follow a draw environment (`0x24C7D8` with the word at `0x1F0CA4`). For kind 0 (`0x370454`) the draw skips the environment, the blend and the gradient.
- The gradient is one Gouraud triangle strip with alpha blending, PRIM `0x10C | 1 << 6`. Its four vertices are, in order, (0, 0), (w, 0), (0, h) and (w, h), coloured with the page's colours 0 to 3 (each colour four words: red, green, blue, unused). All four have alpha `0x80` and z `0xFFFF6`. Screen positions are offset by `(4096 - w) / 2` and `(4096 - h) / 2`.

## 3. The shade box

*Verified* (section `shade`). In mode 0 each draw steps the counter `0x370B50`: +1 up to 15 while the option state `0x370440` is 1 and its sub-state `0x370470` is 4, else -1 down to 0. In other modes it is left as it is (*read*). While the stepped counter `s` is not 0, `0x24F6E8(0, 0, w, h, 4s, 4s, 4s, 0x80)` draws the box, from the call that returns to `0x2430E4`. Before the box the draw sets a draw environment (`0x24C7D8`) and the blend `0x24C200(2, 1)`. The box is one sprite, PRIM `0x106 | 1 << 6`, with z `0xFFFF7` (*read*, `0x243088..0x2430E0`, `0x24F6E8..0x24F890`). No pad input on a card page reaches state 1 with sub-state 4 (the third option is state 7, `detail-draw-menus`); `detail-draw-shade` writes them.

## 4. The text alpha

*Verified* (section `text`, the alpha of every colour call). `0x2414F8`, when byte `0x370444` is not 1, computes from the counter `c = 0x370730`:

- `v = 0` while `c < 16`, else `trunc(255 * (c - 15) / 30)`. On PAL: `c < 13`, `(c - 12)` and `/ 25`.
- `v = trunc(f(v) * k)`, then 128 when above 128. `k` is `0x2644E8`'s factor: `f(128 - 0x4E7154) * 2^-7` when `0x310CE8` is not 5 (`0x263A78`), else 1.0. Only the 1.0 case is reached (`detail-draw-wide` writes `0x4E7154` = 100 and the text is unchanged).
- In mode 0, `alpha = max(v - 6 * 0x370B50, 0)`.

Byte `0x370444` = 1 (the page leaving to a Copy or Delete) takes another branch (*read*, `0x2414F8..0x241614`; not compared).

## 5. The page's text

*Verified* (section `text`). `0x241310` calls `browser_get_device_info` (`0x240D50`) and, in states -1 and 2, `browser_item_entry_menu_handler` (`0x23FF10`). The text area is `x = 248`, `w = 368` throughout. A centred string's pen is `x + trunc(w/2) - trunc(width/2) + dx` (`0x214100`, `0x214180`); a right-aligned string's pen is `x + w - width` (`0x213FF8(y, str)`).

On PAL every placement passes through a wrapper that scales its row: `y' = cvt.w.s(f(y) * k)`, with `k` = 1.15 (`0x3F933333`) at `0x36FDAC` for `0x214100` (`0x24D900`), at `0x36FDA4` for `0x213FF8` (`0x24D8A0`) and at `0x36FDB8` for `0x214180` (`0x24D990`). The rows below are NTSC's.

In this order:

1. **Page name.** Colour 0 of the table at `0x348B20` (96, 96, 96) with the alpha; size 0.7777777 (`0x36FCD4`). The name of page `0x370728` (`0x2BD54C + 0x1C0 * page`) is shortened by `0x2433C8(out, name, 360, 33)` and centred at row 42. `0x2433C8` measures "…" and sets `room = 360 - width`. Then, character by character, it appends the character and:
   - when a skip count is pending, decrements it and keeps the position;
   - otherwise measures the prefix: within `room`, the skip count is `(room - width) >> 5` and the position is kept; wider than 360, the output goes back to the kept position and "…" ends it;
   - after 33 characters, the output goes back to the kept position and "…" ends it.
2. **Title.** Colour 1 (110, 110, 0). The record's text at `0x2BA5D0` (48 bytes), split at the break `0x370B4C` into two lines when the break is not 0 and below the length `0x370B48`. The size is the first of the table `0x2BD140` (1, 0.875, 0.8, 0.77, 0.73, 0.7, 0.67, 0.61) at which both lines measure below 368, from index 1 for two lines and 0 for one; the last when none fits. Lines are placed by `0x214180` for kinds 17 and 18 and by `0x214100` otherwise: one line at row 56, two at rows 55 and 71. The second line is placed even when empty.
3. **Date.** Colour 0, size 0.65 (`0x36FCD8`): the string at `0x471B30`, centred at row 87 for a two-line title and 78 otherwise, right-aligned at the same row when it measures 368 or more.
4. **Size.** Size 0.65 (`0x36FCDC`), centred ten rows below the date. `browser_human_readable_size_str` (`0x2403E8`) writes the record's size `n` (`rec+0xB8`, KB):

   | `n` | Text (language ids) |
   |---|---|
   | -1 | 60 ("Counting...") |
   | below -1 | 61 ("Size ? KB") |
   | 0 to 999 | 64 ("%d KB") |
   | 1000 to 9999 | 65 ("%d,%03d KB"), from `n / 1000` and `n % 1000` |
   | 10000 and above | with `m = (n + 1023) >> 10`: 453 ("%d MB") below 1000, else 454 ("%d,%03d MB") |

   Then the size goes back to 1.0.
5. **Options**, while the state is -1 or 2 and the alpha is not 0. With `n` options (`0x370468`, the table `0x2BA738`):
   - top row and step: for `n >= 4`, 106 for a one-line title (111 for two) with step 14; for `n = 3`, 111 with step 19; otherwise 121 with step 22. A save's table holds five options (0, 6, 7, 1, 2), so only `n >= 4` is verified; the other two are *read* (`0x23FF10..0x240084`).
   - Each row is lifted 3 when `0x370668` is 2.
   - Row `i` is centred with `dx = -4` at `top + step * i`, from the option's string: 23 Copy, 24 Delete, 411, 391, 419, 371 Move, 382 Rename, 356 (option ids 0, 1, 2, 3, 4, 6, 7, 8), id 1 otherwise.
   - Colour (`0x23FE28`): the selected row (`0x370464`) is `(d + 30, d + 110, d + 156)` with `d = (30 - t) * 2`, 25 on PAL, where `t` is the row's timer (`0x2BA768 + 8i`, raised by one per draw up to 30, 25 on PAL, *read* `0x23FEA0..0x23FEF8`); the others are (44, 44, 44).

The captures cover: names of 11 and 47 characters, one- and two-line titles at sizes 0, 1 and 7, kinds 16 and 17, the date centred and right-aligned, every size form at its edges (999, 1000, 9999, 10000, 1022976 and 1022977 KB), five options with the first three selected, and the timers rising from 0 (NTSC and PAL).

## 6. What the text check does not cover

The verifier compares the page draw of these frames but not their text, and counts them as `text not compared`:

- the option states other than -1 (0, 6 and 7 are met; `0x240F68`'s menus draw their own rows);
- a hint string (`0x370490` not -1; met after Cross on an option);
- byte `0x370444` = 1, the leaving text;
- byte `0x37048C` set (the size line is written from 0 instead of `rec+0xB8`, *read* `0x240E68..0x240E8C`);
- kinds other than 16 and 17.

Mode 2 (`0x370460`), a page other than 0 to 3 and the tile layers of device 10 are not met. The verifier fails on any of these.
