// LoopyProbe: the VDP's raster signal (question 10).
// Copyright (C) 2026 Derek Quenneville
// SPDX-License-Identifier: GPL-2.0-or-later
//
// RASTER_DMA_CTRL (0x0C058008: bit 0 on, bit 1 per line rather than per
// frame) makes the VDP drive a signal into the CPU's PA13 pin, which PACR1
// bits 11-10 turn into a port bit (00) or one of IRQ1, DREQ0 and TCLKB. The
// reference says the signal rises at the left edge of each active line (or
// at the top of the picture) and falls just past its right edge (or below
// the picture); which code is which function is not documented. The BIOS
// sets 11 and only Chakrakun turns the signal on. The emulator raises IRQ1
// whatever the code.
//
// (a) The waveform: PA13 as an input port bit, sampled as fast as on-chip
//     code can (probes.s, pb_edges), off, per frame and per line, with the
//     raster counters at every change.
// (b) The function: for each code, IRQ1 (priority 15, falling edge, the only
//     interrupt let through, counted by irq1Count), DMA channel 0 (one word
//     per falling edge of DREQ0, fixed addresses) and ITU2 (counting TCLKB's
//     rising edges) are all armed for one frame with the signal per line,
//     and their counts logged. Then the BIOS's code with the signal off, the
//     control.
// Everything is put back afterwards: the port, the interrupt controller, the
// DMA controller, ITU2 and the signal.

#include <string.h>

#include "probe.h"

extern const char pb_edges[], pb_edges_end[];
typedef uint32_t (*EdgesFn)(volatile uint16_t *padr, uint16_t *buf,
                            uint32_t passes, volatile uint16_t *hcount);

#define RASTER_DMA_CTRL VDP.SYNC_IRQ_CTRL
#define RD_ON   1u
#define RD_LINE 2u
#define PA13_SHIFT 10
#define PA13_MASK (3u << PA13_SHIFT)
#define PA13_BIT 0x2000u
#define ICR_IRQ1_EDGE 0x0040u
#define ITU2_START 0x04u
#define DMA_UNITS 1000u
#define EDGE_PASSES 30000u      // about 1.2 frames at ~11 cycles a pass
#define IRQ1_LIMIT 4096u

static uint16_t edges[3 * 512];
static volatile uint16_t dma_src = 0xBEEF, dma_dst;

volatile uint32_t irq1_count;

// IRQ1 (boot/vectors.c). Should the pin turn out to be level-triggered, it
// switches IRQ1 off rather than be re-entered for ever.
__attribute__((interrupt_handler))
void irq1Count(void)
{
	if (++irq1_count >= IRQ1_LIMIT)
		INTC_IPRA = 0;
}

static void SetMask(unsigned level)
{
	uint32_t sr;

	__asm__ volatile ("stc sr, %0" : "=r" (sr));
	sr = (sr & ~0xF0u) | ((level & 15u) << 4);
	__asm__ volatile ("ldc %0, sr" : : "r" (sr) : "memory");
}

static void Trace(uint8_t mode)
{
	EdgesFn fn;
	uint32_t changes;
	unsigned i, stored, rises = 0, falls = 0;
	uint16_t rh_lo = 0xFFFF, rh_hi = 0, rv_lo = 0xFFFF, rv_hi = 0;
	uint16_t fh_lo = 0xFFFF, fh_hi = 0, fv_lo = 0xFFFF, fv_hi = 0;
	uint16_t start;

	memcpy(ONCHIP_FREE, pb_edges, (size_t) (pb_edges_end - pb_edges));
	fn = (EdgesFn) (void *) ONCHIP_FREE;

	WaitVblank();
	RASTER_DMA_CTRL = mode;
	WaitVblank();
	WaitVblank();
	start = (PFC_PADR & PA13_BIT) ? 1 : 0;
	changes = fn(&PFC_PADR, edges, EDGE_PASSES, &VDP.HCOUNT);
	++vblanks;
	RASTER_DMA_CTRL = 0;

	stored = changes > 512 ? 512 : (unsigned) changes;
	for (i = 0; i < stored; ++i) {
		uint16_t level = edges[i * 3], v = edges[i * 3 + 1], h = edges[i * 3 + 2];

		if (level) {
			++rises;
			if (h < rh_lo) rh_lo = h;
			if (h > rh_hi) rh_hi = h;
			if (v < rv_lo) rv_lo = v;
			if (v > rv_hi) rv_hi = v;
		} else {
			++falls;
			if (h < fh_lo) fh_lo = h;
			if (h > fh_hi) fh_hi = h;
			if (v < fv_lo) fv_lo = v;
			if (v > fv_hi) fv_hi = v;
		}
	}
	LOG(R_RSIG_SUM, mode, (uint16_t) (changes > 0xFFFF ? 0xFFFF : changes), start,
	    (uint16_t) rises, rh_lo, rh_hi, rv_lo, rv_hi);
	LOG(R_RSIG_FALL, mode, (uint16_t) falls, fh_lo, fh_hi, fv_lo, fv_hi,
	    (uint16_t) EDGE_PASSES, (uint16_t) stored);
	for (i = 0; i + 1 < stored && i < 8; i += 2)
		LOG(R_RSIG_EDGE, mode, (uint16_t) i, edges[i * 3] ? 1 : 0, edges[i * 3 + 1],
		    edges[i * 3 + 2], edges[i * 3 + 3] ? 1 : 0, edges[i * 3 + 4],
		    edges[i * 3 + 5]);
	Line(3 + (mode == 0 ? 0 : mode == 1 ? 1 : 2), C_INK, "%-5s %5lu CHANGES OF PA13",
	     mode == 0 ? "OFF" : mode == 1 ? "FRAME" : "LINE", (unsigned long) changes);
	Present();
}

