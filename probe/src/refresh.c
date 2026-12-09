// LoopyProbe: DRAM refresh (question 9).
// Copyright (C) 2026 Derek Quenneville
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Both consoles ran work RAM accesses about 2% slower than the access
// timings explain, and the bus controller's refresh registers (RTCSR, RTCOR,
// RCR, logged in run 1) say a CAS-before-RAS refresh runs regularly. This
// measures it: a pass is eight reads of one address between two reads of
// the cycle counter (probes.s, pb_refresh_hist, run from on-chip RAM), and a
// histogram of 20,000 passes shows the usual pass and the slower ones a
// refresh landed in. Then the start of each slow pass is recorded
// (pb_refresh_times), whose spacing is the refresh period. The same for
// cartridge ROM (does a refresh hold up other external accesses too?) and
// for on-chip RAM (the control: nothing external, nothing to wait for).

#include <string.h>

#include "probe.h"

#define FUNC_DECL(n) extern const char pb_##n[], pb_##n##_end[]
FUNC_DECL(refresh_hist);
FUNC_DECL(refresh_times);

typedef void (*HistFn)(volatile void *target, uint32_t passes, uint16_t *hist,
                       volatile uint16_t *tcnt);
typedef uint32_t (*TimesFn)(volatile void *target, uint32_t passes,
                            uint16_t *buf, volatile uint16_t *tcnt);

#define PASSES 20000u
#define TIMES 48u

static uint16_t hist[64];
static uint16_t times[2 + TIMES];
static volatile uint16_t dram_word = 0x1357;

struct Target {
	const char *name;
	volatile void *addr;
};

static void *Place(const char *s, const char *e)
{
	memcpy(ONCHIP_FREE, s, (size_t) (e - s));
	return ONCHIP_FREE;
}

static void Measure(uint8_t id, const struct Target *t)
{
	HistFn h = (HistFn) Place(pb_refresh_hist, pb_refresh_hist_end);
	TimesFn tm;
	unsigned i, usual = 0, best = 0, n = 0, slower = 0;
	uint16_t pairs[6];
	uint32_t slow;

	memset(hist, 0, sizeof hist);
	WaitVblank();
	h(t->addr, PASSES, hist, &ITU_TCNT1);
	++vblanks;              // passes 20,000 x ~40 cycles: about 3 frames
	for (i = 0; i < 64; ++i)
		if (hist[i] > best) {
			best = hist[i];
			usual = i;
		}
	// The histogram, three bins a record
	for (i = 0; i < 64; ++i) {
		if (!hist[i])
			continue;
		if (i > usual)
			slower += hist[i];
		pairs[n * 2] = (uint16_t) i;
		pairs[n * 2 + 1] = hist[i];
		if (++n == 3) {
			LOG(R_REFRESH_HIST, id, pairs[0], pairs[1], pairs[2], pairs[3],
			    pairs[4], pairs[5], (uint16_t) PASSES);
			n = 0;
		}
	}
	if (n) {
		for (i = n * 2; i < 6; ++i)
			pairs[i] = 0xFFFF;
		LOG(R_REFRESH_HIST, id, pairs[0], pairs[1], pairs[2], pairs[3], pairs[4],
		    pairs[5], (uint16_t) PASSES);
	}

	// When the slow passes start
	tm = (TimesFn) Place(pb_refresh_times, pb_refresh_times_end);
	memset(times, 0, sizeof times);
	times[0] = (uint16_t) usual;
	times[1] = TIMES;
	WaitVblank();
	slow = tm(t->addr, PASSES, times, &ITU_TCNT1);
	++vblanks;
	for (i = 0; i < TIMES; i += 6)
		LOG(R_REFRESH_TIMES, id, (uint16_t) (i / 6), times[2 + i], times[3 + i],
		    times[4 + i], times[5 + i], times[6 + i], times[7 + i]);
	LOG(R_REFRESH_SUM, id, (uint16_t) usual, (uint16_t) (slow > 0xFFFF ? 0xFFFF : slow),
	    (uint16_t) PASSES, (uint16_t) usual, HI16(t->addr), LO16(t->addr));

	Line(2 + id, C_INK, "%-10s USUAL %2u, %5u SLOWER", t->name, usual, slower);
	Present();
}

void TestRefresh(void)
{
	static const struct Target targets[3] = {
		{ "WORK RAM", &dram_word },
		{ "CARTRIDGE", (volatile void *) 0x0E000100u },
		{ "ON-CHIP", 0 },
	};
	struct Target onchip = targets[2];

	Title("DRAM REFRESH");
	Line(2, C_INK, "CYCLES FOR 8 READS, 20000 TIMES:");
	Present();

	LOG(R_REFRESH, 0, BSC_RTCSR, BSC_RTCNT, BSC_RTCOR, BSC_RCR, BSC_BCR, BSC_WCR1,
	    BSC_WCR3);
	// The on-chip word sits after the code copied to ONCHIP_FREE
	if (ONCHIP_FREE + 0xC2 > ONCHIP_END) {
		Line(3, C_RED, "NO ROOM IN ON-CHIP RAM: SKIPPED");
		Present();
		return;
	}
	onchip.addr = (volatile void *) (ONCHIP_FREE + 0xC0);
	*(volatile uint16_t *) onchip.addr = 0x4321;

	Measure(1, &targets[0]);
	Measure(2, &targets[1]);
	Measure(3, &onchip);
}
