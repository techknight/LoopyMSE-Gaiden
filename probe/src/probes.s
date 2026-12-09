! LoopyProbe: the timing loops.
! Copyright (C) 2026 Derek Quenneville
! SPDX-License-Identifier: GPL-2.0-or-later
!
! The memory probes are loopy-attorney's (platform/lp_bench_probes.s): one
! kind of instruction repeated in a loop of `iterations` (r5), with the
! addresses in r4 and r6 and a value to store in r7:
!
!     void probe(volatile void *a, uint32_t iterations, volatile void *b,
!                uint32_t value);
!
! No literal pool and only relative branches, so each can be copied
! anywhere and called there (src/memcost.c copies them to on-chip RAM and
! work RAM; they also run in place in the cartridge). `_end` marks each
! one's last byte + 1. The SH-1 has no `dt`, so a loop is add/tst/bf.

	.section .text.pb_probes,"ax"

	.macro PROBE name, count, body:vararg
	.balign 4
	.globl _pb_\name
_pb_\name:
1:
	.rept \count
	\body
	.endr
	add	#-1, r5
	tst	r5, r5
	bf	1b
	rts
	nop
	.globl _pb_\name\()_end
_pb_\name\()_end:
	.endm

	! Two addresses a DRAM row apart, alternately: every access opens a
	! row. Eight pairs, sixteen accesses, as the others.
	.macro PROBE2 name, first, second
	.balign 4
	.globl _pb_\name
_pb_\name:
1:
	.rept 8
	\first
	\second
	.endr
	add	#-1, r5
	tst	r5, r5
	bf	1b
	rts
	nop
	.globl _pb_\name\()_end
_pb_\name\()_end:
	.endm

	PROBE	nop16, 16, nop
	PROBE	nop32, 32, nop
	PROBE	rd16, 16, mov.w @r4, r1
	PROBE	wr16, 16, mov.w r7, @r4
	PROBE2	rd16x2, "mov.w @r4, r1", "mov.w @r6, r1"
	PROBE2	wr16x2, "mov.w r7, @r4", "mov.w r7, @r6"

	! Eight calls a pass to the routine at r4 (a `rts; nop`): what a fetch
	! costs where it lives -- the BIOS, which has no straight-line code to
	! borrow, against the same two instructions in on-chip RAM, work RAM
	! and the cartridge.
	.balign 4
	.globl _pb_jsr8
_pb_jsr8:
	sts.l	pr, @-r15
1:
	.rept 8
	jsr	@r4
	nop
	.endr
	add	#-1, r5
	tst	r5, r5
	bf	1b
	lds.l	@r15+, pr
	rts
	nop
	.globl _pb_jsr8_end
_pb_jsr8_end:

	.balign 4
	.globl _pb_stub
_pb_stub:
	rts
	nop
	.globl _pb_stub_end
_pb_stub_end:

	! The raster test's accesses (src/raster.c), from on-chip RAM:
	!
	!     uint32_t acc(volatile void *target, volatile uint16_t *vcount,
	!                  uint32_t value);
	!
	! Eight accesses to r4, then a VCOUNT read, until VCOUNT's bit 8 (the
	! vertical blank) is set; returns the passes. Called at the start of
	! the active picture, it hammers the whole of it.
	.macro ACCESS name, body:vararg
	.balign 4
	.globl _pb_acc_\name
_pb_acc_\name:
	mov	#1, r3
	shll8	r3			! 0x100: the vertical-blank bit
	mov	#0, r0
1:
	.rept 8
	\body
	.endr
	add	#1, r0
	mov.w	@r5, r1
	tst	r3, r1
	bt	1b
	rts
	nop
	.globl _pb_acc_\name\()_end
_pb_acc_\name\()_end:
	.endm

	ACCESS	none, nop
	ACCESS	wr, mov.w r6, @r4
	ACCESS	rd, mov.w @r4, r1

	! The DRAM refresh test (src/refresh.c), from on-chip RAM. A pass is
	! eight reads of r4 between two reads of ITU1's counter (r7); a refresh
	! cycle that lands in a pass makes it slower.
	!
	!     void pb_refresh_hist(volatile uint16_t *target, uint32_t passes,
	!                          uint16_t *hist, volatile uint16_t *tcnt);
	!
	! hist[min(cycles, 63)] is counted up for each pass (64 halfwords).
	.balign 4
	.globl _pb_refresh_hist
_pb_refresh_hist:
	mov.l	r8, @-r15
	mov	#63, r8
