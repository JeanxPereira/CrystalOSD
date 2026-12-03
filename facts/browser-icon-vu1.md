# The Browser's 3D icon on VU1

Builds: **HDD OSD 1.10U** (canon) and **ROM 2.30**; NTSC and PAL. Every address names its build: the HDD OSD address first, the ROM 2.30 address in brackets.

*Verified* means `References/scripts/verify_browser_icon_vu1.mjs` recomputes the value from the EE memory the capture probed and it equals what the console sent, word for word. The recomputation runs the microprogram instruction by instruction in `References/model/browser_icon_vu1.mjs`. *Measured* means seen in a capture or in the model's log of a capture and not recomputed by the verifier; the script or the command that measured it is named. *Read* means taken from the decoded program (instruction index `pc`, the program's own numbering from 0).

This page starts where the slot's kick hands its three DMA chains to VIF1. The EE side (the chains' matrices, the lights, the vertex packet's load, the kick itself) is in `browser-icon-draw.md`.

## 1. Result

*Verified.* Every chunk of every icon draw equals the packet the microprogram kicks, in all 21 manifest entries: `node References/scripts/run_all.mjs --filter icon_vu1` gives 21 of 21 pass. HDD OSD 1.10U has 11 entries (10 NTSC, 1 PAL), ROM 2.30 has 10 (9 NTSC, 1 PAL).

| Capture | Build | Video | Programs (draws) | Chunks equal | Words compared | Words depending on state | Vertices | Vertices with ADC |
|---|---|---|---|---|---|---|---|---|
| `hddosd-110U-browser-icons-edge` | HDD OSD | NTSC | S=2 (2), S=4 (4) | 34 of 34 | 17990 | 2 | 1488 | 1278 |
| `hddosd-110U-browser-icons-math` | HDD OSD | NTSC | S=1 (93) | 403 of 403 | 282842 | 2 | 23436 | 10893 |
| `hddosd-110U-browser-icons-math-fade` | HDD OSD | NTSC | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 701 |
| `hddosd-110U-browser-icons-math-keys` | HDD OSD | NTSC | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 742 |
| `hddosd-110U-browser-icons-math-light` | HDD OSD | NTSC | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 701 |
| `hddosd-110U-browser-icons-math-progs-a` | HDD OSD | NTSC | S=2 (2), S=4 (4) | 34 of 34 | 17990 | 2 | 1488 | 755 |
| `hddosd-110U-browser-icons-math-progs-b` | HDD OSD | NTSC | S=6 (2), S=8 (4) | 30 of 30 | 11782 | 2 | 972 | 886 |
| `hddosd-110U-browser-icons-math-reject` | HDD OSD | NTSC | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 701 |
| `hddosd-110U-browser-icons-math-states` | HDD OSD | NTSC | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 701 |
| `hddosd-110U-browser-icons-trace` | HDD OSD | NTSC | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 701 |
| `hddosd-110U-pal-browser-icons-math` | HDD OSD | PAL | S=1 (6) | 26 of 26 | 18246 | 2 | 1512 | 701 |
| `rom-0230A-browser-icons-edge` | ROM 2.30 | NTSC | S=4 (4) | 28 of 28 | 14318 | 50 | 1188 | 754 |
| `rom-0230A-browser-icons-math` | ROM 2.30 | NTSC | S=1 (56) | 280 of 280 | 202718 | 2 | 16800 | 7762 |
| `rom-0230A-browser-icons-math-keys` | ROM 2.30 | NTSC | S=1 (4) | 20 of 20 | 14478 | 2 | 1200 | 588 |
| `rom-0230A-browser-icons-math-light` | ROM 2.30 | NTSC | S=1 (6) | 32 of 32 | 24030 | 2 | 1992 | 926 |
| `rom-0230A-browser-icons-math-progs-2` | ROM 2.30 | NTSC | S=2 (4) | 20 of 20 | 14334 | 2 | 1188 | 694 |
| `rom-0230A-browser-icons-math-progs-4` | ROM 2.30 | NTSC | S=4 (4) | 28 of 28 | 14318 | 50 | 1188 | 818 |
| `rom-0230A-browser-icons-math-progs-6` | ROM 2.30 | NTSC | S=6 (4) | 20 of 20 | 9294 | 2 | 768 | 603 |
| `rom-0230A-browser-icons-math-progs-8` | ROM 2.30 | NTSC | S=8 (4) | 24 of 24 | 9310 | 2 | 768 | 645 |
| `rom-0230A-browser-icons-math-states` | ROM 2.30 | NTSC | S=1 (4) | 20 of 20 | 14478 | 2 | 1200 | 555 |
| `rom-0230E-pal-browser-icons-math` | ROM 2.30 | PAL | S=1 (4) | 20 of 20 | 14478 | 2 | 1200 | 551 |

