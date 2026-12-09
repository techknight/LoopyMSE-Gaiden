# LoopyProbe

A Casio Loopy homebrew ROM that measures, on a real console, the behaviour
LoopyMSE-Gaiden and the hardware reference (the *Casio Loopy Hardware
Megadoc*) disagree on. It logs every result to the cartridge's save RAM (so
the `.sav` can be dumped and decoded) and shows its progress on screen. The
same ROM run in the emulator gives the emulator's answers, so the two
reports compare line for line.

The probe has two runs, each its own build (`RUN` in the Makefile): run 1
asked questions 1-5 and two consoles have answered it; run 2, the current
`LoopyProbe.bin`, asks questions 6-10.

## What it measures

### Run 1

| # | Question | Reference says | Emulator said before | Consoles say (`results/hardware`, `results/hardware-2`) |
| --- | --- | --- | --- | --- |
| 1 | Frame period | 1365 VDP cycles a line at 21.477272 MHz, 263 lines: 267,441.6 CPU cycles (59.826 Hz) | 266,419 (60.06 Hz) | **267,892.4** and **267,767.4** CPU cycles, 263 lines (0.17% and 0.12% longer than the reference; the emulator uses the mean, 267,829.9) |
| 2 | HCOUNT / VCOUNT (0x0C058002/4) | HCOUNT 0x000-0x101 (4 VDP cycles a step), then 0x1AC-0x1FF; VCOUNT steps at that jump; after the last active line it becomes 0x1D9 (224 lines) or 0x1E9 (240) and counts to 0x1FF | (the reference, from the source) | the reference |
| 3 | Fetch and memory costs | BIOS fetch 1 cycle; work RAM write in the open 1 KB row 1 cycle | console timing model: BIOS fetch 3, open-row write 2 | BIOS fetch 1 (the reference); open-row write 2.55 (the model, plus refresh) |
| 4 | Raster artifacts | palette writes clean; palette reads, and tile VRAM accesses while a BG/OBJ layer is on, snow | drawn clean; the author's ports saw dots from palette writes on a console | everything snows: palette writes (white dots, any entry), palette reads (the colour read), OAM writes (sprite rows lost), tile VRAM reads and writes (black dashes, BG tiles lost, holes in sprites); the backdrop never |
| 5 | XN-110 mouse | counters saturate at +2047/-2048; all six bytes of 0x0C05D010/12/14 read bit 7 detect, bit 6 right, bit 4 left (active-low), bits 3-0 raw gray code | counters wrap; pad bits of 0x010/12/14 are garbage; bit 15 of 0x010 is presence, bits 12-14 the buttons; no counts while the pad scan is armed too | the reference (gray code 00, 01, 11, 10 counts +), except that no counts accumulate while the pad scan is armed too |

The second console ran without a mouse (questions 1-4 only); its answers to
2-4 are the first one's (memory costs exactly, raster capture counts within
a few percent). LoopyMSE-Gaiden follows the consoles' answers since;
`results/emulator` and `results/emulator-console` are runs of the emulator
after the change.

### Run 2

| # | Question | Reference says | Emulator said before | A console says (`results/hardware-3`) |
| --- | --- | --- | --- | --- |
| 6 | The VDP's address decoding: the 0x200 bytes after OAM and after the palette (Lupiton and the Magical Shop write there), A21-A20, bitmap VRAM's A17, unmapped reads | maps nothing after OAM or the palette; ignores A21-A20 (0x0C0xxxxx repeats at 0x0C1-0x0C3xxxxx) and A17 for bitmap VRAM; an unmapped read returns the last value the VDP read or wrote | no mirror but bitmap VRAM's A17; unmapped reads return 0 | **the reference**: nothing after OAM or the palette (writes there do nothing), A21-A20 and A17 ignored, unmapped reads return the last value read or written |
| 7 | Bitmap VRAM accesses during the picture (reads, writes off the picture and on it) | (not said) | drawn clean | **clean** (capture and photographs) |
| 8 | Blend modes 0-7 with screen A, B, both or neither switched on (SCREENPRIO) | modes 6 and 7 invalid, generally black; a switched-off screen not described | a switched-off screen is black: in modes 4 and 5 the screen on top blacks out the other where it has pixels | modes 0-2, 6, 7 as emulated; in modes 4 and 5 a switched-off **top screen is transparent**; in mode 3 the **capture takes screen B** |
| 9 | DRAM refresh: how often it holds up work RAM, and cartridge ROM, and for how long | a refresh request every RTCOR count of the refresh clock (the BIOS sets 122 x phi/2: 244 cycles) | not modelled | a refresh landing in a run of work RAM reads costs **4 cycles**; cartridge ROM is never held up; a work RAM read in its open row 1.25 cycles |
| 10 | The raster signal (RASTER_DMA_CTRL) on PA13: its waveform, and which PA13 code (PACR1 bits 11-10) is IRQ1, DREQ0 or TCLKB | rises at the left edge of each active line (or the top of the picture), falls just past its right edge (or below the picture); the codes are not given | raises IRQ1 whatever the code; PA13 reads nothing | the reference's waveform (per line it rises about 20 HCOUNT steps before the pixels); idle high; **01 IRQ1, 10 TCLKB, 11 DREQ0** (the BIOS's code), 00 a port bit |

