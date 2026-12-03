# Browser saves: the card page's save grid

Build: **HDD OSD 1.10U** (canon; every address is its unless "ROM" is written). ROM 2.30 is not mapped for this page.
*Verified* means a script recomputes the statement from probed words and compares it with what the console wrote (script and capture named); *measured* means seen in a capture and not recomputed; *read* means taken from the disassembly (address range given).

Sources: the verifier `References/scripts/verify_browser_saves.mjs` (its models are inside the script; the card reader is `tools/mc/read_card.mjs`); the card image of each capture, `<capture>.ps2`, beside its trace in the Watson captures directory. The synthetic cards are written by `tools/mc/make_saves.mjs` (on `tools/mc/make_card.mjs`); the capture driver is `tools/mc/capture_saves.mjs`. The page the grid sits in, its input and its layout: `facts/browser-devices.md` (sections 5 and 7). Card image format: `facts/memory-card-image.md`. Readings: `References/readings/browser-saves-scout.md` (*read*).

## Verifier and captures

All ten captures are verified by `verify_browser_saves.mjs` with `CLOCK_BUILD=hdd`; each ends `verdict: FOUND the save grid`. Counts are the verifier's: entries = `getdir.entry` (one per listed card entry), compares = `sort.compare` (comparisons of the exchange sort), records = `icon.step`, gate = `gate.blocked` / `gate.idle` (frames where the grid cursor was held by the busy gate, and frames where a Left or Right moved it).

| Capture | Card image (`tools/mc/make_saves.mjs` key) | Entries | Compares | Records | Gate blocked / idle | Result |
|---|---|---|---|---|---|---|
| `hddosd-110U-browser-saves-1` | `saves-1`, one save | 1 | 0 | 1 | 0 / 3 | FOUND the save grid |
| `hddosd-110U-browser-saves-3` | `saves-3`, three saves with mixed modify dates | 3 | 3 | 3 | 0 / 3 | FOUND the save grid |
| `hddosd-110U-browser-saves-9` | `saves-9`, nine saves (layout beyond eight) | 9 | 36 | 9 | 6 / 3 | FOUND the save grid |
| `hddosd-110U-browser-saves-bad` | `saves-bad`, a good save, a short icon.sys, one without "PS2D" | 3 | 3 | 3 | 0 / 0 | FOUND the save grid |
| `hddosd-110U-browser-saves-1000` | `saves-1000`, one save with mode 0x1000 | 1 | 0 | 1 | 0 / 3 | FOUND the save grid |
| `hddosd-110U-browser-saves-25` | `saves-25`, twenty-five saves (beyond the window of 20) | 25 | 300 | 18 | 60 / 0 | FOUND the save grid |
| `hddosd-110U-browser-saves-dots` | the `saves-9` image, with five raw-table bytes written by the capture | 9 | 36 | 7 | 0 / 3 | FOUND the save grid |
| `hddosd-110U-browser-saves-titles` | `saves-titles`, sixteen titles | 16 | 120 | 16 | 48 / 0 | FOUND the save grid |
| `hddosd-110U-browser-saves-icons` | `saves-icons`, thirteen icon files and three icon.sys with an empty name field | 16 | 120 | 16 | 39 / 1 | FOUND the save grid |
| `hddosd-110U-browser-saves-iconlimits` | `saves-iconlimits`, nine icon files at the header limits | 9 | 36 | 9 | 12 / 2 | FOUND the save grid |

The `1`, `3`, `9` and `dots` card images are byte-equal to what `tools/mc/make_saves.mjs` writes for `saves-1`, `saves-3`, `saves-9` and `saves-9` (compared). The driver (`tools/mc/capture_saves.mjs`) puts the image into the first card of each Watson instance, launches HDD OSD, presses Cross to enter the card, then Right, Down, Right and Right, waits until the job is idle, and copies the image beside the trace; it restores every card afterwards. The dots capture is the only one whose raw table holds names other than the card's (section 2).

