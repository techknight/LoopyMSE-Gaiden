#pragma once
#include <cstdint>

#include "core/state.h"

// The Magical Shop (XK-700): a cartridge with a pass-through slot that
// digitises a still from its composite video input. The Magical Shop's own
// program and Lupiton no Wonder Palette (in its slot) use it. Everything here
// comes from what those two programs do with it:
//
// - It drives PA8 high (the cartridge detect line, which it does not pass
//   through), so a program in its slot that drives its own DET low still sees
//   PA8 high.
// - Port B: PB12 (output) asks for a capture; PB14 (input) is high when the
//   capture failed; PB15 (input) is high while there is no picture to take,
//   and the programs wait for it to be low before asking. PB13 (input) is a
//   busy line that only unused code in the Magical Shop's program waits on.
// - With PA8 and PA7 switched to /BREQ and /BACK (PACR1 bit 0, PACR2 bit 14),
//   it takes the bus and writes the picture into work RAM at 0x09000200:
//   256 x 224 pixels of 16 bits, rows 512 bytes apart, each pixel Y (bits
//   15-10), R-Y (bits 9-5) and B-Y (bits 4-0), the colour differences centred
//   on 16. The CPU waits while it writes, so the programs read the result on
//   PB14 straight after the request.
// - PA10 (not on the cartridge connector) switches the console's video output
//   to the cartridge's video input, which shows the picture live.
//
// Not measured on hardware: how long the CPU waits (one frame is assumed),
// and where in the input frame the 256 x 224 pixels are taken from (all of
// it, here).
namespace Expansion::MagicalShop
{

constexpr int WIDTH = 256;
constexpr int HEIGHT = 224;

// Whether the accessory is plugged in. A setting of the frontend: it outlasts
// a reboot.
void set_attached(bool attached);
bool is_attached();

// The picture on the video input, WIDTH x HEIGHT pixels of 8-bit R, G, B
// (nullptr: no signal). Kept until replaced, like the attachment.
void set_input(const uint8_t* rgb);
bool has_input();

// Power-on: the pins go back to their idle state.
void reset();
void save_state(State::Writer& w);
void load_state(State::Reader& r);

// For the PFC. The levels of the port A and B pins the CPU drives (each bit:
// the pin is an output and is high), and whether PA8/PA7 are /BREQ and /BACK.
void port_outputs(uint16_t port_a, uint16_t port_b, bool bus_request);
// The inputs it drives: PA8 and PB13-PB15 (mask and levels).
constexpr uint16_t PORT_A_MASK = 1 << 8;
constexpr uint16_t PORT_B_MASK = 0xE000;
uint16_t port_a_inputs();
uint16_t port_b_inputs();

}  // namespace Expansion::MagicalShop