LoopyMSE-Gaiden follows these answers since, except TCLKB (no ITU channel
counts it) and refresh in the default timing model (only the console timing
model charges memory costs); `results/emulator-run2` and
`results/emulator-run2-console` are the emulator after the change.

How, run 1:

1. **Frame period.** ITU channel 1 counts CPU cycles (phi/1, free-running);
   the probe polls VCOUNT bit 8 (set through the vertical blank, as the
   BIOS's own vsync does) from on-chip RAM and times 1, 8 and 64 frames,
   counting VCOUNT changes and the cycles spent in the blank. Interrupts stay
   masked for the whole run and `bios_vsync` is never called.
2. **HCOUNT/VCOUNT.** A loop in on-chip RAM samples VCOUNT, HCOUNT and the
   cycle counter as fast as it can for 1.2 frames from four lines before
   the end of the picture, in 240- and in 224-line mode. The trace is
   reduced to: the HCOUNT values that occur, where HCOUNT jumps and wraps,
   where VCOUNT steps relative to HCOUNT, the VCOUNT values and their odd
   steps, the line period, and raw samples around the jump and the blank.
3. **Costs.** loopy-attorney's probes (one instruction 16 or 32 times in a
   loop), copied to on-chip RAM, work RAM or run in place in the cartridge,
   timed at two loop counts so the call overhead cancels. For the BIOS, a
   loop of `jsr` to an `rts; nop` in the BIOS (0x1158 and 0x1652) against
   the same two instructions in on-chip RAM, work RAM and the cartridge.
   BCR, WCR1-3, DCR, PCR, RCR and the refresh registers are logged too.
4. **Raster.** Seven tests, each hammering one kind of access through the
   whole active picture from on-chip RAM, writing the value already there:
   none (control), palette write to bar 1's entry, palette write to unused
   entry 255, palette read, OAM write (parked sprite 127), tile VRAM read,
   tile VRAM write. A BG band and a row of sprites are on, as well as the
   bitmap. The VDP's scanline capture (mode 0, the displayed output, 15bpp)
   takes lines 60, 120, 190 and 211, four frames each, compared with the
   control. If the capture never differs, the answer is "capture did not see
   any": so each test then stays on screen, labelled and still hammering,
   until a button is pressed and released, for a photograph.
5. **Mouse.** Each phase shows its instruction until a mouse button is
   pressed and released, counts down three seconds (the time to start doing
   what it says), then measures for a fixed window: (a) hands off, (b)
   circles, (c) left, right, both held, (d) fast right and left, read every
   frame (calibration) and then once a second (overflow), (e) moving with
   the pad and mouse scans both armed, then with the mouse scan alone.

How, run 2:

6. **Address decoding** (`map.c`). In the vertical blank, a value is
   written through each candidate address and the base read back: changed
   means a mirror (the base is put back either way). Candidates: sprite
   127's second halfword plus 0x200, 0x400 and 0x800; palette entry 255
   plus the same, and plus 0x100000, 0x200000 and 0x300000 (A20, A21);
   BM_SCROLLX[3], the last word of tile VRAM and of bitmap VRAM plus
   0x100000; bitmap VRAM plus 0x20000 (A17). Each candidate is also read
   straight after a palette read of a known value, so a latch shows. Then
   six unmapped addresses are read after a VDP read of one value, of
   another, a VDP write, the same address and a work RAM read.
