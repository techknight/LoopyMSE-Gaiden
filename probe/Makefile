# LoopyProbe for the Casio Loopy: a hardware probe for LoopyMSE-Gaiden.
#
# Produces LoopyProbe.bin (big-endian, as LoopyMSE and the Floopy Drive take
# it) and LoopyProbe.elf. Build with build.sh (WSL), which finds the
# Wonderful toolchain.
#
# Layout follows Kasami's loopy-homebrew-template (boot/, include/,
# tools/*.ld, tools/fixrom.py; zlib, LICENSE-loopy-template.txt), by way of
# the author's loopy-computer-fun Paint.

# Which run (src/probe.h PROBE_RUN): 2, the current one; 1, the first
# (questions 1-5), as the consoles ran it.
RUN ?= 2

ROMBASE  ?= 0x0E000000
SRAMBASE ?= 0x02000000
# The log needs about 13 KB; 32 KB leaves room.
SRAMSIZE ?= 32K
STACKSIZE = 8K

WONDERFUL_TOOLCHAIN ?= /opt/wonderful
TOOLBIN ?= $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-sh-elf/bin/
PREFIX  ?= sh-elf-
CC  = $(TOOLBIN)$(PREFIX)gcc
OBJ = $(TOOLBIN)$(PREFIX)objcopy
SIZE = $(TOOLBIN)$(PREFIX)size

FIXROM = /usr/bin/env python3 ./tools/fixrom.py

# Each run builds in its own folder; `all` copies that run's ROM and ELF out,
# so switching RUN never leaves the other run's ROM in place.
OBJDIR = ./obj/run$(RUN)
ROM    = ./LoopyProbe.bin
ELF    = ./LoopyProbe.elf
RUN_ROM = $(OBJDIR)/LoopyProbe.bin
RUN_ELF = $(OBJDIR)/LoopyProbe.elf
LDSCRIPT = ./tools/loopy.ld

SRCS_S = $(wildcard boot/*.s) $(wildcard src/*.s)
SRCS_C = $(wildcard boot/*.c) $(wildcard src/*.c)

OBJS = $(patsubst %.s,$(OBJDIR)/%.o,$(SRCS_S)) \
       $(patsubst %.c,$(OBJDIR)/%.o,$(SRCS_C))

INCLUDES = -Iinclude -Isrc

CFLAGS  = -O2 -g -gdwarf-4
# -m1: the SH-1; -mrenesas: interrupt handlers and the BIOS's calling
# convention.
CFLAGS += -m1 -mrenesas
CFLAGS += -MMD -MP
CFLAGS += -ffreestanding
CFLAGS += -falign-functions=4 -ffunction-sections -fdata-sections
CFLAGS += -fomit-frame-pointer -fno-asynchronous-unwind-tables -fno-unwind-tables
CFLAGS += -Wall -Wextra -Wno-unused-parameter
CFLAGS += $(INCLUDES)
CFLAGS += -DCASIO_LOOPY -DPB_SRAM_SIZE='($(subst K,*1024,$(SRAMSIZE))u)'
CFLAGS += -DPROBE_RUN=$(RUN)

SIZEDEFS  = -Wl,--defsym=ROMBASE=$(ROMBASE)
SIZEDEFS += -Wl,--defsym=SRAMBASE=$(SRAMBASE)
SIZEDEFS += -Wl,--defsym=SRAMSIZE=$(SRAMSIZE)
SIZEDEFS += -Wl,--defsym=STACKSIZE=$(STACKSIZE)

LDFLAGS  = -nostartfiles -Wl,--gc-sections -Wl,--no-warn-rwx-segment
LDFLAGS += -Wl,--orphan-handling=error -Wl,--print-memory-usage
LDFLAGS += $(SIZEDEFS) -Wl,-T $(LDSCRIPT)
# picolibc: memcpy, memset, vsnprintf.
LIBS = -lc

.PHONY: all clean

all: $(RUN_ROM)
	cp $(RUN_ROM) $(ROM)
	cp $(RUN_ELF) $(ELF)

$(RUN_ELF): $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LIBS) -o $@

$(RUN_ROM): $(RUN_ELF)
	$(OBJ) -O binary $< $@
	$(FIXROM) $@
	$(SIZE) $<

$(OBJDIR)/%.o: %.s Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJDIR)/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJDIR) $(ELF) $(ROM)

-include $(OBJS:.o=.d)
