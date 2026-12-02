# Browser saves: opening a save's detail page

Build: **HDD OSD 1.10U** (canon; every address is its). ROM 2.30 is not mapped for this page.
*Verified* means a script recomputes the statement from probed words and compares it with what the console wrote (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

Sources: the verifier `References/scripts/verify_browser_detail.mjs` (its model, `openDetail`, is inside the script; the date arithmetic is `References/model/clock_date.mjs`). The records it opens are the save grid's, `facts/browser-saves.md`. The capture driver is `tools/mc/capture_saves.mjs --verifier verify_browser_detail.mjs`; the card images are `tools/mc/make_saves.mjs`'s. Reading of the page beyond its opening (Copy, Delete, the 3D icon, the draw): `References/readings/browser-detail-scout.md` (*read*).

## Verifier and captures

All three captures are verified by `verify_browser_detail.mjs` with `CLOCK_BUILD=hdd`; each ends `verdict: FOUND the save detail page opening`. Each presses Cross to enter the first card, then Triangle on a save, Circle, Right, Triangle, Circle, Right, Triangle: three openings per capture.

| Capture | Card image (`tools/mc/make_saves.mjs` key) | Settings at each opening | Records opened |
|---|---|---|---|
| `hddosd-110U-browser-detail-3` | `saves-3` | date format 0, 24-hour time, zone 0, no summer time (the instance's own) | three saves (kind 17) |
| `hddosd-110U-browser-detail-formats` | `saves-3` | written before each Triangle into `0x37181C` and `0x371818`: date format 1, 12-hour, zone -1020, summer time; date format 2, 24-hour, zone 330; date format 3, 12-hour, zone -120 | three saves (kind 17) |
| `hddosd-110U-browser-detail-bad` | `saves-bad` | the instance's own | one save (kind 17), two error records (kind 16) |

Mutation: `node References/scripts/mutate.mjs verify_browser_detail.mjs` (the three captures) kills 13 of 38 mutants. The 25 survivors sit in conditions a memory card page cannot change: the kind test of the date (kinds 14, 15 and 18 never occur on a card page), the size gate (`0x370740`, the page's device word, is 2 at every opening of the three captures, *measured*), and byte `0x2BA75F` (0 for kinds 16, 17 and 18 whatever the device; the device term only matters for other kinds). `mutate.mjs` mutates arithmetic, so the branch conditions of the model are no candidates; the branches no capture takes are marked *read* below.

## 1. The call

*Read* (`0x254778..0x2547B8`). Triangle on a save calls `0x254778(rec, 0)` from the grid input (`0x2550C4`). It calls the body `0x2425E8(device, rec, mode, 0)` with `device = *(*(rec+0x134) + 0x124)` and `mode` its second argument, then writes `0x3706F8 := 2`, calls `0x251CF8`, and writes `0x370738 := 1` and `0x370730 := 1`.

*Verified* (sections `open`, `open.reset`; every opening of the three captures): after the call `0x3706F8` is 2 and `0x370738` and `0x370730` are 1. `0x251CF8` writes -1 to the words `0x4DA350..0x4DA35C` and `0x4DA370..0x4DA37C`, 0 to the bytes `0x370BA8..0x370BAB` and 0 to the word `0x370770`. The device argument is 2 for the first card at every opening (*measured*).

## 2. The page words

*Verified* (section `words`), from the record `rec`:

| Word | Value |
|---|---|
| `0x370450` | `rec` |
| `0x370454` | kind (`rec+0xB0`) |
| `0x370458`, `0x37046C`, `0x370B30`, `0x370B2C` | `rec+0x680`, `+0x684`, `+0x688`, `+0x68C` |
| `0x370B34` | `rec+0x130` (the picture index) |
| `0x370478` | flags (`rec+0x90`) |
| `0x370484` | group (`rec+0xB4`) |
| `0x370460`, `0x37047C` | mode, device |
| `0x370480` | the device index: 264 for a device below 2, `device - 2` below 12, else `device - 4` (kinds 14 to 18 only) |
| `0x370B38` | the word at `0x37086C` |
| `0x370B48` | the title length (`rec+0x124`) |
| `0x370B4C` | the break (`rec+0x12C`), 48 when above 48 |
| `0x370440`, `0x370490` | -1 |
| `0x370B50`, `0x37045C`, `0x370474`, `0x370464` | 0 (`0x370464` when the fourth argument is 0) |
| `0x370468` | 5, the option count (section 7) |

## 3. The date

*Verified* (section `date`; the string at `0x471B30` byte for byte, on every opening). For kinds 14 to 18 the string is the date, the separator string at `0x370448` (a space), then the time; for any other kind it is empty.

- Source. The date comes from the record's entry (`rec+0x138`, an entry of the getdir list, `facts/browser-saves.md` section 1): the modify date, `+9` second, `+0xA` minute, `+0xB` hour, `+0xC` day, `+0xD` month, `+0xE` year (u16); kind 14 reads `+1..+6` instead. No entry, or a device index below 8 whose device type (`0x2BBD64 + 4*index`) is neither 2 nor 6, gives the "no date" strings.
- Zone (`0x2147E8`). The date is turned into seconds (`func_002149D8`), moved from the base zone 540 to the configured zone and by an hour of summer time (`func_00214728`), and turned back into a date (`some_sort_of_lut_calc`): the arithmetic of `facts/clock-frame.md`, from `var_mechacon_config_param_1` (`0x371818`: zone bits 9..19, summer time bit 29). The 12-hour formatting reads bit 30 of the same word; the date format is `0x37181C & 3`, 0 when that is 3.
- Formatting. `do_format_date` (`0x214550`): format 0 `%04d/%02d/%02d` from year, month, day; 1 `%02d/%02d/%04d` from month, day, year; 2 the same from day, month, year. `do_format_time` (`0x214640`): 24-hour `\ap@0%2d\ap00:%02d:%02d` (hour, minute, second); 12-hour the same followed by the morning or afternoon mark, with the hour `hour % 12`, 12 when that is 0. The strings are the program's, at `0x360D00..0x360E40`.

The captures cover a modify date carried across a day by the zone (2026-07-01 08:30:45 at the base zone shows 2026/06/30 23:30 at zone 0), all four date format values, 24-hour and 12-hour time, morning and afternoon, and the hour 12.

## 4. The size

*Verified* (sections `size.job`, `size.record`). When the record's size (`rec+0xB8`) is -1 and the size gate `0x370740` is 1, 2..9 or above 11, `0x2497B8(index, rec)` runs. For a device index below 8 it queues the size job: `0x370604 := 2`, `0x370628 := 9`, `0x370634 :=` the device type, `0x370644 := rec + 0x1C0`, `0x370650 := rec`, `0x37062C := index`, byte `0x370655 := 0`; `rec+0xB8` stays -1 until the job ends. A record whose size is already set is left alone (the third opening of a record opened before). Kind 13 takes the value of `0x25BB08`; kind 14 sets 0; index 264 sets the entry's size (`entry+0x14`), and kind 15 at an index of 8 or more sets `(entry+0x14 + 1023) >> 10` (*read*, `0x2497B8..0x249848`; not met on a card).

## 5. Title, colours and the icon block

*Verified* (sections `title`, `colours`, `colours.fixed`, `iconinfo`):

- Title. The record's text (`rec+0xBC`, `facts/browser-saves.md` section 10) is copied to `0x2BA5D0`.
- Colours. For kinds 15 and 17 with picture index -1, the four background colours (`rec+0x5C0..0x5FF`, `0x24E068` per colour) are copied to `0x471AF0` and `rec+0x158` to `0x370B44`. Otherwise `0x23FAB0` writes fixed colours, each four words with a fourth word 0: (20, 20, 60) in all four and 115 (verified, the kind 16 records); in mode 2 (20, 40, 50) in all four and 112, and for kinds 1 and 12 (44, 44, 44) twice, (128, 128, 128) twice and 128 (*read*, `0x23FAB0..0x23FBE4`).
- Lights. In that second case `0x23FBE8` rewrites the light words of the icon block, `rec+0x600..0x66C`, before the copy: halves, minus halves, -1 and 0, and the floats at `0x36FC9C..0x36FCC4`. The table for kinds other than 1 and 12 is verified (the kind 16 records); the table for kinds 1 and 12 is *read* (`0x23FBE8..0x23FD38`).
- Icon block. `rec+0x140..0x67F` (0x540 bytes) is copied to `0x2BAD50`.

The kind 16 records of `detail-bad` take the fixed colours (20, 20, 60), 115 and the light rewrite of the second table.

## 6. Options, timers and vectors

*Verified* (sections `options`, `timers`, `vectors`). For a save (any kind other than 0, 1, 12 and 14, without flag `0x10000`), `0x2423F0` fills the option table: words `0x2BA738..0x2BA748` = 0, 6, 7, 1, 2; bytes `0x2BA758` and `0x2BA75E` = 1, or 0 when flag `0x80` is set; `0x2BA759` = 1; `0x2BA75F` = 1 when the kind is not 16, 17 or 18 and the device is outside 2..9, else 0. Kind 16 has flag `0x80` (`facts/browser-saves.md` section 9) and gives 0 in both bytes.

Then the option count's timers, doublewords at `0x2BA768 + 8i`, are 30 (verified, `0x3706B0` is 0 in every capture; 25 when it is set, *read*). `0x2BA7E0..0x2BA7EF` = (0, 0, 0, 1.0). In modes 0 and 2, `0x242560` writes `0x2BA800` = (the float at `0x36FD28`, v, 112.0, 1.0), and `0x2BA800` is copied to `0x2BA7F0`. With `rec+0x680` 1 (every capture), v is 12 for picture index -1 (the saves) and 4 for index 11 (the kind 16 records) (verified); v = 1 when `rec+0x680` is 0 or the index is 1 or 12, 12 for kind 14, 8 for index 8 (*read*, `0x242560..0x2425E0`). In other modes the vector (x, y, 112.0, 1.0) is written to both, x = -12 and y = -10, or with `rec+0x680` set y = -7, (-16, 0) for kind 0, -8 for a picture index other than -1 and 8 (*read*, `0x2425E8..0x242C2C`; Triangle passes mode 0, so no capture reaches it).

## Open

- Kinds other than 16 and 17 (folders, applications, kinds 13 to 15 and 18) and the `0x10000` flag route (`0x2424B0`) are not opened by any capture; the model reports them as not covered.
- PAL (`0x3706B0` set): the timers' 25 is read, not captured.
- What the page draws: `facts/browser-detail-draw.md`. Copy, Delete, the 3D icon and the size job's own work: `References/readings/browser-detail-scout.md`.