7. **Bitmap VRAM during the picture** (`raster.c`). Run 1's raster test
   with three more accesses: a bitmap VRAM read and write of a word off the
   picture, and a write of a word bar 1 shows (writing what is there), after
   the control. Photograph each.
8. **Blend modes** (`blend.c`). The BG band moves to screen B (and screen B
   gets a backdrop of its own); the bitmap and the sprites stay on A. For
   each of the eight modes, with both screens on, A alone, B alone and
   neither, the scanline capture takes line 120 (A's bars over B's
   backdrop) and line 190 (B's band over A's backdrop) at six points. The
   picture flashes for about two seconds.
9. **DRAM refresh** (`refresh.c`). A pass is eight reads of one address
   between two reads of the cycle counter; a histogram of 20,000 passes
   shows the usual pass and the ones a refresh landed in, then the starts
   of the slow passes are recorded (their spacing is the refresh period).
   For work RAM, cartridge ROM, and on-chip RAM (the control).
10. **Raster signal** (`rsig.c`). With PA13 as an input port bit, its level
   is sampled with the raster counters at every change, the signal off,
   per frame and per line. Then for each PA13 code, with the signal per
   line, IRQ1 (the only interrupt let through, for one frame), DMA channel
   0 on DREQ0 and ITU2 counting TCLKB are armed for a frame and counted;
   last the BIOS's code with the signal off (the control).

Nothing that has to be read or done runs on a timer: before every step the
probe waits for a button (the mouse's, or the pad's without a mouse) to be
pressed and released.

## Building

In WSL with the Wonderful toolchain (`gcc-sh-elf` 13.1, picolibc) in
`/opt/wonderful` or `~/wonderful`, from the repository's root:

```
wsl -e bash probe/build.sh            # run 2
wsl -e bash probe/build.sh RUN=1      # run 1
```

This makes `probe/LoopyProbe.bin` (big-endian, what LoopyMSE and the Floopy
Drive take; 32 KB of save RAM declared in its header) and
`probe/LoopyProbe.elf`, for the run asked for (each run builds in its own
`obj/runN`). `build.sh clean` cleans.

## Running run 2 on the console

1. Flash `LoopyProbe.bin` to your flash cartridge (on the Floopy Drive this
   erases the cartridge, save RAM included, so download any save you want
   to keep first).
2. The pad or the mouse will do: run 2 has no mouse tests.
3. Turn on, read the title, press and release a button. Before every step
   it waits for a press and release again. The steps:
   - VDP address decoding: about a second, then its results; press.
   - Blend modes: the picture flashes for about two seconds; press.
   - DRAM refresh: about a second; press.
   - Raster tests 1, 8, 9 and 10: photograph each while it says PHOTOGRAPH
     THE SCREEN NOW (the test number is in large letters), then press.
   - Raster signal: about six frames, then a table of counts per PA13 code
     (worth a photograph too); press.
