#include "expansion/magicalshop/magicalshop.h"

#include <core/memory.h>
#include <core/sh2/sh2.h>
#include <core/timing.h>
#include <log/log.h>
#include <video/video.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Expansion::MagicalShop
{

namespace
{

constexpr uint16_t PA9 = 1 << 9;
constexpr uint16_t PA10 = 1 << 10;
constexpr uint16_t PB12 = 1 << 12;
constexpr uint16_t PB14 = 1 << 14;
constexpr uint16_t PB15 = 1 << 15;

// Where the picture goes: 0x09000200 in work RAM
constexpr uint32_t BUFFER_OFFSET = 0x200;

// The frontend's settings: they outlast a reboot and are not in savestates
bool attached = false;
std::vector<uint8_t> frame;		// the capture, 16-bit words in the bus's byte order
std::vector<uint16_t> picture;	// what the TV shows, as the display buffer holds it
std::vector<uint16_t> no_signal;

// The machine's state
struct MachineState
{
	uint8_t request;	   // PB12 as last driven
	uint8_t error;		   // PB14: the last capture failed
	uint8_t switched;	   // PA10: the console shows the video input
	uint8_t sound;		   // PA9: the input's sound goes to the TV
	uint32_t input_clock;  // frames the console has shown or played the input (a video's position)
};
MachineState state;

void apply_switch()
{
	if (!attached || !state.switched)
	{
		Video::set_video_input(nullptr);
		return;
	}
	if (picture.empty())
	{
		if (no_signal.empty()) no_signal.assign(Video::DISPLAY_WIDTH * Video::DISPLAY_HEIGHT, 0x8000);
		Video::set_video_input(no_signal.data());
		return;
	}
	Video::set_video_input(picture.data());
}

// a / b rounded to the nearest integer, for either sign
int64_t div_round(int64_t a, int64_t b)
{
	return a >= 0 ? (a + b / 2) / b : -((-a + b / 2) / b);
}

// The capture chip's pixel, made so that the Magical Shop's program decodes
// it back to the colour. It decodes, on the 0-31 scale of the console's
// colours: R = Y/2 + 1.8372 (R-Y), B = Y/2 + 1.8393 (B-Y) and
// G = Y/2 - 0.9371 (R-Y) - 0.3494 (B-Y), with R-Y and B-Y centred on 16 (its
// tables at ROM 0x19D94-0x19E93). Solved for Y, that is 0.30004 R +
// 0.58823 G + 0.11174 B (the BT.601 weights). Integers only, so every host
// computes the same words.
uint16_t encode(int r, int g, int b)
{
	// Y with 16 fraction bits, 0-255 (weights sum to 65536)
	int64_t y = (int64_t)r * 19663 + (int64_t)g * 38550 + (int64_t)b * 7323;
	// Y field: 2 x Y on the 0-31 scale
	int64_t y_field = std::clamp<int64_t>(div_round(y * 62, 255 * 65536LL), 0, 63);
	// R-Y and B-Y on the 0-31 scale, over the decoder's gains
	int64_t v = 16 + div_round(((int64_t)r * 65536 - y) * 31 * 10000, 255 * 65536LL * 18372);
	int64_t u = 16 + div_round(((int64_t)b * 65536 - y) * 31 * 10000, 255 * 65536LL * 18393);
	v = std::clamp<int64_t>(v, 0, 31);
	u = std::clamp<int64_t>(u, 0, 31);
	return (uint16_t)(y_field << 10 | v << 5 | u);
}

void capture(bool bus_request)
{
	if (frame.empty())
	{
		state.error = 1;
		Log::warn("[Magical Shop] asked to capture with no picture on its video input");
		return;
	}
	if (!bus_request)
	{
		state.error = 1;
		Log::warn("[Magical Shop] asked to capture without /BREQ and /BACK enabled: it cannot write the picture");
		return;
	}
	Memory::write_ram(BUFFER_OFFSET, frame.data(), frame.size());
	// The CPU is off the bus while the chip writes: one frame (not measured)
	SH2::stall((int)std::lround(Timing::F_CPU / Video::get_frame_rate()));
	state.error = 0;
	Log::info("[Magical Shop] captured the picture into work RAM at 0x09000200");
}

}  // namespace

void set_attached(bool on)
{
	attached = on;
	apply_switch();
}

bool is_attached()
{
	return attached;
}

void set_input(const uint8_t* rgb)
{
	if (!rgb)
	{
		frame.clear();
		picture.clear();
		apply_switch();
		return;
	}
	frame.resize(WIDTH * HEIGHT * 2);
	picture.assign(Video::DISPLAY_WIDTH * Video::DISPLAY_HEIGHT, 0x8000);
	for (int y = 0; y < HEIGHT; y++)
	{
		for (int x = 0; x < WIDTH; x++)
		{
			const uint8_t* p = rgb + (y * WIDTH + x) * 3;
			uint16_t word = encode(p[0], p[1], p[2]);
			frame[(y * WIDTH + x) * 2] = word >> 8;
			frame[(y * WIDTH + x) * 2 + 1] = word & 0xFF;
			int r = (p[0] * 31 + 127) / 255, g = (p[1] * 31 + 127) / 255, b = (p[2] * 31 + 127) / 255;
			picture[y * Video::DISPLAY_WIDTH + x] = (uint16_t)(0x8000 | r << 10 | g << 5 | b);
		}
	}
	apply_switch();
}

bool has_input()
{
	return !frame.empty();
}

void reset()
{
	state = {};
	apply_switch();
}

void end_frame()
{
	if (attached && (state.switched || state.sound)) state.input_clock++;
}

bool input_heard()
{
	return attached && state.sound;
}

uint32_t input_clock()
{
	return state.input_clock;
}

void restart_input_clock()
{
	state.input_clock = 0;
}

void save_state(State::Writer& w)
{
	w.section("magicalshop");
	w.put(state);
}

void load_state(State::Reader& r)
{
	r.section("magicalshop");
	r.get(state);
	apply_switch();
}

void port_outputs(uint16_t port_a, uint16_t port_b, bool bus_request)
{
	if (!attached) return;
	uint8_t switched = (port_a & PA10) ? 1 : 0;
	if (switched != state.switched)
	{
		state.switched = switched;
		apply_switch();
		Log::debug("[Magical Shop] video output: %s", switched ? "video input" : "Loopy");
	}
	uint8_t sound = (port_a & PA9) ? 1 : 0;
	if (sound != state.sound)
	{
		state.sound = sound;
		Log::debug("[Magical Shop] video input's sound %s", sound ? "on" : "off");
	}
	uint8_t request = (port_b & PB12) ? 1 : 0;
	if (request && !state.request) capture(bus_request);
	state.request = request;
}

uint16_t port_a_inputs()
{
	// PA8: it drives the detect line high itself
	return PORT_A_MASK;
}

uint16_t port_b_inputs()
{
	uint16_t value = 0;
	if (state.error) value |= PB14;
	if (frame.empty()) value |= PB15;
	return value;
}

}  // namespace Expansion::MagicalShop
