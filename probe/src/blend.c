// LoopyProbe: how screens A and B are combined (question 8).
// Copyright (C) 2026 Derek Quenneville
// SPDX-License-Identifier: GPL-2.0-or-later
//
// BLEND's low three bits pick how the two screens make the picture: 0 add,
// 1 add and halve, 2 A only, 3 A and B interleaved by half pixels, 4 B over
// A, 5 A over B, 6 and 7 invalid (the reference: generally black). Whether a
// screen switched off in SCREENPRIO (bits 6 and 5) is black, transparent or
// still drawn in each mode is not documented; the emulator draws a switched
// off screen as black, so in modes 4 and 5 the screen on top blacks out
// the other wherever it has pixels.
//
// For this test the BG band moves to screen B (its map entries' bit 11) and
// screen B's backdrop gets a colour of its own; the bitmap (text and bars)
// and the sprites stay on A. In each mode, with both screens on, A alone, B
// alone and neither, the scanline capture (the displayed output) takes line
// 120 (A's bars over B's backdrop) and line 190 (B's band over A's
// backdrop) at six points. Everything is put back afterwards.

#include "probe.h"

#define BACKDROP_B_TEST RGB555(3, 5, 7)

static const uint8_t screens[4] = {
	SCREEN_A_ENABLE | SCREEN_B_ENABLE, SCREEN_A_ENABLE, SCREEN_B_ENABLE, 0,
};
static const uint8_t lines[2] = { 120, 190 };
static const uint8_t xs[6] = { 16, 17, 18, 80, 144, 208 };

void TestBlend(void)
{
	uint16_t blend = VDP.BLEND, prio = VDP.SCREENPRIO, back_b = VDP.BACKDROP_B;
	unsigned mode, s, li, i;

	Title("BLEND MODES");
	Line(2, C_INK, "EIGHT MODES, EACH SCREEN ON AND OFF:");
	Line(3, C_INK, "THE PICTURE FLASHES FOR TWO SECONDS");
	Present();

	WaitVblank();
	ScreenBandOnB(1);
	VDP.BACKDROP_B = BACKDROP_B_TEST;

	for (mode = 0; mode < 8; ++mode)
		for (s = 0; s < 4; ++s)
			for (li = 0; li < 2; ++li) {
				uint16_t px[6];

				WaitVblank();
				VDP.BLEND = (uint16_t) mode;
				VDP.SCREENPRIO = screens[s];
				VDP.CAPTURE_CTRL = CAPTURE_MODE_OUTPUT_15BPP | lines[li];
				VDP.TRIGGER = TRIGGER_CAPTURE;
				WaitVblank();
				for (i = 0; i < 6; ++i)
					px[i] = VDP.CAPTURE_DATA[xs[i]];
				LOG(R_BLEND, (uint8_t) (mode << 4 | s), lines[li], px[0], px[1],
				    px[2], px[3], px[4], px[5]);
			}

	WaitVblank();
	VDP.BLEND = blend;
	VDP.SCREENPRIO = prio;
	VDP.BACKDROP_B = back_b;
	ScreenBandOnB(0);
	Line(4, C_INK, "64 CAPTURES LOGGED");
	Present();
}