4. At ALL DONE, turn the console off and download the save RAM as for run 1.
   Put it in a new `results/hardware-N/` with the photographs (the first
   console's run 2 is `results/hardware-3`).

A finished log, an erased log and an exception behave as in run 1 (below).

| Phase | What it does | What you do |
| --- | --- | --- |
| 1 | title and instructions | press to start |
| 30 | the VDP's address decoding; results | press |
| 31 | blend modes: 64 captures, about 130 frames; results | press |
| 32 | DRAM refresh; results | press |
| 33 | raster tests 1 (control), 8, 9, 10: 2 + 16 capture frames each, then on show | photograph each, then press |
| 34 | raster signal: three traces, five one-frame function tests; results | press |
| 254 | done | turn off, dump the save |

## Running run 1 on the console

Build it with `RUN=1` first (the consoles ran it as of Nov 16 2026).

1. Flash `LoopyProbe.bin` to your flash cartridge (on the Floopy Drive this
   erases the cartridge, save RAM included, so download any save you want
   to keep first).
2. Plug the XN-110 mouse into the controller port (it replaces the pad).
   Without a mouse the probe still runs, driven by the pad, and logs "no
   mouse".
3. Turn on. The title screen says what the probe does; press and release
   any button to start. Before every step it waits for a press and release
   again, so take your time: the run takes as long as you do (its
   measurements add up to about a minute). The table below lists the steps.
   - After each timing test (phases 2-5) its results stay up until you
     press; they are worth a photograph.
   - Photograph each of the seven raster tests while it says PHOTOGRAPH THE
     SCREEN NOW (the test number is in large letters), then press.
   - Each mouse phase shows what to do. Read it, click, and do it during
     the three-second countdown that follows (start moving, or press and
     hold the button), until the next screen appears. The click that starts
     a phase is separate from any button the phase asks you to hold.
4. At ALL DONE, turn the console off, connect the cartridge to the computer
   and download its save RAM (on the Floopy Drive, the download button; it
   gives the whole save RAM, 128 KB, of which the log is the first 32 KB).
   Put it in `results/hardware/` with your photographs.

A finished log survives a power cycle: the probe then shows LOG COMPLETE
and does nothing else. To erase it and run again, hold a mouse button (or
any pad button) for three seconds on that screen. An unfinished log (power
lost, a hang) is replaced at the next boot, but the new log's header keeps
the phase it had reached. A CPU exception stops the run with a red screen
and records the vector, PC and SR in the header.

### Run 1's phases

The phase number is in SRAM at 0x02000008, what the probe is waiting for
in the step byte at 0x0200000B, and the raster test on screen at 0x02000034
(see *SRAM log*). Frames are vertical blanks (about 60 a second); "press"
is a press and release of any button, and the probe waits for it with no
time limit. A mouse phase, after its press, counts down for exactly 180
vertical blanks (from the one it publishes step 0xA1 at) and then measures
for its window; the counters are emptied as the window opens.

| Phase | What it does | Frames | What you do |
| --- | --- | --- | --- |
| 1 | title and instructions | until the press | press to start |
| 2 | bus registers; frame period: 4 x 1 frame, 2 x 8, 1 x 64; results | about 95, then until the press | hands off, then press |
| 3 | HCOUNT/VCOUNT trace, 240 lines; results | about 10, then until the press | press |
| 4 | the same in 224-line mode (the picture shrinks for a moment) | about 10, then until the press | press |
| 5 | fetch and memory costs; results | about 15, then until the press | press |
| 6 | raster tests 1-7: 2 + 16 capture frames each, then on show | 18 each, then until the press | photograph each test, then press |
| 10 | mouse detection (pad and mouse scan) | 30 | hands off |
| 11 | (a) idle: 0x010/12/14 and 0x050/52 every frame | press, 180, 120 | hands off |
| 12 | (b) circles: the same | press, 180, 120 | move the mouse in circles |
| 13 | (c) left: the same | press, 180, 60 | hold the left button |
| 14 | (c) right | press, 180, 60 | hold the right button |
| 15 | (c) both | press, 180, 60 | hold both buttons |
| 16 | (d) calibration: 0x050/52 every frame | press, 180, 180 | move fast to the right, lift, repeat |
| 17 | (d) overflow: 0x050/52 once a second (5 reads) | press, 180, 300 | keep moving fast to the right |
| 18 | (d) calibration, left | press, 180, 180 | move fast to the left, lift, repeat |
| 19 | (d) overflow, left | press, 180, 300 | keep moving fast to the left |
| 20 | (e) pad and mouse scan both armed: 0x050/52 every frame | press, 180, 180 | move the mouse around steadily |
| 21 | (e) mouse scan alone (the control) | press, 180, 180 | the same |
| 254 | done | | turn off, dump the save |

Without a mouse, phase 10 says so and waits for a pad press, and phases
11-21 are skipped. Phases (a)-(d) arm the mouse scan alone.

The step byte:

| Value | Meaning |
| --- | --- |
| 0x00 | working by itself |
| 0xA0 | waiting for a press, every button up |
| 0xA1 | a mouse phase's countdown (the window opens 180 frames after it is published) |
| 0xA2 | measuring: a mouse phase's window, or a raster test's capture frames |
| 0xA3 | waiting for every button to be let go before it asks for the press (a button still held from a boot or from the phase before) |

A button down when a wait starts does not count: the probe waits for it
to be let go (0xA3) and only then asks for the press (0xA0).

## Running it in the emulator

From the repository's root, with the BIOS files of your own. Run 2:

```
LoopyMSE probe/LoopyProbe.bin --bios BIOS.bin --sound-bios SOUNDBIOS.bin --no-ini --hidden --fast --input.device=mouse --script probe/emulator-script.txt --out probe/results/emulator-run2 --frames 6000
```

It takes about 500 frames; add `--timing.model=console` (and
`--out probe/results/emulator-run2-console`) for question 9's numbers on the
console timing model. Run 1, with a ROM built with `RUN=1`:

```
LoopyMSE probe/LoopyProbe.bin --bios BIOS.bin --sound-bios SOUNDBIOS.bin --no-ini --hidden --fast --input.device=mouse --script probe/emulator-script-run1.txt --out probe/results/emulator --frames 12000
```

The scripts (`emulator-script.txt` for run 2, `emulator-script-run1.txt`,
generated by `gen_emulator_script.py [--run 1]`; edit that and run it
again) wait with `wait-until` on the phase byte, the
raster test byte and the step byte, answers every 0xA0 with `mouse click
left`, acts out every mouse phase from its countdown (0xA1) on (motion of
200 counts every 5 frames, 2400 a second, for the overflow test; held
buttons let go once the next phase shows), takes a `shot` of the title,
each result screen, raster test and mouse phase, dumps the save RAM to
`probe-sram.bin` and ends with `exit 0`; a run that ends any other way
(exit code 3 is a `wait-until` timeout) did not finish. It holds the left
button at boot, so a finished log already in the output folder's
`LoopyProbe.sav` is erased and the probe runs again, and lets go of it at
the title. Run 1 takes about 4,500 frames.

Questions 3 and 9 are about the emulator's *console* timing model, which is
not the default (the default, `stock`, is fast and optimistic). Run 1 a
second time with that model for question 3's numbers:

```
LoopyMSE probe/LoopyProbe.bin ... --timing.model=console --out probe/results/emulator-console --frames 12000
```

## Decoding

```
python probe/decode_probe.py probe/results/emulator-run2/LoopyProbe.sav
python probe/decode_probe.py probe/results/hardware/LoopyProbe.sav -v -o probe/results/hardware/report.txt
```

Standard library only. It tells the runs apart by the log's version and
reports questions 1-5 or 6-10. It finds the log anywhere in the file, in either
16-bit byte order, decodes a partial log as far as it goes (and says where
the run stopped), and ends with one verdict line per finding, for example
"Q1: frame period 267,441.6 cycles (+0 ppm from the reference), 263.00
lines: matches the reference", "Q5: mouse counters SATURATE at
+2047/-2048 (reference)". `-v` also lists every record.

## Results

```
results/
  emulator/           LoopyProbe.sav, probe-sram.bin, the shots (*.png), report.txt
  emulator-console/   the same with --timing.model=console
  hardware/           LoopyProbe.sav (the Floopy Drive's save RAM download),
                      raster-1.jpg .. raster-7.jpg (the raster tests on a
                      Sony Trinitron over composite), report.txt
  hardware-2/         a second console, run with the pad (no mouse tests):
                      LoopyProbe.sav, report.txt
  emulator-run2/      run 2 in the emulator: LoopyProbe.sav, probe-sram.bin,
                      the shots, report.txt
  emulator-run2-console/  the same with --timing.model=console
  hardware-3/         run 2 on a console: LoopyProbe.sav, raster-1.jpg,
                      raster-8.jpg .. raster-10.jpg, report.txt
```

The run-2 console log, like the second console's, ends with an
illegal-instruction exception after ALL DONE (the console switched off
there).

The second console's log also holds an illegal-instruction exception, taken
after the run had finished: the console was switched off while the probe
idled at ALL DONE, and a falling supply can feed the CPU garbage from the
cartridge. The decoder says so when it sees one after a finished run.

Each results folder keeps the raw save (`LoopyProbe.sav`, the measurement
itself), the report made from it (`decode_probe.py -v -o report.txt`) and the
pictures. The photographs are reduced to 2000 pixels across; the camera's
originals are not in the repository. Colours in a photograph are the TV's
and the camera's (test 5's photograph lost most of its red, while the
capture shows the bars unchanged): the capture lines in the report are the
exact colours. The built `LoopyProbe.bin` (run 2) is kept in the repository
too, so the probe can be flashed without building it. The consoles ran run 1
as built on Nov 16 2026 (the date in their reports); a `RUN=1` build today
differs from it only in the emulator's name, on the title screen and in the
header.

