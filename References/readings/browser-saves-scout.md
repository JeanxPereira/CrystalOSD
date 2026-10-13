# Browser saves: the card page's save grid (scout reading)

Read, not verified. HDD OSD 1.10U addresses; ROM 2.30 counterparts are unverified unless marked (the ROM job
pump `0x244DB8` differs from HDD `0x24B388` in 350 of 364 words, `diff_rom.mjs`). Read with `ida_osd.py decompile`
and checked against `asm.mjs`.

## Chain

| Role | HDD | ROM 2.30 (unverified) |
|---|---|---|
| Page item builder (kind 0 root, 2..9 card) | `0x249AB8` | `0x26CCB8` |
| Card page open per slot | `0x2499E8` (from `0x249AB8` at `0x249CE0`) | `0x2092B0` |
| Page push | `0x253488` (`jal 0x249AB8` at `0x25359C`; page stride 0x1C0; page init `0x2555F8`) | `0x20FA38` |
| Job pump (switch on `0x3705FC`, table `0x3663C0`) | `0x24B388`, hosted by `0x24C048` | `0x244DB8` (not the same code) |
| Action dispatcher (action `0x370628`) | `0x24AFF8` | `0x23B598` |
| getdir wrapper / `sceMcGetDir` call | `0x23C680` / `0x23C704` | `0x216BAC` |
| getdir completion (64-byte table to 284-byte entries) | `0x23C718` | `0x259F38` |
| Sync helper | `0x23C430` | |
| Filter and sort gate | `0x24AA80` | `0x252E48` |
| Sort / comparator | `0x24A960` / `0x24A860` | `0x214444` / |
| Per-record step (action 3) | `0x24ABE8` | `0x201360` |
| Icon path builder | `0x23F6F8` | `0x23B460` |
| icon.sys open / read poll | `0x23F5F0` / `0x23C8C0` | `0x2280F0` / `0x25C0F4` |
| icon.sys parser (fallback) | `0x23E768` (`0x23E740`) | `0x205110` |
| Title and line-break handler, errors | `0x24AD88` | `0x2449C8` |
| Per-record advance | `0x24ACA0` | |
| Grid input / layout / status line | `0x254840` / `0x2551B0` / `0x2516F0` | facts `0x24E440` / `0x24F2E8` / `0x250A0C` |

## What it computes (as read)

1. **Open** (`0x2499E8`, slot i = kind - 2). Page `0x2BD420 + 0x1C0*depth`; record base `0x370838 + 4*depth`;
   records 0x6A0 (1696) bytes. Type word zero: clear the job and page+0x1A0. Format word zero: Format dialog
   (facts/browser-devices.md section 8). Else start the job: action `0x370628 := 2` (getdir), slot `0x37062C`,
   type `0x370634`, page `0x37064C`, record base `0x370650`, busy `0x370604 := 1`, recCount `0x370600 := 0`,
   `0x370640 := 0`. Page+0x190 takes the free KB.
2. **getdir** (pump case 0 → `0x24AFF8` action 2): `0x23C680(slot, "/*", 0, maxent = 0x400 - recCount,
   dst 0x472900)`, which calls `sceMcGetDir(port = slot>>2, slot & 3, "/*", 0, maxent, 0x017C0000)`.
3. **Poll** (pump case 2, once per pass, `0x23C718`): `sceMcSync` until done; each 64-byte entry at
   `0x017C0000 + 64k` becomes a 284-byte entry at `0x472900 + 284k`: +0..15 the two date structs, +0x10 u16 mode,
   +0x14 u32 size, +0x18 0, +0x1C name (32 bytes). Count at `0x370ADC`. A negative count gives an empty list.
4. **Cap and filter** (`0x24AA80`): count capped at `0x400 - recCount`; for types 2 and 6 the index list
   (`0x4B9900`, u16) is sorted first; names "." and ".." are skipped; every other entry becomes a record
   (record+0x138 = entry). Non-directories are not filtered here.
5. **Sort** (types 2 and 6): exchange sort, comparator `0x24A860` on the date at entry+8 (sec +1, min +2,
   hour +3, day +4, month +5, year u16 +6): year, then month, then day*86400 + hour*3600 + min*60 + sec;
   newest first.
