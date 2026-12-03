# The Browser's pad repeat

Builds: **HDD OSD 1.10U** (canon) and **ROM 2.30**; NTSC and PAL. Every address names its build.
*Verified* means a script recomputes the statement from probed words and compares it with what the console wrote or called (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

Sources: the verifier `References/scripts/verify_browser_pad_repeat.mjs` (its model is `repeat()` in the script). Its eight captures are the manifest entries that name it, filtered by `pad_repeat` in `References/scripts/run_all.manifest.json`. Context: `facts/browser-save-cursor.md` section 11 (the Left hold's repeat cadence, measured) and section 3 (what a held direction does on each frame).

Pad bits: Up `0x1000`, Right `0x2000`, Down `0x4000`, Left `0x8000`, Cross `0x20`, Circle `0x40`, Triangle `0x10`.

## Words

| Word | HDD OSD 1.10U | ROM 2.30 |
|---|---|---|
| held | `0x3707A0` | `0x2C8D30` |
| edge | `0x3707A4` | `0x2C8D34` |
| A8 (bits past T) | `0x3707A8` | `0x2C8D38` |
| repeat word AC | `0x3707AC` | `0x2C8D3C` |
| previous held | `0x370BB0` | `0x2C8FC4` |
| T (repeat start) | `0x370BB4` | `0x2C8FC8` |
| PAL flag | `0x3706B0` | `0x2C8C08` |
| counters i = 0..15 | `0x2BD370 + 4 i` | `0x2AD970 + 4 i` |
| gp | `0x377970` | `0x2CFEF0` |

## Verifier and captures

*Verified* for every entry: `verdict: FOUND the pad repeat`. The command for an entry is `CLOCK_BUILD=<hdd|rom> [CLOCK_VIDEO=pal] node References/scripts/verify_browser_pad_repeat.mjs <trace.jsonl>`, with the captures in the Watson captures directory (`hddosd-110U-…`, `rom-0230A-…`, `rom-0230E-pal-…`, each with `.trace.jsonl`, `.gs` and `.png`).

| Capture | Build | Video | Calls | Calls with a repeat | Calls past T | Counter wrapped to T | T values | Controls differing (T+1 / period / PAL flipped) |
|---|---|---|---|---|---|---|---|---|
| `hddosd-110U-browser-pad-repeat-hold` | HDD OSD 1.10U | NTSC | 68 | 4 | 30 | 3 | 24 | 8 / 14 / 6 |
| `hddosd-110U-browser-pad-repeat-overlap` | HDD OSD 1.10U | NTSC | 79 | 8 | 41 | 6 | 24 | 16 / 23 / 12 |
| `hddosd-110U-browser-pad-repeat-regap` | HDD OSD 1.10U | NTSC | 94 | 4 | 22 | 2 | 24 | 8 / 11 / 4 |
| `hddosd-110U-browser-pad-repeat-t38` | HDD OSD 1.10U | NTSC | 77 | 8 | 40 | 6 | 24, 38 | 16 / 22 / 12 |
| `hddosd-110U-pal-browser-pad-repeat-overlap` | HDD OSD 1.10U | PAL | 81 | 13 | 47 | 11 | 20 | 26 / 11 / 11 |
| `hddosd-110U-pal-browser-pad-repeat-regap` | HDD OSD 1.10U | PAL | 95 | 7 | 28 | 4 | 20 | 14 / 4 / 4 |
| `rom-0230A-browser-pad-repeat-overlap` | ROM 2.30 | NTSC | 115 | 13 | 57 | 10 | 24 | 22 / 33 / 18 |
| `rom-0230E-pal-browser-pad-repeat-overlap` | ROM 2.30 | PAL | 115 | 13 | 60 | 11 | 20 | 22 / 11 / 11 |

In each capture every call satisfies: the edge word equals `held & ~previous`; the return words and counters equal the model's output from the entry words; the same output follows from the held word alone, carried across frames (no resync was needed); the PAL flag, gp and return address are as stated. Each control (T + 1, the period changed to 4 NTSC or 8 PAL, the PAL flag inverted) differs from the console in every capture. The `t38` capture's T values include 38 (see T below).

`node References/scripts/mutate.mjs verify_browser_pad_repeat.mjs --captures 8`: killed 9 of 9, every mutant changed the verdict.

## 1. The repeat function (`0x253A18`, ROM `0x24D6A8`)

*Read* (HDD `0x253A18..0x253B50`; ROM `0x24D6A8..0x24D7E0`, the same instructions). The pad step calls it at HDD `0x253C14` (return `0x253C1C`) and ROM `0x24D890` (return `0x24D898`). It clears AC and A8, then for bit i = 0 to 15, in order, with c the counter of bit i:

1. Edge bit set: c = 0. (`0x253A50..0x253A5C`)
2. Held bit clear: c = 0, and the bit is cleared in AC and in A8. Next bit.
3. Held bit set: c = c + 1. If c < T, nothing more. Next bit.
4. Otherwise: the bit is set in A8, and d = c - T.
   - NTSC: the bit is set in AC when `d & 7 == 0`, else cleared.
   - PAL: the bit is set in AC when `d mod 7 == 0` (signed `div` and `mfhi`), else cleared.
   - If c >= T + 8 (NTSC) or c >= T + 7 (PAL), c = T.

At the end AC = AC | edge and A8 = A8 | edge. All 16 bits take part; there is no mask.

Consequence: the press frame leaves the counter at 1 (the edge reset, then the held increment). The first repeat falls when the counter reaches T: 23 frames after the press on NTSC (T = 24), 19 frames on PAL (T = 20). The counter returns to T at T + 8 (NTSC) or T + 7 (PAL), so the repeat recurs every 8 frames on NTSC and every 7 on PAL. The Left hold of `short9` in `browser-save-cursor.md` section 11 measured 23, 8, 8, 8 frames between its repeats.

## 2. The edge and the pad step (HDD `0x253B58..0x253D24`)

*Read*. The pad step stores the held word at `0x3707A0` and the edge word `held & ~previous` at `0x3707A4` before the call (the store is in the call's delay slot at `0x253C18`). After the call it stores the previous word (`0x253CFC` or `0x253D14`). The statement "edge = held & ~previous" is *verified* in every call of the eight captures (table above).

The gate `0x263A78` (HDD, *read*) returns 1 when the word `D_00310CE8` is not 5 (`0x263A78..0x263A88`). It decides whether the function is called (`0x253BE0`, `0x253BE8`), and a second test after the call at `0x253C20..0x253C24` decides what is kept. When the second gate returns 0, previous = held. Otherwise (`0x253CF8..0x253D0C`) the held, edge, A8 and AC words are zeroed after the return. The page states the function's output at its return address `0x253C1C` (what the verifier probes); the zeroing path is Open.

*Measured*: HDD calls the function only on frames while a pad word is present and on some frames after release; ROM 2.30 calls it on every frame of its captures. No script compares the call schedule.

## 3. T, the repeat start

*Read* (HDD init `0x2539A8..0x253A00`; the init also zeroes the 16 counters, held, previous, edge, AC and A8). T is 24 (`0x18`) and is replaced by 20 (`0x14`) when the PAL flag `0x3706B0` is nonzero (`movn` at `0x2539E4`). ROM 2.30's T init (`0x24D638`) is not read.

*Read* (HDD `pad_sound_handler_thread_proc`, `0x20D050..0x20D0D0`; the T setter `pad_handler_253A08` at `0x253A08` stores its argument and returns the old value). Let x = `rm2_related_201160(-1)`:
- x & `0xF000` == 0: T = 24 (NTSC) or 20 (PAL) (`0x20D0B4`, `0x20D07C` with the `movn` selecting 20 on PAL);
- otherwise, when `rm2_related_2014A8(1)` returns nonzero (`0x20D064`): T = 38 (NTSC, `0x26`) or 31 (PAL, `0x1F`);
- otherwise no write.

Exercised: T is 24 on NTSC and 20 on PAL in every capture except `hddosd-110U-browser-pad-repeat-t38`, whose trace writes 38 to `0x370BB4` at frames 119 and 140 (the trace header's `writes`); the arithmetic follows that value. The sound thread's 38/31 branch is read, not exercised; no capture has PAL 31.

## 4. Mutation and what it does not catch

Hand mutants of the rule (outside the repository, not a script cited here) were run on all eight captures: the wrap `>=` to `>`, `c < T` to `c <= T`, and dropping `| edge` from AC or from A8 are each killed.

*Not caught*: removing the edge-bit counter reset (`0x253A50..0x253A5C`) still gives FOUND on all eight captures, because a call with the bit held clear zeroes the counter on the frame before. It matters only after a frame with no call, which no capture has (Open).

## Open

- **The zeroing path after the second gate** (HDD `0x253CF8..0x253D0C`, read): the page states the function's output at its return, not what the pad step keeps afterwards.
- **HDD gate `0x263A78`**: read as `D_00310CE8 != 5`; no capture probes `D_00310CE8`, so the gate's two outcomes are not compared with the console.
- **ROM 2.30 pad step**: its gate is not read; ROM calls the function on every frame of its captures (measured, not compared).
- **Edge-bit counter reset** (HDD `0x253A50..0x253A5C`, read): not distinguished by any capture; removing it still gives FOUND on all eight.
- **Resync branch**: the verifier's resync after a frame without a call is never exercised (zero resyncs in the eight captures).
- **T = 38 and 31 from the sound thread**: only HDD NTSC 38 is exercised, and only by a memory write (`t38`). PAL 31 is read. ROM 2.30's T init and its sound-thread writer are not read.
- **Pad words of the sound senders**: `facts/sound-events.md` (line 47) gives the HDD words the senders test as edge `0x370334`, held `0x370330` and repeat `0x37033C` (`0x1000` and `0x4000` only). `References/scripts/verify_sound_menu_senders.mjs` reads those words (`PAD_WORDS` from `0x370330`, edge `0x370334`, repeat `0x37033C`). This page's words are held `0x3707A0`, edge `0x3707A4` and repeat `0x3707AC`. The two sets are not reconciled here: they differ in every word. Probing `0x370330` and `0x3707A0` in the same HDD trace, and comparing the pad state each holds, would settle whether they are the same input.
- **HDD call schedule** (measured, not compared): see section 2.