## SRAM log

Save RAM at 0x02000000, 32 KB, big-endian, written a byte at a time; each
record's body is written before the count that covers it.

| Offset | Size | Contents |
| --- | --- | --- |
| 0x00 | 4 | "LMPB" |
| 0x04 | 2 | version: the run, 1 or 2 |
| 0x06 | 2 | records written (bumped last) |
| 0x08 | 1 | **current phase** (the table above) |
| 0x09 | 1 | flags: 1 done, 2 mouse present, 4 a finished log was erased on request, 8 an unfinished log was replaced, 0x10 CPU exception |
| 0x0A | 1 | the phase the replaced unfinished log had reached |
| 0x0B | 1 | **step**: what the probe is waiting for (0xA0-0xA3, the table above; 0 working) |
| 0x0C | 2 | WCR3 as the BIOS left it |
| 0x0E | 2 | record capacity |
| 0x10 | 12 | build date |
| 0x1C | 8 | build time |
| 0x24 | 4 | vertical blanks counted, at the last phase change |
| 0x28 | 1 | exception vector (4, 6, 9, 10) |
| 0x2C / 0x30 | 4 / 4 | the exception's PC / SR |
| 0x34 | 1 | **the raster test on screen** (1-10), 0 otherwise |
| 0x40 | 16 each | records: type, sub, seven 16-bit values (`src/probe.h` lists them) |

