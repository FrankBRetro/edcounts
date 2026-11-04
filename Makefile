# EdCounts - home accounts for GEM / MultiTOS
# Copyright (c) 2026 Francis C Bullen
# SPDX-License-Identifier: MIT
#
# Cross-compile with the m68k-atari-mint toolchain (gcc + mintlib + gemlib):
#     make
# Native build on a MiNT system with gcc installed:
#     make CC=gcc STRIP=strip
#
# Produces EDCOUNTS.PRG, which runs under plain TOS/GEM and MultiTOS.

CC      = m68k-atari-mint-gcc
STRIP   = m68k-atari-mint-strip
CFLAGS  = -O2 -m68000 -Wall -fomit-frame-pointer
LDFLAGS = -m68000
LDLIBS  = -lgem -lm

TARGET  = EDCOUNTS.PRG
SRCS    = src/main.c src/data.c src/window.c src/dialog.c src/desktop.c \
          src/menu.c src/ledger.c src/forms.c src/graphs.c src/summary.c \
          src/vdiutil.c
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)
	$(STRIP) $@

src/%.o: src/%.c src/edcounts.h
	$(CC) $(CFLAGS) -c $< -o $@

# 68020+ build for TT / Falcon
020: clean
	$(MAKE) CFLAGS="-O2 -m68020-60 -Wall -fomit-frame-pointer" LDFLAGS="-m68020-60" TARGET=EDCNT020.PRG

# copy the finished program(s) and docs into release/
release: $(TARGET)
	mkdir -p release
	cp $(TARGET) README.TXT LICENSE release/
	-cp EDCNT020.PRG release/ 2>/dev/null

clean:
	rm -f $(OBJS) EDCOUNTS.PRG EDCNT020.PRG

.PHONY: all clean 020 release
