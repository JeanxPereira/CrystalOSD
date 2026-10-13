# Browser saves: the save detail page (scout reading)

Read, not verified. HDD OSD 1.10U addresses; no ROM 2.30 counterpart was checked (`find_in_rom.mjs` reads
`../../../hddosd-recomp-artifacts/hddosd.elf`, absent beside this worktree). Read with `ida_osd.py decompile` and
checked against `asm.mjs`. Follows `browser-saves-scout.md`.

## Chain

| Role | HDD |
|---|---|
| Grid input (edge word `0x3707A4`) | `0x254840`, from the master `0x253860` |
| Triangle branch (gate `0x370773` at `0x255058`, edge & 0x10 at `0x255064`) | call at `0x2550C4`, effect 4 at `0x2550D4` |
| Cross branch (gate `0x370772` at `0x254F94`, edge & 0x20 at `0x254FA0`) | folder, app, kind 1 only |
| Page open (state writes) | `0x254778` |
| Detail open body (title, break, date, size, iconinfo) | `0x2425E8` |
| Per-frame dispatch (`0x3706F8 == 2`) / option state machine / draw | `0x242228` / `0x241FF8` / `0x242F38` |
| Size helper (rec+0xB8) | `0x2497B8` |
| Title pair reader / pair classifier / helper (table `0x2BB740`) | `0x24A0C0` / `0x249EA8` / `0x24A090` |
| Auto line break / title to text (converter `0x24A5D0` → `0x24A4D0`) | `0x24A2D8` / `0x24A5F0` |
| Record title from a string | `0x25A598` |
| icon.sys name block copy / cache stamp | `0x25A9B0` / `0x25AB30` |
| 3D icon read completion / header check / loader / error | `0x23E578` / `0x23E488` / `0x23AFC8` / `0x25B050` |
| Icon slot marks (table `0x2DA620` stride 0x400; table `0x2E5620` stride 0x940) | `0x25AB58` / `0x25AB88` |

## What it computes (as read)

1. **Open on Triangle, not Cross** (bit names from `facts/browser-devices.md`; `facts/browser-shell.md` lists
   `0x2550D4` effect 4). Record `dword_370820[slot+6] + 1696*cursor` (cursor `0x3707C8`). Mode: kind 0 → 1;
   type +0x690 == 1 → 1; flags & 0x10020 → 0; kind 0xE → 0; else the folder path (`0x2547C0`, `0x252B68`). Mode 0
   with type 2..9 calls `0x254778(rec, 0)` and sends effect 4. A save (kind 17, flags 0x24) takes it. Cross opens
   nothing for a save.
2. **`0x254778`**: `0x2425E8(*(rec+0x134)+0x124, rec, mode, 0)`, then `0x3706F8 := 2`, `0x370738 := 1`,
   `0x370730 := 1`, then `0x251CF8`.
3. **`0x2425E8`**: `dword_37044C` [1] rec, [2] kind, [3] type, [5] mode, [11] flags, [12] a1, [13] index,
   [14] group (rec+0xB4). Title `strcpy(0x2BA5D0, rec+0xBC)`; break rec+0x12C clamped to 48 → `dword_3709A0[107]`,
   length rec+0x124 → [106]. Date (kinds 14..18) from the entry at +8 (sec +9, min +10, hour +11, day +12, month
   +13, year u16 +14; kind 14 reads +1..+6), through `0x2147E8`, `do_format_date`, separator `0x370448`,
   `do_format_time`, into `0x471B30`. Size rec+0xB8 is -1; `0x2497B8(index)` sets KB `(entry+0x14 + 1023) >> 10`
   for kind 15, raw bytes only for index 264, else starts a job. The iconinfo block (rec+0x140..+0x680) is copied
   to `dword_2BAD50`.
4. **`0x25A9B0` and `0x25AB30` copy and stamp; they do not decode** the background, alpha and light dwords. They
   copy 3 strings (+0, +0x21, +0x42), 3 more (+0x63, +0xA3, +0xE3) and the first 0x540 bytes of the iconinfo into
   `0x2BDAE0 + 0xA70*k`, stamp `0x370698 + 1` at +0xA60. The decoder is not located (candidates `0x23FBE8`,
   `0x24E068`, `0x23AFC8`).
5. **Title text (`0x24A5F0`)**: first line up to the break, converted (max 16 chars); a first line of 49 or more
   is cleared; second line 36 bytes from the break, same conversion; the two lines joined (52-byte buffers),
   100 bytes back, break := first line length.
6. **Title pairs (`0x24A0C0`)**, source iconinfo+0x1C: first byte 0 → empty, return 0. PS1 names checked against
   2 names at `0x2BB8C0` and 26 in `specific_ps1_game_list`. Per pair `0x249EA8`: >= 0 keeps (it returns 0 for
   the kanji range `0x889E..0x9872`); other negatives write `0x8140` and count invalid, or -1 with the PS1 flag
   calls `0x24A090`. Up to 33 pairs; invalid → -1, 33 pairs → -2, else the count. rec+0xBC[64] := 0.
7. **Copy and Delete**: state machine `0x241FF8` on `0x3705FC`, cursor `dword_370508[1]`, 265 the exit item.
   Strings through `sub_246728(id)`, ids 1, 32, 34, 35, 37..42, 357, 362, 465, 466 (labels not mapped). States
   0xA..0xC choose the copy target (`0x2496F0(slot)`, `0x251CF8`); state 3 calls `0x249780(slot, rec)`.
8. **3D icon**: `0x23E578` takes size `0x370B20`, buffer `0x017C0000`, runs `0x23E488`, then `0x23AFC8` and
   `0x25AB58(slot, 1)`, or `0x25B050` on failure. Names from icon.sys +260, +324, +388.
9. **Sounds** (bank 0x6300): 4 open, 6 cursor, 7 and 8 folder enter, 9 in `0x241FF8`, 10 back, 11 dialog.

## Probes for a verifier (HDD)

- Edge `0x3707A4`; gates `0x370771..0x370773`; cursor `0x3707C8`; list base `dword_370820[slot+6]`.
- After Triangle: `0x3706F8 == 2`, `0x370738`, `0x370730`, `0x37044C[5]`, title `0x2BA5D0`, date `0x471B30`.
- iconinfo copies `0x2BDAE0 + 0xA70*k` (0x540 bytes), stamp +0xA60; icon `0x370B20`, `0x017C0000`, slot table
  `0x2DA620 + 0x400*slot + 0x3F8`.
- Synthetic cards: distinct dwords in icon.sys +16..+191; titles over the 16-char and 49-char limits; kanji in
  `0x889E..0x9872`; the PS1 name lists.
- Real saves from games in `D:/PS2Library` (booted in Watson, saved to a scratch card) for a real 3D icon and
  real background and light values.

## Open

- The bit-to-button naming, confirmed by a live press.
- `a1` for a save, hence index and whether rec+0xB8 is ever set for kind 17 (the page's size for a save).
- `0x2147E8`, `do_format_date`, `do_format_time`, `0x24A4D0`, `0x24A090`, `0x24A2D8`'s caller.
- Copy and Delete labels and ids; `0x2496F0`, `0x249780`, `0x249928`, `0x2498D0`; the draw `0x242F38`.
- The background, alpha and light decoder.
- `0x23AFC8`, `0x25B050`, `0x251CF8`: names only.
- The whole ROM 2.30 side.
