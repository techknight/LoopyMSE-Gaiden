// LoopyProbe: the VDP's address decoding (question 6).
// Copyright (C) 2026 Derek Quenneville
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The reference says the VDP ignores A21-A20 (0x0C0xxxxx repeats at
// 0x0C1xxxxx-0x0C3xxxxx) and A17 for bitmap VRAM (repeated at 0x0C020000),
// that writes to an address it does not decode do nothing, and that a read
// there returns the last value the VDP read or wrote (its data latch).
// Retail games write past the end of OAM (Lupiton clears 0x0C050000-0x3FF,
// twice OAM's 0x200 bytes) and of the palette (the Magical Shop writes
// 0x0C051200); the reference maps nothing there. The emulator mirrors none
// of this and reads 0 wherever nothing is mapped.
//
// Mirror tests: a value is written through the candidate address and the
// base address is read back; if it changed, the candidate is a mirror (the
// base is put back either way). Each read of a candidate comes straight
// after a read of a palette entry with a known value (LATCH_A), so a latch
// shows as that value. All of it happens in the vertical blank, where VDP
// accesses cannot disturb the picture or be disturbed by it.
//
// Latch tests: reads of addresses the reference maps nothing at, each after
// a different access: a VDP read of LATCH_A, one of LATCH_B, a VDP write, the
// same unmapped address, and a work RAM read.

#include "probe.h"

#define VDP_BASE 0x0C000000u
#define AT(a) ((volatile uint16_t *) (uintptr_t) (a))

#define REF_A (&VDP.PALETTE[C_GREY])        // LATCH_A
#define REF_B (&VDP.PALETTE[C_RED])         // LATCH_B
#define REF_W (&VDP.PALETTE[C_OFFSCREEN])   // written with its own value

struct Mirror {
	uint32_t base, candidate;
	uint16_t value;                         // written through the candidate
};

// Bases: sprite 127's second halfword (parked below the picture), palette
// entry 255 (nothing on screen uses it), BM_SCROLLX[3] (bitmap 3 is off),
// the last word of bitmap VRAM and of tile VRAM (off the picture).
#define OAM_W   0x0C0501FEu
#define PAL_W   0x0C0511FEu
#define BMSX3   0x0C059006u
#define BMV_W   0x0C01FFFEu
#define TILE_W  0x0C04FFFEu

static const struct Mirror mirrors[] = {
	{ OAM_W, OAM_W + 0x200, 0x0203 },
	{ OAM_W, OAM_W + 0x400, 0x0205 },
	{ OAM_W, OAM_W + 0x800, 0x0207 },
	{ PAL_W, PAL_W + 0x200, 0x1234 },
	{ PAL_W, PAL_W + 0x400, 0x2345 },
	{ PAL_W, PAL_W + 0x800, 0x3456 },
	{ PAL_W, PAL_W + 0x100000, 0x4567 },
	{ PAL_W, PAL_W + 0x200000, 0x5678 },
	{ PAL_W, PAL_W + 0x300000, 0x6789 },
	{ BMSX3, BMSX3 + 0x100000, 0x0123 },
	{ BMV_W, BMV_W + 0x20000, 0xA55A },
	{ BMV_W, BMV_W + 0x100000, 0x5AA5 },
	{ TILE_W, TILE_W + 0x100000, 0x1357 },
};
#define MIRRORS (sizeof mirrors / sizeof mirrors[0])

// Addresses the reference maps nothing at (all inside the VDP's 0x0C05xxxx
// register block or right after one of its memories)
static const uint32_t unmapped[] = {
	0x0C050200u,    // after OAM
	0x0C051200u,    // after the palette
	0x0C052200u,    // after the capture buffer
	0x0C054000u,    // between the capture buffer and the registers
	0x0C05B00Cu,    // after CAPTURE_CTRL
	0x0C05C006u,    // after the IRQ0 registers
};
#define UNMAPPED (sizeof unmapped / sizeof unmapped[0])

static volatile uint16_t dram_word = 0x2468;

void TestMap(void)
{
	unsigned i, mirrored = 0, latched = 0;

	Title("VDP ADDRESS DECODING");
	Line(2, C_INK, "MIRRORS AND UNMAPPED READS");
	Present();

	for (i = 0; i < MIRRORS; ++i) {
		const struct Mirror *m = &mirrors[i];
		volatile uint16_t *base = AT(m->base), *cand = AT(m->candidate);
		uint16_t before, after, readable, ref, r1, r2;

		WaitVblank();
		before = *base;
		// Readable at all? (written to the base itself)
		*base = m->value;
		readable = *base;
		*base = before;
		// The candidate read, after a known VDP read
		ref = *REF_A;
		r1 = *cand;
		// The write through the candidate, then the base
		*cand = m->value;
		(void) *REF_A;
		after = *base;
		(void) *REF_A;
		r2 = *cand;
		*base = before;
		if (after == m->value && before != m->value)
			++mirrored;
		LOG(R_MAP, (uint8_t) (i + 1), HI16(m->candidate), LO16(m->candidate),
		    before, m->value, after, r1, r2);
		LOG(R_MAPCTL, (uint8_t) (i + 1), readable, ref, HI16(m->base),
		    LO16(m->base));
	}

	for (i = 0; i < UNMAPPED; ++i) {
		volatile uint16_t *u = AT(unmapped[i]);
		uint16_t a, b, w, again, dram, own;

		WaitVblank();
		(void) *REF_A;
		a = *u;
		(void) *REF_B;
		b = *u;
		own = *REF_W;
		*REF_W = own;
		w = *u;
		again = *u;
		(void) dram_word;
		dram = *u;
		if (a == LATCH_A && b == LATCH_B)
			++latched;
		LOG(R_LATCH, (uint8_t) (i + 1), HI16(unmapped[i]), LO16(unmapped[i]),
		    a, b, w, again, dram);
	}

	Line(4, C_INK, "%u OF %u CANDIDATES ARE MIRRORS", mirrored,
	     (unsigned) MIRRORS);
	Line(5, C_INK, "%u OF %u UNMAPPED READS GAVE THE LATCH", latched,
	     (unsigned) UNMAPPED);
	Present();
}
