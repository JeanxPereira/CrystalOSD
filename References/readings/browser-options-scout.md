# Browser option menus and size job (HDD OSD 1.10U, read)

Scratch decompiles: lab/scout/decomp1.txt..decomp5.txt.

## Entries

| Address | Role |
|---|---|
| `0x241F60` | row `0x370464` -> id `0x2BA738[row]` -> state `0x370440` |
| `0x241FF8` | option state switch (sub-state `0x370470`) |
| `0x245B30` / `0x245B38` | Copy / Move: `j 0x245B40` with a0 = 0 / 1 |
| `0x2455F0` | Delete (id 1) |
| `0x245138` | Rename (id 7); gated by byte `0x2BA75F`, 0 on a card save: hint 399 |
| `0x2497B8` | size queue |
| `0x249780` / `0x2496F0` / `0x2498D0` / `0x249928` / `0x249848` | ops 10 (copy write), 11 (target prep), 5 (delete), 6 (move source), 0x11 (rename) |
| `0x24C048` -> `0x24B388` -> `0x24AFF8` | job driver, step switch on `0x3705FC`, op switch on `0x370628` |
| `0x24B368` | op done: clears `0x370604`, queues op 1 |

Id 2 (string 411) has no case in `0x241FF8`: Cross on row 4 leaves `0x370440 = 2` (open).

## Copy / Move (`0x245B40`)

Byte `0x2BA758` (Copy) / `0x2BA75E` (Move) 0: hint 35. Sub-states: 0 init; 2 first valid target (`0x244090`); 3 browse targets, Up `0x8000` / Down `0x2000` on `0x3707A0` (sound 6), Cross (sound 4) -> refuse hint 42, unformatted target -> 11, else op 10 and 6; Circle sound 10 back; 6 wait op 10, `[9]` 1024 hint 357, <0 sound 11; 7 space test (hint 32, 38, 390); 9 error, Circle -> 3; 10..12 Yes/No on `0x370B64` (hints 1, 39, 37); 13 hint 40; 14 hint 465/466 and op 5; 15 wait; 25..28 move source removal; 30, 31 counter to 40 (33 PAL), hint 31, Circle sound 9 closes (`0x2401C8`).

## Delete (`0x2455F0`)

0: byte `0x2BA759` (0: hint 36); 2 wait idle; 3/4 Yes/No on `0x370B64`, Up = Yes, Down = No (`0x3707AC`), Cross Yes -> 5, No/Circle (sound 10) back; 5 hint 463 (464 if index >= 8), op 5, `0x2BC9D8[slot] = 1`; 6 wait, `[6] < 0` sound 11 hint 43; 8 counter to 40 (33 PAL), sound 9, `0x245530`; 9 hint 28, Circle `0x257FD0(rec)` then `0x2401C8`.

## Size

`0x2497B8`: index 264 sets `entry+0x14`; kind 15 at index >= 8 sets `(entry+0x14 + 1023) >> 10`; otherwise queues op 9 (`0x370604 := 2`, `0x370628 := 9`, `0x37062C` index, `0x370634` type, `0x370644` rec+0x1C0, `0x370650` rec, byte `0x370655 := 0`). The queue is not limited to index < 8 (facts/browser-detail.md section 4 says it is; card saves are < 8 either way).

Op 9 (`0x23D850`) lists `"<path>/*"` into `0x428708` (stride 0x11C); step 9 (`0x23DB38`, `0x23D988`) waits for the count N (`0x370AF0`), then `0x23D910`: for each entry with `(mode & 0x20) == 0`, total += `(size + 1023) >> 10`; then total += `(N + 1) / 2` (signed). rec+0xB8 := total ("Counting..." replaced that frame). Open: whether "." and ".." are in N.

## Open

String texts for hints 28..43, 357, 362, 385..405, 411, 463..466; the 1024 value of `[9]`; `0x23DBD8`, `0x23C718` asm; the move removal path; Rename's name entry.
