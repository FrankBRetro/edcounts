# EdCounts - Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)
#
#   make            EDCOUNTS.PRG (68000) and EDCNT030.PRG (68030 to 68060)
#   make test       runs test/run.py on the simulated Atari
#   make release    copies the programs, README.TXT and LICENSE to release/
#   make clean
#
# EdCounts is a SpIDE project. It is built with spcc and spasm from the spasm
# project beside this folder (SPASM to change that), so that all it needs is
# this computer's C compiler. EDCOUNTS.PRJ opens in SpIDE on the Atari too.

SPASM  ?= ../spasm
PYTHON ?= python3
BIN     = $(abspath $(SPASM))/bin
LIB     = $(abspath $(SPASM))/lib
SRC     = $(wildcard *.C *.H *.FRM *.IMG) EDCOUNTS.PRJ
STACK   = 32768
PRGS    = EDCOUNTS.PRG EDCNT030.PRG

all: $(PRGS)

FLAGS_EDCOUNTS    =
FLAGS_EDCNT030 = -m68030

%.PRG: $(SRC) $(wildcard $(LIB)/*.c $(LIB)/*.h)
	@test -x $(BIN)/spcc || $(MAKE) -C $(SPASM) tools library
	@mkdir -p build/$*
	@cp $(SRC) build/$*/
	cd build/$* && $(BIN)/spform "-L$(LIB)" EDCOUNTS.PRJ
	cd build/$* && $(BIN)/spcc $(FLAGS_$*) @BUILD.RSP
	$(BIN)/spasm -quiet -nosym -DSTACK=$(STACK) -Ftos -tos-flags=7 -o $@ build/$*/BUILD.S
	@ls -l $@

test: all
	$(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" EDCOUNTS.PRG
	EMU_CPU=68030 $(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" EDCNT030.PRG

# the program, README and LICENSE for a release
release: all
	mkdir -p release
	cp $(PRGS) README.TXT LICENSE release/

clean:
	rm -rf build $(PRGS)


.PHONY: all test release clean