static void Function(uint8_t code, int signal_on, uint16_t pacr1, unsigned row)
{
	uint16_t ipr[5] = { INTC_IPRA, INTC_IPRB, INTC_IPRC, INTC_IPRD, INTC_IPRE };
	uint16_t icr = INTC_ICR, chcr, dmaor, used;
	uint32_t transfers, ticks;

	WaitVblank();
	RASTER_DMA_CTRL = 0;
	used = (uint16_t) ((pacr1 & ~PA13_MASK) | ((unsigned) code << PA13_SHIFT));
	PFC_PACR1 = used;

	// IRQ1 alone at priority 15, on the falling edge
	INTC_IPRA = 0x0F00;
	INTC_IPRB = 0;
	INTC_IPRC = 0;
	INTC_IPRD = 0;
	INTC_IPRE = 0;
	INTC_ICR = (uint16_t) (icr | ICR_IRQ1_EDGE);
	irq1_count = 0;

	// DMA channel 0 on DREQ0: one word a falling edge, fixed addresses
	DMAC_DMAOR = 0;
	DMAC_CHCR0 = 0;
	DMAC_SAR0 = (uint32_t) (uintptr_t) &dma_src;
	DMAC_DAR0 = (uint32_t) (uintptr_t) &dma_dst;
	DMAC_TCR0 = DMA_UNITS;
	DMAC_CHCR0 = 0x0029;    // DM, SM fixed; RS 0000 (DREQ); DS edge; TS word; DE
	DMAC_DMAOR = 0x0001;    // DME

	// ITU2 counting TCLKB's rising edges
	ITU_TSTR &= (uint8_t) ~ITU2_START;
	ITU_TIER2 = 0;
	ITU_TIOR2 = 0;
	ITU_TCR2 = 0x05;        // TPSC 101: TCLKB; CKEG 00: rising edges
	ITU_TCNT2 = 0;
	ITU_TSTR |= ITU2_START;

	RASTER_DMA_CTRL = signal_on ? (RD_ON | RD_LINE) : 0;
	SetMask(14);
	WaitVblank();           // one whole picture
	SetMask(15);
	RASTER_DMA_CTRL = 0;

	ITU_TSTR &= (uint8_t) ~ITU2_START;
	ticks = ITU_TCNT2;
	chcr = DMAC_CHCR0;
	dmaor = DMAC_DMAOR;
	transfers = DMA_UNITS - (DMAC_TCR0 ? DMAC_TCR0 : (chcr & 2 ? 0 : DMA_UNITS));
	DMAC_CHCR0 = 0;
	DMAC_DMAOR = 0;
	ITU_TCR2 = 0;

	INTC_ICR = icr;
	INTC_IPRA = ipr[0];
	INTC_IPRB = ipr[1];
	INTC_IPRC = ipr[2];
	INTC_IPRD = ipr[3];
	INTC_IPRE = ipr[4];
	PFC_PACR1 = pacr1;

	LOG(R_RSIG_FUNC, (uint8_t) (code | (signal_on ? 0 : 0x10)),
	    (uint16_t) (irq1_count > 0xFFFF ? 0xFFFF : irq1_count), (uint16_t) transfers,
	    (uint16_t) ticks, used, chcr, dmaor, 0);
	Line(row, C_INK, "PA13=%u%u%c IRQ1 %4lu DMA %4lu TCLK %4lu", code >> 1, code & 1,
	     signal_on ? ' ' : '*', (unsigned long) irq1_count,
	     (unsigned long) transfers, (unsigned long) ticks);
	Present();
}

void TestRasterSignal(void)
{
	uint16_t pacr1 = PFC_PACR1, paior = PFC_PAIOR, ctrl = RASTER_DMA_CTRL;
	uint8_t code;

	Title("RASTER SIGNAL (PA13)");
	Line(2, C_INK, "PA13 AS A PORT BIT:");
	Present();
	LOG(R_RSIG_INFO, 0, pacr1, paior, INTC_ICR, INTC_IPRA, PFC_PADR, ctrl, INTC_IPRD);
	if (ONCHIP_FREE + (pb_edges_end - pb_edges) > ONCHIP_END) {
		Line(3, C_RED, "NO ROOM IN ON-CHIP RAM: SKIPPED");
		Present();
		return;
	}

	// (a) PA13 as an input port bit
	WaitVblank();
	PFC_PAIOR = (uint16_t) (paior & ~PA13_BIT);
	PFC_PACR1 = (uint16_t) (pacr1 & ~PA13_MASK);
	Trace(0);
	Trace(RD_ON);
	Trace(RD_ON | RD_LINE);
	PFC_PACR1 = pacr1;
	PFC_PAIOR = paior;

	// (b) each code with the signal per line, then the BIOS's code without it
	// Rows 7, 8, 14, 15 and 16: clear of the bars (lines 100-139)
	Line(6, C_INK, "EACH PA13 CODE, ONE FRAME (*: OFF):");
	Present();
	{
		static const uint8_t rows[5] = { 7, 8, 14, 15, 16 };

		for (code = 0; code < 4; ++code)
			Function(code, 1, pacr1, rows[code]);
		Function((uint8_t) ((pacr1 & PA13_MASK) >> PA13_SHIFT), 0, pacr1, rows[4]);
	}

	WaitVblank();
	RASTER_DMA_CTRL = ctrl;
	PFC_PACR1 = pacr1;
	PFC_PAIOR = paior;
	SetMask(15);
}