1:
	mov.w	@r7, r1			! the pass starts
	.rept 8
	mov.w	@r4, r2
	.endr
	mov.w	@r7, r0			! and ends
	sub	r1, r0
	extu.w	r0, r0
	cmp/hi	r8, r0
	bf	2f
	mov	r8, r0
2:
	add	r0, r0
	mov.w	@(r0,r6), r1
	add	#1, r1
	mov.w	r1, @(r0,r6)
	add	#-1, r5
	tst	r5, r5
	bf	1b
	rts
	mov.l	@r15+, r8
	.globl _pb_refresh_hist_end
_pb_refresh_hist_end:

	!     uint32_t pb_refresh_times(volatile uint16_t *target, uint32_t passes,
	!                               uint16_t *buf, volatile uint16_t *tcnt);
	!
	! buf[0] is the threshold and buf[1] the room: the counter at the start
	! of each pass slower than the threshold goes to buf[2...] while there
	! is room. Returns the slow passes (all of them).
	.balign 4
	.globl _pb_refresh_times
_pb_refresh_times:
	mov.l	r8, @-r15
	mov.l	r9, @-r15
	mov.w	@r6, r8
	extu.w	r8, r8			! threshold
	mov.w	@(2,r6), r0
	extu.w	r0, r9			! room
	add	#4, r6
	mov	#0, r3			! slow passes
1:
	mov.w	@r7, r1
	.rept 8
	mov.w	@r4, r2
	.endr
	mov.w	@r7, r0
	sub	r1, r0
	extu.w	r0, r0
	cmp/hi	r8, r0
	bf	2f
	add	#1, r3
	tst	r9, r9
	bt	2f
	add	#-1, r9
	mov.w	r1, @r6
	add	#2, r6
2:
	add	#-1, r5
	tst	r5, r5
	bf	1b
	mov	r3, r0
	mov.l	@r15+, r9
	rts
	mov.l	@r15+, r8
	.globl _pb_refresh_times_end
_pb_refresh_times_end:

	! The raster signal test (src/rsig.c), from on-chip RAM: PA13's level
	! (PADR bit 13) sampled `passes` times; at each change the new level,
	! VCOUNT and HCOUNT go to buf (three halfwords), at most 512 changes.
	!
	!     uint32_t pb_edges(volatile uint16_t *padr, uint16_t *buf,
	!                       uint32_t passes, volatile uint16_t *hcount);
	!
	! Returns the changes seen (all of them).
	.balign 4
	.globl _pb_edges
_pb_edges:
	mov.l	r8, @-r15
	mov.l	r9, @-r15
	mov.l	r10, @-r15
	mov	#0x20, r3
	shll8	r3			! 0x2000: PA13
	mov	r7, r2
	add	#2, r2			! VCOUNT
	mov.w	@r4, r0
	and	r3, r0			! the level before
	mov	#0, r8			! changes
	mov	#2, r9
	shll8	r9			! room: 512
1:
	mov.w	@r4, r1
	and	r3, r1
	cmp/eq	r0, r1
	bt	2f
	mov	r1, r0
	add	#1, r8
	tst	r9, r9
	bt	2f
	add	#-1, r9
	mov.w	r1, @r5
	add	#2, r5
	mov.w	@r2, r10
	mov.w	r10, @r5
	add	#2, r5
	mov.w	@r7, r10
	mov.w	r10, @r5
	add	#2, r5
2:
	add	#-1, r6
	tst	r6, r6
	bf	1b
	mov	r8, r0
	mov.l	@r15+, r10
	mov.l	@r15+, r9
	rts
	mov.l	@r15+, r8
	.globl _pb_edges_end
_pb_edges_end:

	! The HCOUNT/VCOUNT trace (src/timing.c), kept in on-chip RAM:
	!
	!     void pb_hvtrace(uint16_t *buf, uint32_t n,
	!                     volatile uint16_t *hcount, volatile uint16_t *tcnt);
	!
	! n samples of VCOUNT (hcount + 2), HCOUNT and ITU1's counter, three
	! halfwords each, as fast as the reads go.
	.section .onchip,"ax"
	.balign 4
	.globl _pb_hvtrace
_pb_hvtrace:
1:
	mov.w	@(2,r6), r0		! VCOUNT
	mov.w	@r6, r1			! HCOUNT
	mov.w	@r7, r2			! TCNT1
	mov.w	r0, @r4
	mov	r1, r0
	mov.w	r0, @(2,r4)
	mov	r2, r0
	mov.w	r0, @(4,r4)
	add	#6, r4
	add	#-1, r5
	tst	r5, r5
	bf	1b
	rts
	nop

	.end
