# LoopyMSE-Gaiden

## Prerequisites

LoopyMSE requires a Loopy BIOS and, for sound emulation, the Loopy sound BIOS is required. It expects the files to be named bios.bin and soundbios.bin, and looks for them:

- Next to the game you're launching
- In its settings folder: `~/Library/Application Support/LoopyMSE/LoopyMSE-Gaiden/` on MacOS, `~/.local/share/LoopyMSE/LoopyMSE-Gaiden/` on Linux
- In LoopyMSE's settings folder beside it (`.../LoopyMSE/LoopyMSE/`), so BIOS files set up for LoopyMSE serve both
- Where the .app or .exe lives

Or you can provide a different name or an absolute path in your `loopymse.ini` configuration or on the command line.

## Configuration

Find the configuration `loopymse.ini` either:

- Next to the .exe on Windows
- In `~/Library/Application Support/LoopyMSE/LoopyMSE-Gaiden/` on MacOS, `~/.local/share/LoopyMSE/LoopyMSE-Gaiden/` on Linux (after first run)

These folders, the Mac app (`LoopyMSE-Gaiden.app`) and its bundle ID are Gaiden's own, so it can be installed beside LoopyMSE without either changing the other's settings.

You can use the settings here to change your keyboard or controller bindings as well as certain options.
Any setting can also be given on the command line as `--section.key=value`, which wins over the file;
`LoopyMSE --help-config` lists every setting with its current value, and `--no-ini` ignores the file.

## Running

You can run LoopyMSE several ways:

- Opening the .exe or .app. If the BIOS can be found, you'll get an empty window, into which you can drag a Loopy ROM to play. If nothing happens, it may have failed to find the BIOS.
- Dragging a Loopy ROM onto the .exe or .app. You can pin the app to your Dock / Taskbar.
- On MacOS, the .loopy file extension will be associated with LoopyMSE and you can open Loopy ROMs in LoopyMSE by renaming them .loopy and simply opening them.
- On Windows, you can associate the .loopy file extension with LoopyMSE.
- It can be launched via the command line. On MacOS and Linux, you can get logging this way.

Launching via commandline:
- On MacOS, the binary is in `LoopyMSE-Gaiden.app/Contents/MacOS/LoopyMSE-Gaiden`; elsewhere it is `LoopyMSE`.
- Use `LoopyMSE --help` for information on commandline parameters.
- For scripted, unattended or remote-controlled runs, see `docs/automation.md` in the source repository.

## Playing Loopy My Seal Emulator

You can use the keyboard or a gamepad / controller to emulate controller input.

The Loopy Mouse is also emulated. With `[input] device=auto` (the default), the mouse is plugged in at startup for the games known to use it: Pasocom Collection, Loopy Town no Oheya ga Hoshii!, Little Romance, Lupiton no Wonder Palette and Chakrakun no Omajinai Paradise. Use `device=mouse` or `device=pad` to choose yourself. At any time F2 plugs in the mouse and F1 the gamepad; as on real hardware, the gamepad is disconnected while the mouse is plugged in. Click the window to capture your mouse and start playing, and press F2 again to release it. Games that only check for the mouse at startup may need a reboot (F12) after plugging it in.

The Magical Shop, the accessory that captures stills from a VCR or camera for stickers, is emulated with a picture or video file standing in for the VCR: start the Magical Shop's ROM with `--video-in photo.jpg` (PNG, JPG or BMP) or `--video-in clip.mp4` (any video ffmpeg can read; ffmpeg must be installed), or set `[magical_shop] input` in `loopymse.ini`. When it switches to the TV you see the picture, and taking a picture captures it. A video plays while it is on screen (or its sound is on) and waits otherwise, starting from its beginning when the Loopy is switched on, and loops; you hear its sound as the Magical Shop's sound setting says (TV+BGM, BGM or TV). The Magical Shop has no mouse support: use the controller or keyboard with it. Lupiton no Wonder Palette, which imports pictures from the Magical Shop, gets the accessory attached whenever an input is given. Without one, the Magical Shop reports that it finds no video signal.

