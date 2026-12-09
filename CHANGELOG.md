# Changelog

## LoopyMSE-Gaiden 0.5.3-gaiden.1

Based on LoopyMSE 0.5.3.

### Mouse
- XN-110 mouse emulation, modelled on measurements of a real Loopy and
  mouse (LoopyProbe): signed 12-bit counters that saturate and only count
  under mouse-only scan, active-low buttons, and the mouse's raw pins in
  every controller byte (detect, buttons and the encoders' gray code, which
  changes only with motion). Every commercial mouse game detects it.
  (LoopyMSE pull request #9.)
- `input.device=auto` plugs the mouse in for the known mouse games.
- Autodrive: a cooperating homebrew cartridge can steer the mouse.

### Magical Shop
- The Magical Shop (XK-700) video capture accessory, worked out from its
  program: a picture or video file plays into its video input
  (`--video-in FILE`, `magical_shop.input`; videos through ffmpeg). When the
  program switches the TV to the input, it is shown; a capture writes the
  frame on screen into work RAM as the accessory does (256 x 224, Y with R-Y
  and B-Y), and the program turns it into stickers. A video advances one frame
  per emulated frame while it is seen or heard, so runs and savestates repeat
  exactly, and its sound is mixed in (and recorded) while the program passes
  it to the TV (PA9).
- The Magical Shop's own ROM, whose header is blank, is recognised and gets
  the accessory attached; any game gets it when a picture is given
  (`magical_shop.attach`). `video-in FILE` changes the input from a script.

### Automation
- A frame-exact command language for scripts (`--script`) and a live control
  channel on stdin (`--control`). It covers pad and mouse input, waits on
  frames, memory, serial text and register writes, asserts, screenshots,
  dumps, savestates, reboot, speed and exit.
- Runs that need no screen: a hidden or minimised window that never takes
  the focus, unlimited speed, scheduled screenshots, a frame limit, and
  defined exit codes.
- Savestates: script and control commands, `--load-state`, and F5-F8 slots
  (Shift to save).
- Recording of video and sound in emulated time (`--record`, `record.*`).

### Development tools
- Serial port logs, write watches, an I/O register trace, raster warnings,
  and a strict mode for unimplemented hardware.
- Video memory dumps (F9, or `dump vdp DIR`): raw VRAM, OAM and palette,
  tile sheets, the palette, the OAM decoded, every VDP register, and the
  last frame of every layer as pictures.
- A CPU profile per program address, and a console timing model built from
  hardware measurements (`timing.model=console`); BIOS code runs at on-chip
  speed in it, as LoopyProbe measured.

### Settings
- One namespace for the ini file and the command line: every
  `section.key` can be given as `--section.key=value`. `--help-config`
  lists them all. The ini file layout changed (see `assets/loopymse.ini`).
- Its own settings folder on macOS and Linux
  (`~/Library/Application Support/LoopyMSE/LoopyMSE-Gaiden/`,
  `~/.local/share/LoopyMSE/LoopyMSE-Gaiden/`), its own Mac app
  (`LoopyMSE-Gaiden.app`, bundle ID `land.loopy.LoopyMSE-Gaiden`), so it can be
  installed beside LoopyMSE without either touching the other's settings.
  BIOS files in LoopyMSE's settings folder are found too.
- Boost is no longer needed to build.

### Accuracy
- 16-bit and byte reads of the ITU counters and general registers.
- The bus state controller registers (WCR1-3 and others) read back.
- Serial frames take their full length (start, data, parity and stop bits,
  so MIDI no longer runs 25 % fast); TEND and the TXI/TEI interrupts.
- An interrupt held back by the CPU's mask is taken once the mask is
  lowered.
- Synchronized ITU channels (TSNC): a counter write presets all of them, and
  a channel set to synchronous clear restarts with its partners, as the BIOS's
  print setup has ITU4 do with ITU3. TFCR reads back, and only its PWM and
  buffer modes are reported as unimplemented.
- The DMA transfer-end interrupt; the 16-bit halves of the DMA address
  registers and 32-bit writes of the count and control registers.
- Unimplemented register accesses and modes are reported (and counted for
  strict mode) instead of asserting.

### Hardware documentation (kasami's megadoc, the BIOS disassembly)
- Raster timing as measured on NTSC consoles: a line is 1365 VDP cycles,
  a frame 263 lines and 267,830 CPU cycles (the mean of LoopyProbe's
  measurements on two consoles, 267,892 and 267,767: 0.12-0.17% more than
  the nominal clocks give), 59.74 frames a second (it was 60.06). The line is drawn and VCOUNT counts up as the active pixels end,
  so register writes in the blanking land on the next line; HCOUNT reads the
  real counter (0-0x101, then 0x1AC-0x1FF); IRQ0 fires at HCMP (and VCMP).
- IRQ2 when a scanline capture or an ADC conversion is done; ITU compare
  match A requests DMA (one unit each), as the BIOS's printing expects.
- Tiles and objects larger than 8x8 wrap their characters within a row of
  8, as the VDP does.
- Cartridge wiring: the detect line follows PB1 on boards wired that way
  (Lupiton no Wonder Palette: the "Magical Shop unlock"), and each board's
  port B pull-ups; `cart.det_wiring` overrides it for homebrew.
- Registers that read back what was written instead of being reported:
  expansion timing, printer motor and head control (with their keys and the
  printer enable), controller output, the ADC channel, PFC pin functions,
  CASCR, VDP interrupt and capture control, BM_MEM_CTRL, sync calibration.
- Blend modes 2, 3, 6 and 7; BM_CTRL aliases; capture mode 0.
- Stores to ROM are ignored. Printing without a cassette or in an invalid
  mode returns 2; mode 4 no longer hangs.

### LoopyProbe
- `probe/`: a homebrew ROM that measures, on a console, the points where
  the documentation and the emulator disagree (frame period, raster
  counters, memory costs, raster artifacts, the mouse), logs them to SRAM
  and decodes them into a report. The results of two consoles (with
  photographs of the first) and of the emulator are included.
- From the consoles' results: the frame length (see above), BIOS
  fetches at on-chip speed in the console timing model, the mouse's pins
  and saturating counters (see Mouse), and raster artifacts: palette, OAM
  and tile VRAM accesses while a line is drawn disturb the picture as they
  do on a console (`video.raster_artifacts`, on by default).
- A second run (questions 6-10, `RUN=2`, the default build) and its results
  from a console. From them:
  - The VDP ignores A21-A20: 0x0C0xxxxx repeats at 0x0C1xxxxx-0x0C3xxxxx.
    A read of an address it does not decode returns its data latch, the last
    16-bit value read or written in its space, instead of 0; writes there
    (past the end of OAM or the palette, as Lupiton and the Magical Shop make)
    do nothing.
  - Blend modes 4 and 5 show the other screen where the top one is switched
    off (it was drawn black); in mode 3 the scanline capture takes screen B.
  - The raster signal (RASTER_DMA_CTRL) does what PACR1 makes of the PA13 pin:
    IRQ1 (code 01), DREQ0 (11, the BIOS's setting, so it requests DMA rather
    than an interrupt), TCLKB (10, not emulated), or a port bit (00) that
    reads the signal's level (high from just before each line's pixels, or
    through the picture). It raised IRQ1 whatever the code.
  - Console timing model: a DRAM refresh every RTCOR counts of its clock (244
    cycles as the BIOS sets it) holds work RAM up for 4 cycles while the CPU
    works in it; cartridge ROM is not held up.
  - Bitmap VRAM reads and writes during the picture disturb nothing (as
    emulated).

### Fixes
- The save file keeps the ROM's whole name: a ROM called
  `Game (v1.0).bin` used to save to `Game (v1.sav`. Only a short suffix
  that starts with a letter counts as the extension, so a ROM without one
  (`Game (v1.0)`) also keeps its name; savestate slots are named the same
  way.
- The save file is only rewritten when it has changed.
- An unmapped memory access is logged once per instruction, so a loop that
  clears past the end of a memory (Lupiton's OAM clear) logs one line instead
  of hundreds.
- An empty value in the ini file no longer discards the whole file.

### Builds
- The Windows build is made with MSYS2's UCRT64 environment instead of the
  deprecated MINGW64. It uses the Universal C Runtime, part of Windows 10
  and 11; older Windows needs Microsoft's Universal C Runtime update.
