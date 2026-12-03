# Browser save icon load: a card save's icon file into an icon slot

Build: **HDD OSD 1.10U** (canon; every address is its unless "ROM" is written). The ROM 2.30 chain is section 9 and is *read* only.
*Verified* means `verify_browser_save_icon_load.mjs` recomputes the statement from the probed inputs and the card image, and the console's value is equal bit for bit. *Measured* means seen in a capture and not recomputed. *Read* means taken from the disassembly (address range given).

Sources: the verifier `verify_browser_save_icon_load.mjs` (run with `CLOCK_BUILD=hdd`; its allocator model, header test and icon.sys test are inside it, its packet and box models are `browser_icons.mjs`); the card reader `tools/mc/read_card.mjs`; the card image of each capture, `<capture>.ps2` beside its trace. The page that holds the save grid and the icon.sys parse: `browser-saves.md` (sections 5 to 8). The 3D draw of a loaded slot: `browser-icon-draw.md`.

## Verifier and captures

Each capture below ends `verdict: FOUND`; the eight verdicts add to 6564 values equal in 47 loads. Counts are the verifier's output.

| Capture | Requests | Loads (hits, misses) | Valid, invalid | Pictures OSDPIC (hits) | Draws | Exits | Accepted parses | Values equal |
|---|---|---|---|---|---|---|---|---|
| `hddosd-110U-browser-iconload-big` | 2 | 2 (0, 2) | 0, 0 | 2 (1) | 182 | 0 | 0 | 231 in 2 loads |
| `hddosd-110U-browser-iconload-exit` | 3 | 3 (0, 3) | 3, 0 | 1 (1) | 550 | 0 | 3 | 662 in 3 loads |
| `hddosd-110U-browser-iconload-full` | 7 | 7 (0, 7) | 5, 2 | 3 (1) | 750 | 0 | 5 | 994 in 7 loads |
| `hddosd-110U-browser-iconload-icons` | 16 | 13 (0, 13) | 2, 11 | 15 (14) | 1167 | 0 | 2 | 1620 in 13 loads |
| `hddosd-110U-browser-iconload-reentry` | 6 | 6 (3, 3) | 3, 0 | 6 (6) | 521 | 0 | 3 | 737 in 6 loads |
| `hddosd-110U-browser-iconload-reject` | 7 | 7 (0, 7) | 5, 2 | 3 (2) | 742 | 0 | 5 | 986 in 7 loads |
| `hddosd-110U-browser-iconload-rerel` | 6 | 6 (0, 6) | 6, 0 | 6 (6) | 521 | 0 | 6 | 785 in 6 loads |
| `hddosd-110U-browser-iconload-stamps` | 3 | 3 (0, 3) | 3, 0 | 1 (1) | 438 | 0 | 3 | 549 in 3 loads |

Each capture is run as `CLOCK_BUILD=hdd node References/scripts/verify_browser_save_icon_load.mjs <capture>.trace.jsonl`; `run_all.mjs --filter save_icon_load` runs the eight. A request is a call of 0x23F6F8; a load is a request whose route reaches 0x23E368 (section 1). In the big capture, two requests are made: the 0x130000-byte file (section 4) and the 0x20000-byte file, whose read has not completed when the capture ends, so it has no completion check. The 0x131000-byte file of the same card is not requested in the capture.

The three icon.sys files with an empty name field of the icons capture fail the icon.sys parse (browser-saves.md, section 6): they are not routed to 0x23E368 and get the error record (section 6).

