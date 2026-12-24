# Builds and runs the benchmarks (README.md): road, the pseudo-3D road, and
# poly, the prototype of true 3D.
#
# make              builds build/road.bin and build/poly.bin, programs on
#                   their own at 0, and build/road_mon.bin and
#                   build/poly_mon.bin, for SYS 0x40000 under the monitor
# make test         compares the pictures of a lap in the emulator with
#                   those of a build for this computer
# make cycles       estimates the cycles of road on the board, with
#                   nice_cpu's model of the pipelined core
# make cycles-poly  the same of poly, which takes a minute with -j3
# make window       drives in niceemu --window, and make window-poly in 3D
#
# Needs nice_cpu (https://github.com/MJoergen/nice_cpu), in NICE_CPU, with
# its emulator built (make -C $NICE_CPU/emulator build), clang with the
# wasm32 target, wasm-ld, and Python 3. The parts of test and cycles are
# independent, so make -j4 runs them at the same time.

NICE_CPU ?= ../../nice_cpu
PYTHON   ?= python3
CC       ?= cc
EMU      ?= $(NICE_CPU)/emulator/zig-out/bin/niceemu
BUILD     = build

NICEBUILD = $(PYTHON) $(NICE_CPU)/translator/nicebuild.py --byte-windows \
            --trust-alignment --memory $(MEMORY)
MODEL     = $(PYTHON) $(NICE_CPU)/bench/pipecycles.py

# A lap of road is 128 frames, 1601 apart, in parts of 32 frames. The frames
# of make cycles are some along the lap, and 20, the slowest of them all by
# its steps in the emulator.
LAP    = 1601
PARTS  = 0 32 64 96
FRAMES = 0 20 50 80 110

# A lap of poly is 64 frames, 6337 apart, in parts of 16 frames. The frames
# of make cycles-poly are the fastest, the median, and the slowest of them
# by their steps, drawn with textures.
POLY_LAP    = 6337
POLY_PARTS  = 0 16 32 48
POLY_FRAMES = 26 58 14

PROGRAMS = road poly

all: $(PROGRAMS:%=$(BUILD)/%.bin) $(PROGRAMS:%=$(BUILD)/%_mon.bin)

# The bytes of each program's linear memory
$(BUILD)/road.bin $(BUILD)/road_mon.bin: MEMORY = 131072
$(BUILD)/poly.bin $(BUILD)/poly_mon.bin: MEMORY = 327680

$(PROGRAMS:%=$(BUILD)/%.bin): $(BUILD)/%.bin: %.c common.h | $(BUILD)
	$(NICEBUILD) -o $@ $<

$(PROGRAMS:%=$(BUILD)/%_mon.bin): $(BUILD)/%_mon.bin: %.c common.h | $(BUILD)
	$(NICEBUILD) --monitor -D MONITOR -o $@ $<

$(PROGRAMS:%=$(BUILD)/%.native): $(BUILD)/%.native: %.c common.h | $(BUILD)
	$(CC) -O2 -Wall -Wextra -Wno-maybe-uninitialized -o $@ $<

$(BUILD):
	mkdir -p $@

$(PARTS:%=test-road-%): test-road-%: $(BUILD)/road.bin $(BUILD)/road.native
	@echo "32 0 $(LAP) $*" > $(BUILD)/road$*.in
	@$(BUILD)/road.native < $(BUILD)/road$*.in > $(BUILD)/road$*.native
	@$(EMU) --input $(BUILD)/road$*.in $(BUILD)/road.bin > $(BUILD)/road$*.emu
	@grep -o 'hash .*' $(BUILD)/road$*.native > $(BUILD)/road$*.want
	@test $$(wc -l < $(BUILD)/road$*.want) -eq 32
	@grep -o 'hash .*' $(BUILD)/road$*.emu | cmp - $(BUILD)/road$*.want
	@echo "road, frames $* on: 32 pictures match"

# Each frame has two pictures, with textures and flat
$(POLY_PARTS:%=test-poly-%): test-poly-%: $(BUILD)/poly.bin $(BUILD)/poly.native
	@echo "16 0 $(POLY_LAP) $*" > $(BUILD)/poly$*.in
	@$(BUILD)/poly.native < $(BUILD)/poly$*.in > $(BUILD)/poly$*.native
	@$(EMU) --input $(BUILD)/poly$*.in $(BUILD)/poly.bin > $(BUILD)/poly$*.emu
	@grep -o 'hash .*' $(BUILD)/poly$*.native > $(BUILD)/poly$*.want
	@test $$(wc -l < $(BUILD)/poly$*.want) -eq 16
	@grep -o 'hash .*' $(BUILD)/poly$*.emu | cmp - $(BUILD)/poly$*.want
	@echo "poly, frames $* on: 32 pictures match"

test: $(PARTS:%=test-road-%) $(POLY_PARTS:%=test-poly-%)

# The three phases that the model lists are, in order, every second row,
# the whole picture, and the copy.
$(FRAMES:%=cycles-road-%): cycles-road-%: $(BUILD)/road.bin
	@echo "1 0 $(LAP) $*" > $(BUILD)/road_c$*.in
	@$(EMU) --trace --input $(BUILD)/road_c$*.in $(BUILD)/road.bin | \
	  $(MODEL) --phases 3 --bin $(BUILD)/road.bin /dev/stdin > $(BUILD)/road_c$*.model
	@awk '/^  phase  / { on = 1; next } on && n < 3 { c[++n] = $$3 } \
	  END { printf "frame %3d: half %d, draw %d, copy %d cycles: %.1f %% of a frame\n", \
	        $*, c[1], c[2], c[3], (c[2] + c[3]) * 60 / 1e6 }' $(BUILD)/road_c$*.model

cycles: $(FRAMES:%=cycles-road-%)

# The six phases are, in order, those at the top of poly.c, but flat comes
# before textured.
$(POLY_FRAMES:%=cycles-poly-%): cycles-poly-%: $(BUILD)/poly.bin
	@echo "1 0 $(POLY_LAP) $*" > $(BUILD)/poly_c$*.in
	@$(EMU) --trace --input $(BUILD)/poly_c$*.in $(BUILD)/poly.bin | \
	  $(MODEL) --phases 6 --bin $(BUILD)/poly.bin /dev/stdin > $(BUILD)/poly_c$*.model
	@awk '/^  phase  / { on = 1; next } on && n < 6 { c[++n] = $$3 } \
	  END { printf "frame %2d: transform %d, setup %d, edges %d, flat %d, textured %d, copy %d\n", \
	        $*, c[1], c[2], c[3], c[4], c[5], c[6] }' $(BUILD)/poly_c$*.model

cycles-poly: $(POLY_FRAMES:%=cycles-poly-%)

window: $(BUILD)/road.bin
	@echo "0 1 120" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

window-poly: $(BUILD)/poly.bin
	@echo "0 1 300" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

.PHONY: all test cycles cycles-poly window window-poly \
        $(PARTS:%=test-road-%) $(FRAMES:%=cycles-road-%) \
        $(POLY_PARTS:%=test-poly-%) $(POLY_FRAMES:%=cycles-poly-%)