6. **Counts**: page+0x1A0 := kept + recCount (list count); window `0x370B88 := min(list, page+0x198 + 20)`;
   then action 3 from record `first = page+0x198`.
7. **Per record** (`0x24ABE8`): unless record+0x90 & 4, path "/" + name; `0x23F6F8` copies it to record+0x1C0;
   types 1, 3, 5, 7 or mode & 0x1000 go to `0x23DF68`; otherwise "mc%d:/name/icon.sys" is opened and read
   whole into `0x017C0000` (limit 0x130000). Completion `0x23F4B8`: mode & 0x20 clear → the file path; size >=
   964 → the parser `0x23E768`; else `0x23E740` (-4).
8. **icon.sys** (`0x23E768`): magic "PS2D"; u16 +4 → iconinfo+4; u16 +6 → iconinfo+6 (line break, record+0x12C,
   used by `0x24A5F0`); u16 +12 → iconinfo+24; u16 +14 → iconinfo+0x470; title 64 bytes at +192 → iconinfo+28
   (100 bytes copied to record+0xBC); icon names 32 bytes at +260 (must be nonzero, else -4), +324 (copy), +388
   (delete); dwords +16..+191 raw to iconinfo+0x480..+0x51C (background, alpha, lights; decoded in `0x25A9B0`,
   `0x25AB30`, not read). `0x24AD88` maps iconinfo+8 (0/1/2) to kinds 17/18/15 (record+0xB0).
9. **Advance** (`0x24ACA0`): recCount++; below the window, action 3 on the next record; else recCount := list
   count, busy 0, action 1.

The grid input `0x254840` returns without moving while list count, recCount or busy forbid it (`0x254A00..0x254A10`).
The card page uses the same layout `0x2551B0` as the root page. While the job step is 3 the status line draws
string id 0x52 with alpha 164 + 50*cos(...) (`0x2516F0`); the string is not confirmed.

Errors: getdir failure gives an empty list (status 0x50). Icon read -5..-3 and the parser's -4 take the error
branch (string id 57 or `0x25A598`); other negatives abort the job (`0x252C48`, `0x249680(1)`).

Detail page entry points (not read): `0x25AB58`, `0x25AB88`, `0x25A598`, `0x25A1A8`, `0x25A120`, `0x25A9B0`,
`0x25AB30`, `0x24A5F0`, `0x24A2D8`, `0x24A0C0`.

## Probes for a verifier (HDD)

- Job: `0x3705FC` step, `0x370600` recCount, `0x370604` busy, `0x370628` action, `0x37062C` slot, `0x370634` type,
  `0x37064C` page, `0x370650` record base, `0x37065C` count, `0x370640`, `0x370B88` window, `0x370ADC` getdir count,
  `0x370B20` icon size.
- Page `0x2BD420 + 0x1C0*depth` (depth `0x370728`): +0xF8 flags, +0x190 free KB, +0x198 first, +0x1A0 list count,
  +0x1A4 second limit.
- Record `base + 0x6A0*i`: +0x90 flags, +0xB0 kind, +0xBC title, +0x12C line break, +0x138 entry, +0x140 iconinfo,
  +0x1C0 path.
- Entries `0x472900 + 284k`, index list `0x4B9900`, raw table `0x017C0000 + 64k`.
- Captures (synthetic card images): 1 save; 3 saves with mixed modify dates (sort); 9 saves (layout beyond 8); a
  save whose icon.sys is short or lacks "PS2D"; a save whose mode has 0x1000.

## Open

- The ROM 2.30 chain (only names mapped; its window caps at 20 through `0x239C48`, not compared).
- Writers of `0x370600`, `0x370604`, page+0x198, page+0x1A4.
- The icon.sys raw dwords' meaning (`0x25A9B0`, `0x25AB30`); record flag 4 at +0x90; the slot-264 branch.
- Whether the sort gate covers type 6 (only the compare with 2 was checked in asm).
- Which `0x249AB8` caller runs on Cross into a card page.
- String id 0x52 and the error strings.