Mutation: `node References/scripts/mutate.mjs verify_browser_save_icon_load.mjs --captures 9` runs on the eight captures above and kills 51 of 60 mutants (60 of 73 candidates; none by a crash). The nine survivors are: line 163, `<` changed to `<=` (no capture has slot 44, so the bound is not tested); lines 239 and 407 (the request's type, mode and index words, 3 + 3 mutants); line 257 (the card words, 2 mutants).

Coverage, stated plainly: every request of the eight captures has card 0, index 0, type 2 and mode 0x8427 (measured from the request probes, the words 0x23F6F8 receives; not printed by the verifier, see Open). The verifier checks the card and mode words against the request block, but no capture carries another card number or another name index, so the card and index lines survive mutation. Section 9 (ROM) has no capture.

The controls (a wrong slot rule that the captures must tell apart from the correct one) give another slot on: the first free entry 29 of 47 loads, the largest stamp 29 of 47, the last entry on a tie 25 of 47, no in-use test 13 of 47.

## 1. The request (0x24ABE8, 0x23F6F8)

*Verified* (`request`, `path` and `request` checks of the verifier, every capture): the request's card number (+0x10 and +0x14), mode (+8), name index (+0xC), iconinfo pointer (+0) and dir are the step's arguments.

*Read* (0x24ABE8..0x24AC98, the step): when the record's flag word +0x90 has bit 2 set, the step takes its other branch. Otherwise it reads the save's entry (record +0x138), writes "/" at 0x004727C0 and copies the entry's name (its 32-byte field at entry +0x1C, at most 0x100 bytes) to 0x004727C1. Then it calls 0x23F6F8 with:

- `a0` = the card number word 0x0037062C (0 on every capture);
- `a1` = 0x004727C0, the string "/" + name;
- `a2` = record +0x140, the iconinfo;
- `a3` = the index word 0x00370640 (0 on the grid);
- `t0` = the type word 0x00370634 (2 on every capture);
- `t1` = the entry's mode, the word at entry +0x10.

*Read* (0x23F6F8..0x23F83C, the path builder): clears the hit word 0x00370B1C, clears the request block 0x00470EE0 (0x800 bytes), stores the iconinfo at +0, the index at +0xC, the card number at +0x10 and +0x14, zero at +0x18, and copies the dir into +0x20 and +0x410 and into iconinfo +0x80. The mode is at +8 (*verified*, request checks). Request block words used below: +4 the slot (set on a miss only), +8 mode, +0xC index, +0x10 and +0x14 card number, +0x1C the load flag (1 on a load).

Route. The icon file is loaded through 0x23E368 when the type is not 1, 3, 5 or 7, the mode has no 0x1000 bit and the icon.sys parses (browser-saves.md, section 5). *Verified*: `route` on every request (50 of 50); 47 requests enter 0x23E368.

## 2. The file name (0x23E608)

*Read* (0x23E608..0x23E720): the dir is compared with "BIDATA-SYSTEM", "BEDATA-SYSTEM" and "BADATA-SYSTEM", and with an "sce" name (strncmp of 4 bytes); a match is handled elsewhere in the function (not covered; see Open). Otherwise the file name is the 33-byte entry at 0x00470DB8 + 33 × index (the `sll 5` and `addu` pair, index = request +0xC) and the path is `sprintf("%s/%s", dir, name)`. The call is 0x23E368 with `a0` = the path and `a1` = request +0 (the iconinfo).

*Verified* (`path`, every routed load): the path is "<dir>/<name at icon.sys +260>", for index 0, on 47 of 47 loads; the iconinfo is the request's on 47 of 47. No request of the eight captures takes a device route (the verifier counts such requests as skipped; none was counted). Index 1 and 2 are not captured (Open).

## 3. The slot (0x23E368, 0x25B108, 0x25A810)

*Verified* (`alloc`, `allocated`, `hit`, `miss`, `issued`, `open`, `tag`): the slot, the hit word and the branch, on every load.

*Read*: 0x25B108 calls 0x25A810 with the table 0x002DA620, 44 entries of 0x400 bytes: the path string at +0, the stamp (u64) at +0x3F0, the in-use word at +0x3F8. 0x23E368 builds "mc%d:%s" from the card number and the path and gives it to the allocator.

- An entry whose string equals the path is a **hit**: 0x00370B1C := 1, the slot is that entry, no read is started, and 0x0025AB58(slot, 1) is called.
- Otherwise the slot is the entry with in-use 0 and the smallest stamp; the first one wins a tie; the running minimum starts at 2^64 - 1, and entries with in-use nonzero are skipped. When no entry is free the slot is 0 (*read*; the verifier's model gives 0 in the same case, and no control isolates that case).

Verified: hit or miss matches the table on all 47 loads; 3 of the 47 are hits (all three in reentry), 44 are misses.

A **miss**: iconinfo +8 := 0 and iconinfo +0x10 := the slot (*verified*, 47 of 47 loads, hits included); request +4 := the slot and +0x1C := 1 (*verified*, 44 of 44 misses); 0x23C880 opens the file (section 4); the path is copied into the entry. The verifier checks that the request's type word is not 0x10B on every load; the path for that type (iconinfo +8 := 2) is read only, and no capture has it.

0x0025AB58(slot, a1) (*verified*, 79 of 79 calls): the in-use word := a1, and when a1 is nonzero the stamp := the frame counter 0x00370698 + 1. No captured call has a1 = 0; the a1 = 0 branch, with callers 0x2454C8, 0x245A98 and 0x257668 (*read*), is not reached.

## 4. The read (0x23C880, 0x23C8C0)

*Verified* (`open`, `complete`, `pollFail`; every miss): the copy engine is opened with the card number, "<dir>/<name>" and the destination 0x017C0000 (44 of 44 misses).

*Read* (0x23C8C0, state block 0x00427EC8): in state 0 the poll calls the read at 0x23C950 with `a2` = 0x130000 (the `lui $a2, 0x130000 >> 16` of the delay slot, at 0x23C954). At 0x23C960 the returned count is compared with 0x12FFFF (`sltu`): a count above 0x12FFFF stores state 3 and the result -4 (the count itself when it is negative), and the poll closes; otherwise state 2 stores the count. A result of -4 makes 0x23F840 clear the slot's entry (0x0025B050) and return -4.

*Verified* (`read: a file of 0x130000 bytes or more`, big capture): the 0x130000-byte file (SYNBIG00003) ends in -4 with no completion, the entry of its slot cleared (1024 zero bytes), the other 43 entries unchanged and the request +4 equal to the slot (1 of 1); only that size takes this path (1 of 1). The threshold is verified at 0x130000 only: the completed reads of section 5 are all below it, and a count of 0x12FFFF is not captured.

The 0x130000 length argument is read from the disassembly; no probe sits on the call.

## 5. Completion (0x23E578)

*Verified* (`complete`, `header`, `parsed`, `done`, `result`, `post`; the completed loads: 42 in the eight captures):

- the size word 0x00370B20 equals the file length, and the bytes at 0x017C0000 equal the file's (42 of 42);
- 0x00256788(slot) frees the slot: flag 0, shape word 0 and the total counted down, when the flag 0x004DA780[slot] is 1 (42 of 42; the free does work on 6 of 7 full loads, 3 of 6 rerel loads, and no other load: its controls count the loads whose slot was loaded);
- 0x0023E488 gives the header result, equal to the model on 42 of 42;
- 0x0023AFC8 parses the file exactly when the header is valid (31 of 31), returns 0 for a file the model accepts and -1 otherwise (31 of 31; -1 when the slot's shape word is busy or the model rejects the file).

Result: 0 for a valid file (27 loads) and -4 otherwise (15 loads), 42 of 42. A valid result (27 of 27) leaves the entry holding the path, in-use 1, the stamp = the frame counter + 1, the flag 0x004DA780[slot] equal to 1, and the other entries as they were; 0x00256770 sets the flag and 0x0025AB58(slot, 1) is called. An invalid result (15 of 15) clears the entry (1024 zero bytes), leaves the flag 0 and the shape word 0. The accepted parses are 27 in all; the position box of each is compared, and its vertex packet at slots 0 to 15 (Open for slot 20).

The draw 0x002567D0 takes a slot below 44 on every call (4871 of 4871 draws, the eight captures). The loaded flag is the byte 0x004DA780 + slot (`browser-icon-draw.md`, the kick).

## 6. The error route and OSDPIC11 (0x23F970)

A result of -4 gives the error record (browser-saves.md, section 8). The record's picture is loaded by 0x23F970 as "OSDPIC%d" with index 11, through the same table and allocator (*verified*, `picture` checks: the name, the slot, iconinfo +0x10 = the slot, +0xC = the index, +8 = 0, the entry's name and in-use word, the flag, the other entries unchanged).

Pictures: 37 loads in the eight captures, 32 of them hits of the table (the hit path is 0x25AB58; the miss path is read). Failed requests: 19 of 19 load exactly one picture, OSDPIC11 (*verified*). Requests with a loaded icon: 27 of 27 load no picture (*verified*). Those 46 are the requests the verifier resolves: the big capture's 0x20000-byte request (no completion) and the three hits of reentry (no picture check) are not counted.

## 7. The record (0x25A1A8)

*Verified* (`record`, 67 record setups in the eight captures): record +0x684 = iconinfo +0x10 = the slot the last load or picture gave it, and record +0x680 = 0 for kind 18 and 1 otherwise.

*Measured* (the kind word +0xB0 of the 67 setups at 0x25A2B8, read from the eight traces by a lab listing that no script prints; see Open): kinds 2, 3, 13, 16 and 17 occur, each with +0x680 = 1. Kind 18 is not captured; its 0 branch is read only.

## 8. Page setup and exit

*Verified* (`clears`, `tag`): 0x002554B8 calls 0x00257788, and 0x0025AFE8 clears the in-use word of the 44 entries of the table 0x002DA620 (stride 0x400) and of the 44 entries of the device table 0x002E5620 (stride 0x940); 12 page setups in the eight captures, each leaving the other words unchanged.

*Read*: the exit 0x0024ED20 calls 0x0023FA78, which calls 0x00256788 for each of the 44 slots and then 0x0025AC70, which clears the three tables. No capture reaches the exit (zero exits in the eight captures).

## 9. ROM 2.30 (read; not verified)

No ROM 2.30 capture of a save grid exists, so nothing in this section is verified.

- *Read*, the request 0x23B460: clears the state block 0x003EE300 (0x418 bytes), writes 0x003EE308 = `a4`, 0x003EE310 = 0, 0x003EE714 = `a3`, 0x003EE30C = `a1`, and copies the name into 0x003EE314 and into `a3` +0xA4.
- *Read*, the enter 0x238560: formats "mc%d:%s" (through 0x267C28) and calls the allocator 0x238450 over the table 0x003C2700: 44 entries of 0x970 bytes, the stamp u64 at +0x400, the count word at +0x408 (0x003C2B08 for entry 0) and the in-use word at +0x40C (0x003C2B0C for entry 0). The string compare is 0x253A28.
- *Read*, the allocator 0x238450: an entry whose string equals the path is a hit; otherwise an entry with in-use 0 and count 0 is taken at once; otherwise the in-use-0 entry with the smallest stamp is taken, a later entry winning a tie (the comparison is `>=`). What the allocator returns when no entry has in-use 0 is not read through (Open).
- *Read*, the completion 0x238D60 reads the word at 0x003EE714.

The exit is not identified.

## Open

- Name index 1 (the copy icon) and 2 (the delete icon): no capture. The name table 0x00470DB8 is 33 bytes per index, but the verifier's model reads icon.sys at +260 + 64 × index; which one the console uses for index 1 and 2 needs a capture with index 1 or 2.
- The exit with loaded slots: no capture reaches 0x23FA78.
- 0x0025AB58 with a1 = 0: no capture (its callers are read).
- Kind 18 (+0x680 = 0): no capture.
- A card number other than 0: no capture.
- A file of 0x12FFFF bytes (a count not above the limit): no capture. The 0x131000-byte file of the big card is not requested in its capture.
- The allocator's result when no entry is free: read; no control isolates it.
- The vertex packet and box are compared at slots 0 to 15; the stamps capture's load at slot 20 is not compared.
- Texture packets: the files that claim a texture are not compared (the verifier reports them as not compared on the exit, full, icons, reentry, reject, rerel and stamps captures).
- The request tally (card, index, type, mode of each request) and the kind tally of section 7 are read from the eight traces by a lab listing; no References script prints them. The verifier checks the card and mode words and the +0x680 rule, not the values listed.
- ROM 2.30: the chain of section 9 is read only; no capture, no verifier.