Default controls (remap in `loopymse.ini`):

| Loopy | Keyboard |
| ----- | -------- |
| A     | Z        |
| B     | X        |
| C     | C        |
| D     | V        |
| L     | Q        |
| R     | W        |
| Start | Enter    |

Additionally, these special functions are available.

| Function        | Key          |
| --------------- | ------------ |
| Plug in gamepad | F1           |
| Plug in mouse   | F2           |
| Capture mouse   | Click window |
| Release mouse   | F2           |
| Load state 1-4  | F5-F8        |
| Save state 1-4  | Shift+F5-F8  |
| Dump video memory | F9         |
| Screenshot      | F10          |
| Fullscreen      | F11          |
| Reboot          | F12          |
| Exit            | Esc          |

Screenshots are saved in the same directory as the loaded ROM (or in `[paths] screenshots` / `output` when set). By default, both raw unscaled and aspect ratio corrected images are exported.

F9 writes a folder `loopymse_vdp_<date>_<time>_<n>` in the same place, holding the video chip's memory and pictures of it:

| File | Contents |
| --- | --- |
| `tiles.bin`, `bitmap.bin`, `oam.bin`, `palette.bin` | Tile VRAM (64 KB), bitmap VRAM (128 KB), OAM (512 bytes) and the palette (512 bytes), raw, in the console's byte order |
| `tiles-4bpp.png`, `tiles-8bpp.png` | All of tile VRAM as 8x8 characters, 32 across: 4bpp in shades of grey (the palette is chosen where a character is used), 8bpp in the palette's colours; colour 0 is transparent. The tile maps come first and look like noise |
| `palette.png` | The 256 palette entries as 16 x 16 swatches |
| `oam.txt` | Each of the 128 sprites decoded: position, size, character, its place in the tile sheet, palette, flips |
| `registers.txt` | Every VDP register (layer control, scrolls, bitmap windows, palettes, blending, backdrops...) with its address and value, named as in kasami's homebrew template |
| `layer-bitmap0.png` ... `layer-bitmap3.png`, `layer-bg0.png`, `layer-bg1.png`, `layer-obj0.png`, `layer-obj1.png` | The last frame as each layer drew it, transparent where it drew nothing |
| `screen-a.png`, `screen-b.png`, `display.png` | The two screens the layers are combined into, and the final picture |

The game's save (SRAM) is kept in `<rom name>.sav` beside the ROM, or in `[paths] output`, or in the file named by `[cart] sram`. It is written whenever it changes, checked once a second, and when the emulator closes.

## Printing

LoopyMSE has basic printer emulation for the most common types of seals. When a game tries to print a supported type, it will be saved as an image.
The location and file name of the saved image are similar to screenshots, but prefixed with `print_`.
On supported systems, the image is automatically opened with the associated application after printing.

If an image file can't be created, LoopyMSE reports a general printing failure to the game, and the game should handle it appropriately.
A general failure is also reported if a game tries to print an unsupported seal type.
Printing is implemented at a high level by interpreting data sent to the BIOS, so the supported types depend on currently understood data formats.

## MacOS Security

LoopyMSE-Gaiden is not signed or notarized, so you will only be able to run it if you "Allow Applications From App Store & Known Developers" in System Preferences > Privacy & Security.

If the system says "'LoopyMSE-Gaiden' is damaged and can't be opened. You should move it to Trash." it's being flagged as an untrusted, un-signed download. To override this you must clear the quarantine by running `xattr -rd com.apple.quarantine LoopyMSE-Gaiden.app`.

If the system says "Apple could not verify 'LoopyMSE-Gaiden.app' is free of malware that may harm your Mac or compromise your privacy.", click "Done", open System Preferences > Privacy & Security and click "Open Anyway" and then "Open Anyway" again.

**Please, only do the above steps if you know what you are doing, and you trust this executable.**

## Wanwan Expansion Audio

Currently, to emulate expansion PCM audio on Wanwan Aijou Monogatari, place numbered .wav files in a `pcm/` directory next to the Wanwan ROM.