Columns, from the verifier's output (`CLOCK_BUILD=hdd|rom`, `CLOCK_VIDEO=pal` on the PAL captures): *Programs* is the verifier's per-program tally; *Words depending on state* is the count of the words the 24 junk starting states disagree on, which are not compared (section 5).

*Verified* skips: the state-dependent words are 2 per capture in every capture except `rom-0230A-browser-icons-edge` and `rom-0230A-browser-icons-math-progs-4`, which skip 50 each (section 11).

*Measured.* The verifier's controls on the HDD OSD math capture (one ulp in matrix B[3][2]; one light direction sign flipped; one light colour changed; one wrong header float h): 34, 29, 34 and 34 chunks differ, the controls' counts for the draws at the head of the capture. ROM 2.30 math: 40, 32, 40, 40.

## 2. The chains and the slot

The draw sends three DMA chains in order, with the channel in chain mode and TTE set, so the upper half of every tag is also VIF codes (`browser-icon-draw.md`, section 6):

- The view-projection matrix B: chain `0x002A5A40` [`0x00274BC0`], sent by `0x0023A478` [`0x00236AB8`]. One UNPACK to VU 0 to 3.
- The lights: chain `0x002A5A60` [`0x00274BE0`], sent by `0x0023A580` [`0x00236BC0`]. One UNPACK of 8 quadwords: the colour matrix to VU 8 to 11 and the direction matrix to VU 12 to 15.
- The slot chain at `table[slot]` (table `0x00426C84` [`0x00392C54`]), sent by `0x0023A7F8` [`0x00236E38`]: a DIRECTHL texture, the MPG program, the slot block (UNPACK of the world matrix A to VU 4 to 7; UNPACK of the weights and the header float to VU 20 to 27; MSCAL 0; BASE; OFFSET), and the vertex packet (chunks of UNPACK, each run by MSCNT), then END.

