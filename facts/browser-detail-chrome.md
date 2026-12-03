# Browser saves: the detail page's chrome

Build: **HDD OSD 1.10U** (canon; every address is its). ROM 2.30 is not mapped for this page.
*Verified* means a script recomputes the statement from probed words and compares it with what the console called (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

The page is what the master draw `0x253860` puts around the save detail page while the view mode word `0x3706F8` is 2: the guide ramp, the left title with its free-space line and memory card lines, the right title, the button guide and its labels, and the free-space text. The page's own draw (the counter, background, text alpha, name, date and options) is `facts/browser-detail-draw.md`; its input is `facts/browser-detail-input.md`. The titles and guide in view mode 1 are `facts/browser-chrome.md`'s; this page does not repeat them.

Sources: the verifier `References/scripts/verify_browser_detail_chrome.mjs` (its model is inside the script, with the language table of `References/model/clock_text.mjs`). Its eleven captures are the manifest entries of `References/scripts/run_all.manifest.json` for this verifier. The text primitives (`Font_SetColor` at `0x2128C8`, `Font_SetRatio` at `0x2127B8`, the measure at `0x213EE8`, `Font_PutsPackets` at `0x213BA8`) are `facts/text.md`'s.

## Verifier and captures

Every capture is verified by `verify_browser_detail_chrome.mjs` with `CLOCK_BUILD=hdd`; each ends `verdict: FOUND the save detail page title and guide draw`. Every frame of a capture is compared: the guide ramp and the guide in every view mode, the titles and the right title in view mode 2 (in view mode 1 the script records the titles as not modelled). A control that adds one to the page counters must report differences in every capture.

The title and right title compare, per frame, every colour, ratio, measure and placed string of the function, in the console's order, with the return address of each call. The count columns give the frames compared (*verified*).

| Capture | Covers | Titles / right titles / guide compared | Control differences |
|---|---|---|---|
| `hddosd-110U-browser-detail-chrome` | device 2; name drawn in 45 title frames, not in 180; guide slots 1, 2 and 3; vidmode non-zero (pictures 2 and 1 for slots 1 and 2) | 225 / 225 / 336 | 582 |
| `hddosd-110U-browser-detail-chrome-stim` | aspect words 0, 1 and 2; `0x370454` 17, 12 and 1; `0x3706D0` 0 and 2; device 10 card lines in 25 frames; the doubled step in 23 ramp frames; vidmode 0 in 12 guide frames (picture 1 for slot 1) | 140 / 132 / 340 | 460 |
| `hddosd-110U-browser-detail-chrome-dev0` | devices 0, 1, 2, 5 and 9 (the free-space line for each; device 0 has the name in 15 frames); slot 3 from the cached label `0x370B9C` in 15 frames | 59 / 59 / 292 | 264 |
| `hddosd-110U-browser-detail-chrome-pal` | PAL flag set: bases 12 and 13, the 25-frame ramp; device 10 card lines in 22 frames; the doubled step in 23 ramp frames; `0x370454` 12; vidmode 0 in 10 guide frames (picture 1 for slot 1) | 135 / 135 / 340 | 436 |
| `hddosd-110U-browser-detail-chrome-rec` | record index `0x3707C8` 1 and 2 (10 frames each in view mode 2); devices 1, 2, 3, 5 and 9; right title with two strings in 20 frames | 104 / 57 / 340 | 348 |
| `hddosd-110U-browser-detail-chrome-bad` | right title of kind 16 (one string); device 2 | 140 / 140 / 265 | 384 |
| `hddosd-110U-browser-detail-chrome-flag` | right title not drawn in 56 frames for flag 4 clear | 115 / 59 / 206 | 311 |
| `hddosd-110U-browser-detail-chrome-kind13` | right title not drawn in 55 frames for kind 0x13 | 114 / 59 / 205 | 309 |
| `hddosd-110U-browser-detail-chrome-long` | name cut by the count in 30 frames and by the width in 15; right title with two strings in 30 frames | 229 / 229 / 340 | 590 |
| `hddosd-110U-browser-detail-chrome-space` | free-space values of device 2 in the title frames: 500, 700000, 1500, 1023999, 2000000, 9999, 10000, 12000 and 7984 (KB) | 229 / 229 / 340 | 590 |
| `hddosd-110U-browser-detail-chrome-space2` | free-space values of device 2 in the title frames: 999, 1000, 1001, 10239, 10240 and 7984 (KB) | 229 / 229 / 340 | 590 |

Each capture's three counts are the script's `title.compared`, `right title.compared` and `guide.compared`; the control is the sum of its `.different` counts. All eleven give FOUND, with no difference listed.

## 1. The guide ramp (`0x251DA0`)

*Verified* (`verify_browser_detail_chrome.mjs`, `ramp` section, every frame of every capture). Called from `0x253488` after the page counter steps, with the four slot counters at `0x4DA340 + 4s` and the steps at `0x4DA350 + 4s` (*read*, `0x251DA0..0x252394`).

- Next counter, per slot: `clamp(counter + step * (doubled ? 2 : 1), 0, 24)`, with `clamp` at `0x24DFA8` (*read*).
- Doubled: `0x264538` answers, once per slot, whether the step is doubled. Its rule (*read*, `0x264538` calls `0x263A78` when `0x310CE8` is not 5): with the gate `0x310CE8` not 5 the answer is 1; with it 5, the answer is 1 while the count-down word `0x310CEC` is positive, which it decrements. The answers at `0x251DD0` equal this rule in every frame compared.
- Steps after the calls: `callEnable(s)` sets step `s` to 1, `callDisable(s)` sets it to -1, `callReset` sets all four to -1, and `callBoth` sets none (its inner `callEnable` from `0x251C5C` does).
- Calls in view mode 0 or 2 with `0x370460` not 1 (*verified*, `ramp.calls`): with hold word `0x370604` not 0, one `callDisable(2)` returning to `0x2536A0`. Else, with the counter at 30 (PAL 25) and the option state `0x370440` at -1: `callBoth(2)` returning to `0x25234C`, `callEnable(2)` returning to `0x251C5C`, `callEnable(1)` returning to `0x25234C` and `callDisable(3)` returning to `0x2536A0`. Otherwise no call. Mode 1 and 3 are not modelled by the calls, though the counters and steps are compared in every mode.

The probes are the entries of `0x251C10` (enable), `0x251CA8` (disable), `0x251C40` (both) and `0x251CF8` (reset), and the answer of `0x264538` at `0x251DD0`.

## 2. The left title (`0x250DA0`)

*Verified* (`title` section, view mode 2; the other modes are not modelled here).

**Alpha of the first colour call.** Base 15, or 12 on PAL. At or below the base the alpha is `trunc(127 * (base - c) / base)`. Above the base it is `trunc(127 * (c - base) / base)` (rising) unless `0x370460` is 1, or `0x370454` is 1 or 0xC, in which case it is 0 (falling). The read range is `0x250E88..0x250F64` (*read*). Verified: rising with `0x370454` = 17 in every capture that has counts above the base; falling by `0x370454` = 1 and 0xC in the stim and pal captures; falling by `0x370460` = 1 is not exercised (Open).

**The name.** The name is drawn only while the counter is below 16, or below 13 on PAL (*read*, `0x250FD4` and `0x250FC0`). The record's name is at `0x2BD420 + 0x1C0 * page + 0x12C` (the page is `0x370728`), read up to its NUL. It is cut by `0x2433C8` to 48 characters (`0x30`, the count) and to the width `half(0x1F0CB4) - (s1 + 0x1C)`, where `s1` is `0x38` when the device `0x370740` is not 0 and 0 otherwise. Its size is the first of the table `0x2BD140` from index 3 up to 7 at which the name measures below the area width `half(0x1F0CB4) - 4 - (s1 + 24)`. The pen is `x = s1 + 24`, `y = 31 + s2` scaled on PAL by `0x36FDA0`, where `s2` is -14 when the aspect word `0x370668` is 1 and 0 otherwise. Verified: the measures and placements of the name in 45 frames of the base capture, and the cut by the count (30 frames) and by the width (15 frames) in the long capture.

## 3. The free-space line and the memory card lines

*Verified* (`title` section, the device branch).

**Free-space line, devices 1 to 9.** The index is `0x108` for device 1, `device - 2` for devices 2 to 9. The line is shown when the word `0x2BC5AC + 4 * index` (`0x2BB938 + 0xC74 + 4 * index`) is not 0; then its text is the free-space text of kilobytes `0x2BC188 + 4 * index` (section 6); otherwise the text is the string 45. The alpha is `trunc(127 * (base - c) / base)` (base 15, or 12 on PAL), 0 when that is negative; the line has no rising branch (*read*, `0x25123C..0x2512C0`). The colour is style 1 when `0x3706D0` is 2 and style 0 otherwise. The ratio is the word `0x36FE14`. The pen is `x = s1 + 24` (80 for these devices), `y = s2 + 43` scaled on PAL by `0x36FD98`, in an area of `x = 24`, width `width - 48`. Verified in the devices 1, 2, 3, 5 and 9 frames of the captures.

**Memory card lines, device 10.** The word `0x370970` is the count of lines and `0x370974` must be 0 with the count not above 2; otherwise the script does not model the frame (Open). The alpha is the card alpha, the ratio the word `0x36FE18`. The first line's text is the empty text for 0, the string 0x82 for 1 and the string 0x83 for 2. The alpha is, on PAL, `trunc(127 * (8 - c) / 8)` for `c` from 0 to 8 and 0 for 9 to 12, then `trunc(127 * (c - 16) / 9)` from 13 on, 0 when negative; off PAL, `trunc(127 * (10 - c) / 10)` below 16 and `trunc(127 * (c - 20) / 10)` from 16 on, 0 when negative. The line's pen is `x = 24`, `y = 0xAD - s4` scaled on PAL by `0x36FDA0`, where `s4` is 0 when the aspect word is 2 and -13 otherwise. A second, empty line is placed at `x = 24 + half(width - 48) - half(place) + (half(gap) - 0x102)` with `y = 0xA3 - s4` scaled by `0x36FDAC`, where `gap` and `place` are the measures of the empty string at `0x25169C` and `0x214128` (*read* of the placement; the measures are compared). Verified: the card alpha over counts 0 to 22 on the pal capture and 0 to 25 on the stim capture, with 22 and 25 device 10 title frames respectively. The text of the first line is compared only with the empty text: no frame of the pal or stim capture has `0x370970` above 0 (Open).

## 4. The right title (`0x257370`)

*Verified* (`right` section, view mode 2).

- It draws nothing when the byte `0x370761` is not 0, and it makes no call then (*read*, `0x257370`). Every right-title frame of the eleven captures has that byte at 0, so this branch is not exercised (Open).
- The record is `[0x370838 + 4 * page] + 0x6A0 * [0x3707C8]`, the page being `0x370728`. The script compares it with the register `s2` of the record read at `0x2573B8` (verified in every capture). The word `0x3707C8` is 0 in the base capture, 1 and 2 in the rec capture.
- It draws nothing when the record's kind (`+0xB0`) is `0x13`, or when the flags (`+0x90`) have bit 4 clear (verified: 55 kind-13 frames and 56 flag-4 frames).
- The strings: the first is the record's text at `+0xBC`, up to 48 bytes and its NUL. When the word `+0x128` is 2, the text is cut at `+0x12C` bytes, and the second string is up to 48 bytes from `+0xBC + (+0x12C)`; otherwise the second is empty. Verified: one string in 199 frames of the long capture and 37 of the rec capture; two strings in 30 and 20.
- The colour is style 1, alpha `trunc(128 * (base - c) / base)`, 0 when that is negative (base 15, or 12 on PAL).
- The size is the first of the table `0x2BD140` from index 2 up to 7 at which both strings measure below the area width. The area is `x = half(width) + 8`, width `width - 24 - x`. Each string is right-aligned at `x + width - measure`, at `y = 31 + s3` and `45 + s3` (`s3` is -14 when the aspect word is 1), scaled on PAL by `0x36FDA4`. The second string is placed even when it is empty.
- The kinds `0x11` and `0x12` use the line path instead: the scale `0x36FDB4` and the measures at `0x2140C8`, `0x24D7A8`. A memory card save is kind `0x11` (17), so every capture that draws a save's title takes this path (*verified*).

Verified kinds: 17 in every capture except bad, which has 16 (one string).

## 5. The button guide (`0x2524D0`)

*Verified* (`guide` section, every frame, every view mode). Each slot `s4` from 0 to 3 whose counter `0x4DA340 + 4 * s4` is not 0 is drawn in order, with its label, then its picture (the picture is `0x252398`).

- Vertical position: the label pen y is `0xB7` when `0x370668` is 2 and `0xC9` otherwise, scaled on PAL by `0x36FD98`; the same value is stored in `0x370BA0` (*read*).
- Picture index: `s2 = s4`, except that with the vidmode non-zero, slot 1 takes picture 2 and slot 2 takes picture 1 (`s4 = 1 -> 2`, `s4 = 2 -> 1`). The vidmode is the result of `get_vidmode_with_fallback` at `0x208318` (*read*: the value of `handle_get_vidmode`, 0 when it is negative), probed at `0x252574`. Verified: the vidmode is non-zero in the base, dev0, flag, kind13, long, space and bad captures (slot 1 with picture 2 and slot 2 with picture 1); it is 0 in 12 stim and 10 pal guide frames (slot 1 with picture 1).
- Label id, by the answer of `0x264538` (probed at `0x252594`; it must equal the rule of section 1, verified in every frame):
  - non-zero answer: id `[0x20C, 0x55, 0x56, 0x20B][s2]`, so slot 0 is `0x20C` and slot 3 is `0x20B`, with the vidmode swap of `0x55` and `0x56` applied by `get_lang_string`'s model. Verified: `Convert` for slot 3 in 13 pal frames and 3 stim frames, `Back` with picture 2 in 14 and 4 frames, `Enter` with picture 1 in 1 frame each.
  - zero answer and `s4 < 3`: id `0x54 + s2` (`CD Playback`, `Back`, `Enter`).
  - zero answer and `s4 = 3`: id `0x1B5` when the device `0x370740` is not 0, or when the record's kind (from `0x252680`) is 0xD or 0; id `0x54` when the kind is 5 with the word `0x2BC9D0` = `0x6B` or the kind is 6 with it `0x6D`; otherwise the cached label pointer `0x370B9C` (verified: the pointer in 15 frames of the dev0 capture; its text is the one the console drew, not modelled). Verified: `Options` (`0x1B5`) for slot 3 in 58 to 95 frames of each capture with a device word or record kind matching.
  - The function `0x264580` returns 0 (*read*, `0x264580`), so no other label rule applies.
- Label pen x: the table `0x2BD2E0 + 16 * lang + 4 * s2`, where `lang` is `0x3706AC`, plus 0x1C. Slot 3's x is `width - measure(label) - 0x34`, the measure being compared with the console's measure call in every frame where slot 3 has a label. The pen is `(x + 0x1C, y)`.
- Alpha: `counter > 15 ? 0x80 : counter * 8`.
- Picture: slot probe at `0x252754` gives the slot, its picture, the alpha and the label pointer (verified).
- The guide ends with a ratio of 1.0 at `0x2527A0` (a tail call whose return is `0x25398C`; verified).

## 6. The free-space text (`0x253FA0`)

*Verified* (the free-space line text in section 3; the strings are compared as the console's puts text). `0x253FA0` (`browser_get_device_free_string`, *read*) takes the string table of the language `0x371818` and the kilobytes `kb`:

- `kb < 1000`: string 46 with `kb`.
- `1000 <= kb < 10000`: string 47 with `kb / 1000` and `kb % 1000`.
- `kb >= 10000`: `m = (kb + 1023) >> 10`; string 448 with `m` when `m < 1000`, else string 449 with `m / 1000` and `m % 1000`.

Kilobytes observed in the captures' title frames, with the text compared in the view mode 2 frames: 0 (string 46), 500, 999 (46), 1000, 1001, 1500, 7984, 9999 (47), 10000, 10239, 10240, 12000, 700000 (448, `m` of 10, 10, 10, 12 and 684), 1023999 (449, `m` of 1000) and 2000000 (449, `m` of 1954). A device whose word is 0 shows the string 45 instead.

## Mutation

`node References/scripts/mutate.mjs verify_browser_detail_chrome.mjs --limit 200 --captures 11` kills 104 of 109 mutants (2 by a crash, 102 by a wrong verdict) over the eleven captures of the manifest. The five survivors are equivalent or unreachable:

- line 66, `<=` to `<` in `titleAlpha`: at `count == base` both branches give 0.
- line 81, `13` to `14` and `<` to `<=` in `cardAlpha` (PAL): at count 13 both sides give 0, since `127 * (13 - 16) / 9` is negative and clamps to 0, and the mutant's branch also gives 0 because 13 is above 8.
- line 81, `<=` to `<` in `cardAlpha` (PAL): at count 8, `127 * (8 - 8) / 8` is 0 either way.
- line 231, the language word shift: `0x07000010` gives language 1 either way, and the language is cached at boot, so a written word does not change the strings; no memory write reaches it.

## Open

- **Card line text for `0x370970` = 1 or 2** (string 0x82 and 0x83): modelled, but no capture has the word above 0 in a device 10 title frame. Script that would settle it: `verify_browser_detail_chrome.mjs` on a capture that writes `0x370970` to 1 and to 2.
- **Card lines with a second line or a count above 2** (`0x370974` not 0, `0x370970` above 2): not modelled; the script stops on them.
- **Left title falling by `0x370460` = 1**: read, not exercised. Left title in view mode 1 and 3: `facts/browser-chrome.md` covers mode 1; mode 3 is not modelled.
- **Right title with the byte `0x370761` set** (nothing drawn, no call): read, not exercised by any capture.
- **Right title kind `0x12`** (the line path, scale `0x36FDB4`): read, not exercised; kind `0x11` is the save.
- **Right title in view modes other than 2**: not modelled.
- **Language**: the verifier reads the string table from `0x371818` through `languageOf`; no capture in this set varies that word, so only the table of the language the captures carry is checked. Non-English strings and their guide x table entries are not checked.
- **Label text of slot 3** from the cached label `0x370B9C`: the pointer is verified, the text is the console's draw, not recomputed.
- **Writers**: the writer of the vidmode (the source of `handle_get_vidmode`), of the gate `0x310CE8` and of the count-down `0x310CEC` that set the doubled step are not read here.
- **PAL aspect word**: the scaled rows on PAL use `0x36FDA0`, `0x36FDA4`, `0x36FDAC`, `0x36FD98` and `0x36FDB4`; the `0x36FDB4` row is the line path of section 4, which no capture exercises.