## Files

- `src/` the probe: `main.c` (the runs), `log.c` (SRAM log), `timing.c`
  (questions 1 and 2), `memcost.c` (3), `raster.c` (4 and 7), `mouse.c`
  (5), `map.c` (6), `blend.c` (8), `refresh.c` (9), `rsig.c` (10),
  `screen.c` (display), `probes.s` (the timing loops), `probe.h` (layout,
  phase numbers, record types)
- `boot/`, `include/`, `tools/` the homebrew template (see NOTICE)
- `Makefile`, `build.sh`
- `decode_probe.py`, `gen_emulator_script.py`, `emulator-script.txt` (run 2),
  `emulator-script-run1.txt`

## NOTICE

LoopyProbe is free software under the GNU General Public License, version 2
or (at your option) any later version. Copyright (C) 2026 Derek Quenneville.

- `boot/`, `include/`, `tools/*.ld` and `tools/fixrom.py` are Kasami's
  [loopy-homebrew-template](https://github.com/kasamikona/loopy-homebrew-template),
  under the zlib licence; its notice is in `LICENSE-loopy-template.txt`.
  Altered: `boot/vectors.c` (no interrupts taken but IRQ1 in the raster
  signal test; exceptions reported into the log), `boot/startup.s` (a
  comment), `boot/header.s` (the header
  text), `include/loopy/vdp.h` (the VDP object is volatile) and
  `tools/loopy.ld` (the on-chip RAM section, libgcc's helpers in work RAM).
- From the author's own Loopy projects (GPL-2.0-or-later): the build set-up
  and script (loopy-computer-fun's Paint); the mouse probe's phase structure,
  its 5x7 font and the video set-up (loopy-maniac's `lp_probe.c` and
  `lp_video.c`); the memory probes and the exception stubs (loopy-attorney's
  `lp_bench_probes.s`, `lp_bench_mem.c`); the ITU1 clock (loopy-shang3's
  `lp_clock.c`); the SRAM log pattern (loopy-umihara's `lp_conlog.c`), and
  keeping a finished log and finding it in a word-swapped dump
  (loopy-prince's `lp_proflog.c` and `proflog.py`).
- The hardware facts it tests come from kasami's *Casio Loopy Hardware
  Megadoc* and the author's annotated BIOS disassembly.