*Verified* (the verifier's `draws`): the slot chain starts at `0x002A5A80 + 0x50 slot` [`0x00274C00 + 0x50 slot`], and `table[slot]` holds that address. The program's address is the word at `+0x14` of that descriptor. The verifier refuses a draw whose table entry differs.

*Read*: the program's VIF MPG code is at the address the descriptor names; the instructions begin 4 bytes later (section 3).

## 3. The five programs

Each slot's shape count S selects one of five programs. The code is an MPG (VIF code `0x4A`); the instructions are 64-bit pairs with the lower word at the lower address and the upper word second.

| S | HDD OSD MPG address | ROM 2.30 MPG address | Instructions | SHA-1 of the loaded words (12 hex digits) |
|---|---|---|---|---|
| 1 | `0x002A6B10` | `0x00275C90` | 119 | `3958a5d03ff8` |
| 2 | `0x002A6ED0` | `0x00276050` | 135 | `03282ea322c3` |
| 4 | `0x002A7310` | `0x00276490` | 136 | `384d5ce446eb` |
| 6 | `0x002A7760` | `0x002768E0` | 123 | `31694b73f6c6` |
| 8 | `0x002A7B40` | `0x00276CC0` | 123 | `dca0858e0be4` |

*Measured* (the program is loaded through the model's VIF path, `Vif1.chain`, from the kick image of each draw). The hash of each program's loaded words is equal on the two builds for every S: HDD OSD `hddosd-110U-browser-icons-math` (S=1), `-math-progs-a` (S=2, 4) and `-math-progs-b` (S=6, 8); ROM 2.30 `rom-0230A-browser-icons-math` (S=1), `-math-progs-2` (S=2), `-math-progs-4` (S=4), `-math-progs-6` (S=6) and `-math-progs-8` (S=8). The programs are byte-identical on both builds. No script prints these hashes or counts; the measurement is in section 11.

Every instruction the five programs contain is in the model's set (`decodeUpper`, `decodeLower`); an instruction outside the set stops the run. The model runs each program's own instructions with the VU's arithmetic (section 7).

## 4. The program's flow

*Read* (`pc` as decoded from the five programs; S=1 is shown, the other four share the structure):

- `pc 0` to `20`: the setup run by MSCAL 0 once per draw; the upper END bit is at `pc 20`, so the run ends there and the next run starts at `pc 21`. `pc 3` is `BAL` to the subroutine at `pc 91` to `117` (its `JR` at `pc 117`), with `pc 4` (`LQ vf31, 24(vi0)`, the header float h) in its delay slot. The subroutine multiplies the matrix at vi1 (B, VU 0 to 3) by the matrix at vi2 (A, VU 4 to 7) and stores the four result rows at vi3 = 16 with `SQI vf12` to `vf15` (`pc 103`, `107`, `111`, `115`). `pc 5` to `7` build `vi14 = 0x8000`. `pc 8` to `19` load the light colour (VU 8 to 11 into vf9 to vf12), the light direction (VU 12 to 15 into vf5 to vf8) and the B·A rows (VU 16 to 19 into vf1 to vf4).
- `pc 21` to `85`: one chunk, run by each MSCNT. `pc 22` is `XTOP vi1`, the buffer the unpacks filled (TOP). `pc 26` loads the chunk's header qword from TOP into vf15; `pc 29` stores it at the output start, TOP + 277 (`pc 28`, `vi2 = vi1 + 277`). The vertices are loaded from TOP + 1 (`pc 27`, `vi3 = vi1 + 1`).
- Per vertex: the output is three quadwords written in order: ST (`SQ vf23` at `pc 61`), XYZF2 (`SQ vf27` at `pc 64`) and RGBAQ (`SQ vf18` at `pc 73`). `pc 60` converts vf28 to vf27 with FTOI4 (the XYZ), `pc 67` converts vf19 to vf18 with FTOI0 (the colour).
- `pc 84`: `XGKICK vi2` sends the packet that starts at the output start. `pc 85` ends the chunk.

The packet's layout, per chunk: a header qword (the GIF tag: NLOOP, EOP, PRE, PRIM, FLG, NREG, REGS), then per vertex ST, RGBAQ and XYZF2. The XYZF2 w word is 15, or `0x8000` when the cull (section 6) sets it.

## 5. VU data memory

*Measured* (the model's log of the VU's reads and writes per chain, for the S=1 program of `hddosd-110U-browser-icons-math`; the same map holds for the five programs, since the chains and the buffers are the same):

| VU quadwords | Written by | Read by the program |
|---|---|---|
| 0 to 3 | chain B's UNPACK (`0x002A5A40`) | the setup's B rows (the BAL subroutine) |
| 4 to 7 | slot block's UNPACK of the world matrix A | the BAL subroutine |
| 8 to 11 | light chain's UNPACK of 8, the colour matrix | the setup (`pc 8` to `11`) |
| 12 to 15 | light chain's UNPACK of 8, the direction matrix | the setup (`pc 12` to `15`) |
| 16 to 19 | the program itself: the BAL subroutine's `SQI` (`pc 103` to `115`) | the setup (`pc 16` to `19`) |
| 20 to 27 | slot block's UNPACK of 8: the weights and the header float | in S=1 only quadword 24 (`LQ vf31, 24(vi0)` at `pc 4`, used as .x); 20 in S=2 and S=4; 20 and 21 in S=6 and S=8 |
| 28 | TOP of the first buffer, the header qword of a chunk | `pc 26`; BASE 28, OFFSET `0x1F2` (498) |
| 526 | TOP of the second buffer (BASE + OFFSET) | the same reads as 28, in the alternate run |
| TOP + 1 onward | the chunk's vertex packet (UNPACK, MSCNT) | `pc 27` to `59` |
| TOP + 277 onward | the output packet (`pc 29`, `pc 61` to `73`) | XGKICK at `pc 84` |

Nothing in the VIF writes quadwords 16 to 19; the program writes them (*measured*, the same log).

The two buffers alternate: each MSCAL or MSCNT run takes TOP from the buffer the unpacks filled and moves to the other one (*read*, `Vif1.start`).

## 6. The cull (ADC)

The program tests each vertex's window and sets the XYZF2 w word to `0x8000` when the test says so.

*Read*: `pc 65` (OPMULA) and `pc 66` (OPMSUB) compute the cross product of vf17 and vf26. Only the z lane feeds a kicked word; the x and y lanes are not verified (section 10). `pc 70` (`SUB` on lane z, into vf16) subtracts h, the header float in vf31's x lane (loaded at `pc 4`). `pc 74` (`MUL` on lane z by vf0.w, which is 1.0) keeps the z value. `pc 78` (FMAND) sets `vi13 = MAC & vi12`, where `vi12 = 32` (`pc 47`): bit 5 of the MAC word is the sign flag of lane z. `pc 79` (IBNE vi13, vi0, to `pc 89`) branches when the sign is set; `pc 89` is `B` to `pc 81` with `pc 90` (`ISW vi14` to address vi9 - 3, lane w) in its delay slot. So the w word of the vertex's XYZF2 is `0x8000` when the z sign is set, and it is not written otherwise.

*Read*: the loop runs from `pc 49` to `pc 82`. `pc 81` (IADDI vi10, -1) and `pc 82` (IBNE vi10, vi0, to `pc 49`) repeat it. The IBNE reads vi10 as it was before the IADDI (section 8), so a chunk runs n + 1 iterations and the last iteration reads the window one vertex past its end.

*Verified*: the cull's word for each vertex (the w word of the XYZF2 qword, word `4 (3 + 3v) + 3` of the packet). Every w word equals the model's in all 21 captures, except the state-dependent words below.

*Verified, with a state-dependent exception.* VU registers and memory carry from one chunk to the next and from one draw to the next (the model keeps them). The verifier starts from 24 junk states (`JUNK` in the verifier). The first two vertices' ADC words (word 15 and word 27 of a chunk) read the window of the vertices before them. When the chunk's run began from registers the capture never wrote, or read VU memory the capture never wrote, the packet is marked tainted. In a tainted packet the verifier skips those two words where the junk states disagree and counts them ("depending on state the capture never wrote"). Any other disagreement is a failure. The skipped counts are in section 1; the ROM 2.30 S=4 cull bits that the skip leaves mostly unverified are in section 11.

## 7. Arithmetic

*Read* (`References/model/browser_icon_vu1.mjs`, `executeUpper`, `commit`):

- A denormal operand reads as a signed zero; an infinity or NaN operand reads as the largest single of its sign.
- Each FMAC result is the EE's operation (`References/lib/ee-float.mjs`: `add`, `sub`, `mul`, `flushIn`, `floatBits`): every single-precision operation is cut toward zero, with no denormals, as the EE does (the rule in `.claude/AGENT_KIT.md`). A multiply-add is the product cut, then the sum cut.
- DIV's quotient is `div` (cut toward zero). FTOI0 and FTOI4 truncate toward zero (`toInt`) after the scale (1 or 16).
- The MAC word: bit `3 - k` is the zero flag of lane k (`(bits & 0x7FFFFFFF) == 0`), bit `7 - k` is its sign (bit 31).

## 8. Pipeline rules and what pins them

*Measured* by a scratch harness, not in the repository, that mutates the model's rules and runs the verifier on 10 captures covering all five programs on both builds and PAL (section 10). A mutant the verifier refuses is killed.

- **MAC flags** are visible to FMAND 4 cycles after the FMAC op (`FMAC_LATENCY` in the model). Mutants with 2, 3 and 5 are killed; the S=6 and S=8 programs pin 4 exactly.
- **Integer branches** read a register as it was before the instruction written just before them, since the ALU result lands the cycle after the branch reads. The FMAND exception (a branch after FMAND reads the new value) is killed by the S=1, S=2 and S=4 mutants only.
- **Q latency** (7 cycles after DIV in the model) is not observable in the kicked words: the programs read Q only 7 cycles after DIV (`pc 49` DIV, `pc 56` MUL q), so no latency mutant changes a kicked word.
- **The register-ready stall** (the model waits 4 cycles for an FMAC result, `FMAC_LATENCY`) is not observable in the kicked words.

*Read and model choices, not verified*: no capture distinguishes these, so each is a choice of the model: the denormal flush and the infinity and NaN clamp (section 7); FTOI saturation; MAX and MINI on ties and on -0 (MAX returns y when x is not greater, MINI returns y when x is not less; 2108 ties in 24242 MAX lanes give the same value either way); the zero flag (FMAND tests only the sign bit, so the zero flag is not observable); the overflow and underflow MAC flags (FMAND with a mask above `0xFF` stops the model, and the five programs do not use it).

## 9. Video mode

*Verified*: the NTSC and PAL captures both pass with every word equal (section 1). HDD OSD `hddosd-110U-pal-browser-icons-math` gives 26 chunks of 6 draws, ROM 2.30 `rom-0230E-pal-browser-icons-math` 20 chunks of 4 draws; their counts differ from the NTSC captures because they are different captures. Nothing in the program depends on the video mode: the same program bytes produce the packets of both modes.

## 10. Verifier and mutation

The verifier is `References/scripts/verify_browser_icon_vu1.mjs`, run by `node References/scripts/run_all.mjs --filter icon_vu1` (21 manifest entries). The verdict requires the verifier's three self-checks (`judgeSelfCheck`, `compareSelfCheck`, `memorySelfCheck`) to pass as well as every chunk to be equal.

*Measured* by the scratch harness (not in the repository):

- `mutate.mjs` on the verifier finds 1 candidate, killed. The arithmetic is in the model, which `mutate.mjs` does not target. Model mutation, sampled: model lines 33 to 343, 62 of 100 killed; lines 345 to 416, 22 of 30 killed (354 and 118 candidates in those ranges; the rest unsampled).
- Survivors, by class:
  - equivalent or inert: error texts, junk-state generation, cycle and flip resets that are overwritten, words never executed;
  - not reached by any capture: inf and NaN operands, MULA lanes 1 to 3 decode, imm15 high bits, FMAND mask high bits, IADDI sign width, SQ with an offset, REGLIST and PACKED GIF tags, a second GIF tag in one packet, UNPACK formats other than V4-32 with cl equal to wl, MPG skip;
  - not observable in the kicked words: the register-ready stall and Q latency (section 8); OPMULA and OPMSUB x and y lanes (only z feeds a kicked word); the MAC zero flag; MAX ties (section 8);
  - unexplained: model line 391, the TOP and TOPS flip reset at OFFSET (flip 0 to 1 changes no word, though the flip occurs). Section 11.

*Measured* negative control: on `hddosd-110U-browser-detail-3` (no icon draws) the verifier prints `chunks equal 0 of 0`, `words compared 0` and `verdict: PARTIAL`. `judge()` needs chunks above 0, every chunk equal, a program, and four nonzero controls.

## 11. Open

- **ROM 2.30 S=4 cull bits of the first two vertices.** In `rom-0230A-browser-icons-edge` and `rom-0230A-browser-icons-math-progs-4` all 28 chunks start tainted, and about 25 of them show an ADC disagreement between the junk states, so their skipped words (50 each) are not compared. The cull bits of the first two vertices of ROM 2.30 S=4 chunks are therefore mostly unverified. On HDD OSD (`hddosd-110U-browser-icons-edge`, S=2 and S=4 together) 1 of the 34 chunks is tainted and none disagree. Script that would settle it: `verify_browser_icon_vu1.mjs` on a ROM 2.30 S=4 capture whose chunks start from registers and memory the capture wrote.
- **Model line 391, the TOP and TOPS flip reset at OFFSET.** The flip goes from 0 to 1 and no kicked word changes, though the flip occurs. Its effect is not explained. Script that would settle it: a `mutate.mjs` run on the model's line 391 with the packets compared on every capture of section 1.
- **Q latency and the register-ready stall are not observable in the kicked words** (section 8). The model's values (7 and 4) are read, not verified. Script that would settle it: a program whose kicked words depend on Q earlier than 7 cycles after DIV or on a register read before its stall; none of the five programs does.
- **An earlier Q-latency mutant of 8 was reported killed.** The scratch harness of section 10 does not reproduce that kill, since Q is always read 7 cycles after DIV. Script that would settle it: `mutate.mjs` on the model's `Q_LATENCY` set to 8 on the 10 captures of section 10.
- **Unpinned float edge cases** (section 8): denormal flush, infinity and NaN clamp, FTOI saturation, MAX and MINI ties and -0, zero flag, overflow and underflow MAC flags. No capture distinguishes them.
- **OPMULA and OPMSUB x and y lanes** (section 6): only z feeds a kicked word, so x and y are not verified.
- **The program hashes and instruction counts (section 3) have no script.** They were measured with a scratch loader (the model's `Vif1.chain` on each draw's image) that is not in the repository. Script that would settle it: `verify_browser_icon_vu1.mjs` with the loaded program words printed and hashed per S.
- **The mutation harness of section 10 is not in the repository.** Script that would settle it: `mutate.mjs` on the model's lines 33 to 416 with the 10 captures of section 10 as the sample, kept in the repository.