Mutation: `node References/scripts/mutate.mjs verify_browser_saves.mjs --captures 10` kills 27 of 29 mutants. The two survivors, `3600` changed to `3601` and `60` changed to `61` in the date stamp of section 3, do not change the order for valid times (hours 0 to 23, minutes 0 to 59).

## 1. The getdir copy (0x23C718)

*Verified* (`verify_browser_saves.mjs`, sections `getdir.count`, `getdir.destination`, `getdir.entry`, `getdir.card`; every capture above). The poll is the state 2 pass: before it at `0x23C794`, after it at `0x23C828`.

- Count. The count word `0x370ADC` after the pass equals the number of entries the card's root directory lists besides "." and "..". On every capture the root holds two more entries (the two dot entries); the emulator's getdir leaves them out.
- Destination and limit. At the pass the destination word `0x427EAC` is `0x472900` and the limit word `0x427EA4` is `0x400`. The limit is `0x400 - recCount` (*read*, the scout reading's item 2); the captures start their job with recCount 0.
- Raw entry (the emulator's 64-byte entry, `0x017C0000 + 64k`): bytes 0 to 7 the created date and 8 to 15 the modified date, each `pad, sec, min, hour, day, month, year` (year as u16); `+0x10` the size, 0 for a directory; `+0x14` the mode as u16; `+0x20` the name. This is what the card's directory entry gives in the capture images.
- Entry (`0x472900 + 284k`, `0x23C718`): `+0..15` copied from the raw entry; `+0x10` u32 mode (from the raw u16 at `+0x14`); `+0x14` u32 size (raw `+0x10`); `+0x18` 0; `+0x1C` the 32-byte name (from raw `+0x20`, stopped at the first NUL).

Every raw entry equals the card's directory entry (after the capture's own raw writes), and every 284-byte entry equals the conversion above.

## 2. The filter (0x24AA80)

*Verified* (sections `filter.count`, `filter.kept`, `filter.record`, `filter.base`; `verify_browser_saves.mjs`, all captures). The filter is called with the count of the poll (`a0`); it runs with the job type word `0x370634`, the record count word `0x370600` and the record base word `0x370650` (`0x828000 + 0x6A0*rec` in these captures).

- "." and ".." are skipped. The two names are the words at `0x3705E0` and `0x3705E8`, read as C strings.
- Every other entry becomes a record in index order: record j holds `0x472900 + 284*i`, where i is the j-th kept index of the sorted index list (section 3); the kept count is written at the filter's end.
- Only the dots capture reaches a skip: its raw table holds two entries named "." and "..", so 7 of 9 are kept (`filter.kept`). On the other captures the emulator's getdir gives no dot entries and nothing is skipped.
- The count cap at `0x24B4FC..0x24B50C` leaves the count unchanged while the list fits the limit (*read*; the verifier checks the count and that `count + rec <= 0x400` on every call).

## 3. The sort (0x24A960, comparator 0x24A860)

*Verified* for type 2 (sections `sort.calls`, `sort.compare`, `sort.order`). The index list is u16 at `0x4B9900`, one per entry.

- The sort is an exchange sort: for i from 0 to n-2 and j from i+1 to n-1, the comparator is called with `(list[i], list[j])` and the entry table `0x472900`; when it returns 1 the two list elements are exchanged.
- The comparator reads the modified date of each entry (`+8`: pad, sec at `+9`, min `+10`, hour `+11`, day `+12`, month `+13`, year u16 at `+14`). It returns 1 when the first date is older than the second: year first (smaller year returns 1, larger returns 0), then month, then, in the same month, 1 when `stamp(a) <= stamp(b)`, where `stamp = sec + day*86400 + hour*3600 + min*60`.
- Result: the newest modify date comes first. A tie (equal stamps) returns 1 and exchanges, so equal dates are not kept in index order.
- Comparisons per job: n(n-1)/2, as in the table (0, 3, 36, 300, 120, 36 and 120 calls).

The model sorts types 2 and 6. Only type 2 is compared with the console (Open).

## 4. Counts and window (0x24B4DC..0x24B548)

*Verified* (sections `window.list`, `window.limit`, `window.read`).

- Page list count `page+0x1A0` = kept + recCount (`a1+0x1A0`, the window probe at `0x24B548`).
- Window `0x370B88` = `min(list count, first + 20)`, where `first` is the page's first record (`a3`). The window probe of each of the ten captures reads first 0, so on them the window is `min(list count, 20)`.
- Each later advance (`0x24ACA0`) reads the same window word, so the window holds while the job runs (`window.read`).

## 5. Per record: step, path, icon.sys (0x24ABE8, 0x23F6F8, 0x23F4B8)

*Verified* (sections `icon.entry`, `icon.step`, `icon.path`, `icon.route`, `icon.sys.read`, `icon.record.path`). The step runs once per record `rec`, with record base `0x828000 + 0x6A0*rec` and the record's entry pointer at `+0x138`.

- The entry pointer is `0x472900 + 284*keep[rec]` (the rec-th kept entry).
- The record's flag word `+0x90` has bit 2 clear on every captured record (verified, `icon.step`); the step's skip for a set bit is *read* only.
- The step (`0x24ABE8`, *read*) writes `"/"` at `0x004727C0` and copies the entry's name after it (from `0x004727C1`, at most `0x100` bytes; the write is at `0x24AC64`), then calls the path builder `0x23F6F8` with `a0` the card number (word `0x0037062C`, 0 on every capture), `a1` = `0x004727C0`, `a2` record `+0x140`, `a3` the name index (word `0x00370640`, 0 on the grid), `t0` the type (word `0x00370634`, 2 on every capture) and `t1` the entry's mode. The builder copies the dir into the request block at `0x470EE0` (*read*). The request's card, dir, index, type and mode are verified on every request by `verify_browser_save_icon_load.mjs` (`browser-save-icon-load.md`, section 1).
- Route. When the type is 1, 3, 5 or 7, or the mode has bit 0x1000, the icon.sys is not read; the handler is called with a result in -5..-3 (the error record, section 8). The 0x1000 capture reaches this (`icon.route.error`); types 1, 3, 5 and 7 are *read* only, no capture has them.
- Otherwise the icon.sys is read by `0x23F4B8`: size `0x370B20` (equal to the file length), mode `0x470EE8` (equal to the entry mode), card number `0x470EF0` (0; the request's `+0x10`, also `+0x14`, the word that `"mc%d"` formats), and the bytes in `0x017C0000` equal to the file. The verifier reads the file from the card's directory `name`, `icon.sys`. An entry whose mode lacks 0x20 (not a directory), a name matching `B[IEA]DATA-SYSTEM`, or a name starting "BI" is not covered (no capture has one).
- The icon slot of the file is the request's `+4` (`0x470EE4`), set on a miss (the path has no entry in the slot table): verified on 44 of 44 misses by `verify_browser_save_icon_load.mjs`; the hit path does not check it. The slot table, the read and the completion are on `browser-save-icon-load.md`, sections 3 to 5.

## 6. The icon.sys parse (0x23E768) and its fields

*Verified* (sections `icon.sys.next`, `icon.parse`; the parse result and the fields after it, on every captured icon.sys that parses to 1).

Parse result, from the file bytes:

- size below 964: result -4;
- bytes 0 to 3 are not "PS2D": -4;
- the first byte of the icon file name at `+260`, `+324` or `+388` is 0 (each of the three names must be non-empty): -4;
- otherwise 1.

After a result of 1 the fields are written to the record's icon info (`0x140 + …`):

- 16-bit `+4` to iconinfo+4; 16-bit `+6` to iconinfo+6, the line break; 16-bit `+12` to iconinfo+0x18; 16-bit `+14` to iconinfo+0x470;
- the title, 64 bytes at `+192`, to iconinfo+0x1C, with the byte at iconinfo+0x5C 0 after the copy;
- the dwords, bytes `+16` to `+191` (176 bytes), raw to iconinfo+0x480 (their meaning is Open);
- iconinfo+0xC is -1 and iconinfo+8 is 0 (the kind selector, section 8).

The icon file name is the 32-byte field at `+260` (stopped at the first NUL). The icon file is read by its own load (`browser-save-icon-load.md`, sections 4 and 5): the read asks for 0x130000 bytes at `0x017C0000`, its size goes to `0x370B20`, and `0x23E578` runs on the bytes read (`icon.ico.read`: the 13 icon files of the icons capture and the one of the bad capture were read, the 3 icon.sys with an empty name field were not).

## 7. The icon file header (0x23E488)

*Verified* (`icon.result`: the handler result on every record that reads an icon file). The check, in order:

- size under 20, or bytes 0 to 3 not `00 00 01 00`: invalid;
- shapes (int32 at `+4`) 9 or more, or vertices (int32 at `+0x10`) 0x709 or more: invalid;
- frames (int32 at stride + 0x24, stride = vertices * (8*shapes + 16)) 9 or more: invalid;
- the keys (int32 at `+4` of each frame) 11 or more: invalid;
- the file is shorter than the end of its frame data: invalid; otherwise valid.

A valid file gives handler result 0 (the ok record). An invalid one gives -4 (the error record). The model reports *undecided* where the file is shorter than its vertex block and frame header, or where the word at `+8` has bits 2 and 3 both set; no capture reaches either, and the verifier would fail on one of them rather than guess.

The icon files of the icons capture are the variants `iconVariant` lists in `tools/mc/make_saves.mjs` (valid, short, four magic bytes, shapes, vertices, frames, keys, cut, two frames). The iconlimits capture holds the header limits (8 and 9 shapes, 1800 and 1801 vertices, 8 and 9 frames, 10 and 11 keys, two shapes). All of them match the handler result.

## 8. The error record ("Corrupted Data", kind 16)

*Verified* (sections `icon.kind`, `icon.title`, `icon.copy`, `icon.error`; the error record of the bad, iconlimits and 1000 captures). A handler result in -5..-3 is the error route. The captures reach -4 only: from the icon.sys parse, from the icon file header, and from the 0x1000 route. A valid icon file gives 0 (the ok record).

- The message is the string the handler reads at `0x24AE78` (its string id 57, *read*). It reads "Corrupted Data" on the bad and iconlimits captures (*measured*, the verifier compares the record's title with the string read).
- Kind 16 is written to `+0xB0`; the title is the message; the record's break is its own line break (`+0x12C`, the icon.sys line break of the record). The record setup (section 9) gives group 7 and flag 0x80.
- The OSDPIC index is written to `+0x130` and read back equal at `+0x14C`: `picIndex(16) = 11` (`0x253F90`, *read*: kinds below 16 index themselves, any other kind 11).

## 9. The record setup (0x25A1A8)

*Verified* (section `icon.flags`, each record of every capture; model `recordSetup` in the verifier):

- flags (`+0x90`) = `0x24`; `+0x800` when iconinfo+0x470 is 1; `+0x80` when the kind is 16 or the entry mode has bit 3 (0x8).
- group (`+0xB4`): 7 for kind 16; for kind 17 by iconinfo+4: 0 gives 1, 1 gives 4, 3 gives 2, 4 gives 3, 5 gives 5, any other value gives 6.
- length (`+0x124`) = the title's character count; lines (`+0x128`) = 1 when the break is 0 or not below the length, else 2.
- page (`+0x134`) = the handler's `a1`; `+0xB8` = -1; `+0xD0` = 1; `+0xD8` = 0; the words `+0xAC`, `+0xE0`, `+0xE4` and `+0xE8` are 0.

The saves-9 capture covers each group value, the 0x800 flag and the 0x80 flag from the mode.

## 10. The title (0x24A0C0, 0x24A2D8, 0x24A5F0)

*Verified* (section `icon.title`, on the kind 17 records of every capture; `icon.kind` is 17 on all of them).

1. Pairs (0x24A0C0). The 64 bytes at icon.sys `+192` are read in pairs, up to 33 pairs (the title is then at most 64 bytes). A pair is kept when it is one of: `0x8140` (the full-width space), `0x824F` to `0x8258` (digits), `0x8260` to `0x8279` (capitals), `0x8281` to `0x829A` (small letters). Any other pair whose lead byte is below 0x81, a single ASCII byte, becomes `0x8140` and the read advances by one byte; the title is then *zeroed*. A pair in no range with lead 0x81 or above is not modelled (Open).
2. Break. A title that is not zeroed takes the icon.sys line break (`+6`) when it is nonzero, even and below 33. A zeroed title, or one whose break is 0, or odd, or 33 or more, takes the auto break (step 3). A zeroed title is treated as break 0.
3. Auto break (0x24A2D8). Leading and trailing `0x8140` pairs are removed. With at most 16 pairs the break is at the end of the title. Otherwise the break is at pair 16 when that is a space; otherwise it is at the last space among pairs 15 down to `n - 15`; when no space is found there the break is at 32 bytes. The break moves back over any spaces just before it, and the spaces at and after it are removed.
4. Text (0x24A5F0). The first line is the bytes before the break (at most 32 bytes, so at most 16 characters), converted through the 95-entry table at `0x2BB800` (a full-width code gives the ASCII character 0x20 plus its index). The second line is the next 36 bytes, converted the same way. When the second line has more than 16 characters the title is cleared (text empty, break 0). The record's break is the first line's character count, and its text is the first line followed by the second.

Measured results: the 16-character rule is measured for ASCII only (the table holds ASCII; the `saves-titles` capture has `Abcdefghijklmnopqrstuvwxyzabcdef` with break 30, a second line of 17 characters, cleared). An ASCII-only title (every byte a single byte) comes out empty with break 0 (step 1 zeroes it, step 2 takes break 0). The titles capture checks sixteen records, the icons capture sixteen.

## 11. The busy gate (0x254840, 0x254A00)

*Verified* (sections `gate`, `gate.idle`; `verify_browser_saves.mjs`, input probe `0x254840`).

- While the list count, the record count is zero or the busy word `0x370604` is nonzero, the grid cursor does not move, whatever is held. Frames with a direction (Up, Down, Left or Right) held and the gate closed were seen on the 25, titles, icons and iconlimits captures (`gate.pressed`: 4, 4, 3 and 1).
- When the gate is open and Left (0x8000) or Right (0x2000) is held, the cursor equals the grid step of `cursorStep` (`References/model/browser_devices.mjs`, section 7 of `facts/browser-devices.md`): frames compared 3 on the 1, 3, 9, bad, 1000 and dots captures, 2 on iconlimits, 1 on icons.

## Open

- The 0x1000 route through `0x23DF68`: the record takes the error record with the handler called with -4 (section 8), but how `0x23DF68` produces that result is not read.
- Shift-JIS beyond the ranges of section 10 (step 1) and the PS1 save names (names starting "BI"): not modelled, not captured.
- Textured icons: no capture's icon file carries texture data; what the grid does with one is not read.
- `0x23B130`: not identified; not read for this page.
- Types other than 2: the sort on type 6 (the model sorts it; no capture has it), the routes for types 1, 3, 5 and 7 (*read* only), and the icon.sys reads for them.
- Kinds 15 and 18 (iconinfo+8 equal to 2 or 1): no capture; the verifier reports them as not covered.
- Results below -5 (the abort path: `0x252C48`, `0x249680(1)`, *read*). The results -5 and -3, the ends of the error range, are accepted by the verifier and reached by no capture.
- First above 0 and the cap of section 2 (`0x24B4FC..0x24B50C`): every capture starts at first 0 and fits the limit.
- Card numbers other than 0: every capture is card 0 (the verifier reports another card number as not covered). The icon load of a card save is on `browser-save-icon-load.md`.
- The ROM 2.30 chain of this page: not mapped.
- The meaning of the icon.sys background, alpha and light dwords (iconinfo+0x480 for 176 bytes; `0x25A9B0`, `0x25AB30`): copied raw, not decoded.
