# Browser saves: the detail page's input

Build: **HDD OSD 1.10U** (canon; every address is its). ROM 2.30 is not mapped for this page.
*Verified* means a script recomputes the statement from probed words and compares it with what the console wrote or called (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

Sources: the verifier `References/scripts/verify_browser_detail_input.mjs` (its model is inside the script). The page's opening is `facts/browser-detail.md`, its draw `facts/browser-detail-draw.md`. The Browser's pad words are those of `facts/browser-devices.md`: the edge word `0x3707A4`, the held word `0x3707A0`, the repeat word `0x3707AC`. Bits: Up `0x1000`, Down `0x4000`, Cross `0x20`, Circle `0x40`, Triangle `0x10`.

## Verifier and captures

Every capture ends `verdict: FOUND the save detail page input` with `CLOCK_BUILD=hdd`. The card images are `tools/mc/make_saves.mjs`'s; the driver is `tools/mc/capture_saves.mjs --verifier verify_browser_detail_input.mjs`.

| Capture | Card image | Covers |
|---|---|---|
| `hddosd-110U-browser-detail-input` | `saves-3` | Up and Down with both wraps, Circle closing, a second opening |
| `hddosd-110U-browser-detail-input-menus` | `saves-3` | Cross on options 0 and 7 |
| `hddosd-110U-browser-detail-input-rows` | `saves-3` | Cross on options 6 and 1, the wraps |
| `hddosd-110U-browser-detail-input-pal` | `saves-3` | `0x3706B0` = 1 written at frame 2: the full count of 25 |
| `hddosd-110U-browser-detail-input-9` | `saves-9` | another card |
| `hddosd-110U-browser-detail-input-hint` | `saves-3` | written: the hint `0x370490` = 5, byte `0x370444` = 1 then 0 |
| `hddosd-110U-browser-detail-input-grid` | `saves-3` | Triangle with `0x370773` written to 0 (no opening); kind 14 with flags 0 written (mode 0) |
| `hddosd-110U-browser-detail-input-grid-held` | `saves-3` | Triangle with Right and Down held |
| `hddosd-110U-browser-detail-input-grid-mode1` | `saves-3` | `rec+0x690` written to 1 (mode 1) |
| `hddosd-110U-browser-detail-input-grid-kind0` | `saves-3` | kind written to 0 (mode 1, the `0x261090` dispatch) |

Mutation: `node References/scripts/mutate.mjs verify_browser_detail_input.mjs --captures 12` kills 49 of 49.

## 1. Opening from the grid

*Verified* (`0x254840` from `0x254F84`, view mode 1). The selected record `rec`:

- Nothing happens while the held word has any of `0xF040`.
- Cross with the gate byte `0x370772` takes the grid's own Cross branch (`0x254FAC..0x255000`, not modelled here).
- Otherwise Triangle opens when the gate byte `0x370773` is not 0 and the edge word has `0x10`. The mode is:
  - 1 when the kind (`rec+0xB0`) is 0 or `rec+0x690` is 1;
  - else 0 when the flags (`rec+0x90`) have `0x10020` or the kind is 14;
  - else no opening: `0x2547C0` runs instead.
- With a mode, `0x254778(rec, mode)` opens the page (`facts/browser-detail.md` section 1) and the sound `(0x6300, 1, 4)` is queued.

A save of a card (kind 17, flags `0x24`) opens in mode 0. The gate byte `0x370773` is one of four (`0x370770 + i`). `0x251C10(3, 1)` sets it from the grid's hint updater `0x251DA0` once the page-in counter `0x37072C` is full (`0x1A`, `0x15` on PAL), `0x370604` and byte `0x370761` are 0, and the record passes the same test as the mode above. `0x251CA8(3)`, `0x251D60` and `0x251CF8` clear it (*read*, `0x251DA0..0x252394`).

## 2. While the page ramps and closes

*Verified* (`0x242228`, called at `0x2538B0` in view mode 2). With the limit 30 (25 when `0x3706B0` is set):

- Counter `0x370730` below the limit and not 0: nothing.
- Counter 0 (the page has closed): `0x3706F8 := 1` (back to the grid) and `0x370738 := 0`. When byte `0x370760` is 0, also `0x370450 := 0` and `0x370440 := -1`. When it is set, `0x252C48` runs and the byte is cleared (*read*). With device `0x370740` 10, a negative step and mode `0x370460` 2, `0x2552E8` runs first (*read*).
- Counter at the limit, byte `0x370760` set: the byte is cleared when `0x370740` is 0, then `0x2401C8` (section 4).
- Counter at the limit otherwise: kinds 0, 5 and 6 with mode not 0 go to `0x261090`, kinds 1 and 12 to `0x2477B0` (*read*), every other kind to `0x241FF8` (section 3).

`0x37096C` set takes another path through `0x2608D8` first (*read*, `0x242228..0x2423E8`; not reached).

## 3. The options

*Verified* (`0x241FF8` with the option state `0x370440` = -1):

- With a hint (`0x370490` not -1), Circle clears the hint to -1 and nothing else happens.
- With byte `0x370444` = 1 (the page leaving), nothing happens.
- In modes 0 and 2 (`0x370460`), `0x251C78(0)` and `0x251C78(1)` set the bytes `0x370BA8`, `0x370BA9` and the words `0x4DA370`, `0x4DA374` to 1. Then, in those modes only, Up (repeat word `0x1000`) before Down (`0x4000`). Either one:
  - zeroes the old row's timer (the doubleword `0x2BA768 + 8i`);
  - moves the selection `0x370464`: Up by -1, wrapping to `0x370468 - 1`; Down by +1, wrapping to 0 at `0x370468`;
  - zeroes the new row's timer;
  - queues `(0x6300, 1, 6)`.
- Then Cross (gate byte `0x370772`, edge `0x20`): `(0x6300, 1, 4)`, `0x251CD0(0)` and `0x251CD0(1)` (bytes and words back to 0 and -1), and `0x241F60`. That enters the selected option (id `0x2BA738[0x370464]`):
  - ids 0, 1, 2, 6 and 8 set `0x370440 :=` the id and `0x370470 := 0`;
  - ids 3 and 7 do the same, then `0x253D28` (`0x370788 := 1`);
  - id 4 sets only `0x370470 := 0`;
  - ids 5 and above 8 do nothing.

  Ids 0, 1, 6 and 7 are verified (the options a card offers that the captures enter); the table `0x365E40` for the others is *read* (`0x241F60..0x241FF4`).
- Else Circle (gate byte `0x370771`, edge `0x40`): `(0x6300, 1, 10)`, then `0x2401D8(0)` in mode 1 for a kind other than 13 (*read*), else `0x2401C8` (section 4).

The row timers rise again in the draw (`facts/browser-detail-draw.md` section 5), after this handler.

The gate bytes `0x370771` and `0x370772` are set on the draw of the frame the counter reaches the limit (*measured*); `0x370773` stays 0 on the page.

With the option state not -1, `0x241FF8` jumps through the table at `0x365E70` (*read*):

| State | Target |
|---|---|
| 0 | `0x245B30` |
| 1 | `0x2455F0` |
| 3 | `0x2445F8` |
| 6 | `0x245B38` |
| 7 | `0x245138` |
| 8 | `0x2445F0` |
| 2, 4, 5, above 8 | return |

Those menus (Copy, Delete, Move, Rename, ...) are not measured.

## 4. Closing

*Verified* (`0x2401C8`): the step `0x370738 := -1`, then `0x251CF8`, which writes -1 to the words `0x4DA350..0x4DA35C` and `0x4DA370..0x4DA37C` and 0 to the bytes `0x370BA8..0x370BAB` and `0x370770..0x370773`. The counter then falls one per frame (`facts/browser-detail-draw.md` section 1) and at 0 the page returns to the grid (section 2).

## Open

- Not reached: `0x37096C` set, `0x2477B0`, `0x252C48`, `0x2552E8`, option ids 3, 4 and 8 (a card's table is 0, 6, 7, 1, 2), an error record (kind 16).
- Only the first call is compared: the option menus, `0x2401D8`, `0x261090`, `0x2547C0`, and the grid's own Cross branch.
