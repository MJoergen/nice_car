# Builds and runs the benchmark of the road renderer (README.md).
#
# make            builds build/road.bin, a program on its own at 0, and
#                 build/road_mon.bin, for SYS 0x40000 under the monitor
# make test       compares the pictures of a lap in the emulator with those
#                 of a build for this computer
# make cycles     estimates the cycles on the board, with nice_cpu's model
#                 of the pipelined core
# make window     drives in niceemu --window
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
            --trust-alignment --memory 131072

# A lap is 128 frames, 1601 apart, in parts of 32 frames
LAP    = 1601
PARTS  = 0 32 64 96
# The frames of make cycles: some along the lap, and 20, the slowest of
# them all by its steps in the emulator
FRAMES = 0 20 50 80 110

all: $(BUILD)/road.bin $(BUILD)/road_mon.bin

$(BUILD)/road.bin: road.c | $(BUILD)
	$(NICEBUILD) -o $@ $<

$(BUILD)/road_mon.bin: road.c | $(BUILD)
	$(NICEBUILD) --monitor -D MONITOR -o $@ $<

$(BUILD)/road.native: road.c | $(BUILD)
	$(CC) -O2 -Wall -Wextra -o $@ $<

$(BUILD):
	mkdir -p $@

$(PARTS:%=test-%): test-%: $(BUILD)/road.bin $(BUILD)/road.native
	@echo "32 0 $(LAP) $*" > $(BUILD)/lap$*.in
	@$(BUILD)/road.native < $(BUILD)/lap$*.in > $(BUILD)/lap$*.native
	@$(EMU) --input $(BUILD)/lap$*.in $(BUILD)/road.bin > $(BUILD)/lap$*.emu
	@grep -o 'hash .*' $(BUILD)/lap$*.native > $(BUILD)/lap$*.want
	@test $$(wc -l < $(BUILD)/lap$*.want) -eq 32
	@grep -o 'hash .*' $(BUILD)/lap$*.emu | cmp - $(BUILD)/lap$*.want
	@echo "frames $* on: 32 pictures match"

test: $(PARTS:%=test-%)

# The three phases that the model lists are, in order, every second row,
# the whole picture, and the copy.
$(FRAMES:%=cycles-%): cycles-%: $(BUILD)/road.bin
	@echo "1 0 $(LAP) $*" > $(BUILD)/c$*.in
	@$(EMU) --trace --input $(BUILD)/c$*.in $(BUILD)/road.bin | \
	  $(PYTHON) $(NICE_CPU)/bench/pipecycles.py --phases 3 --bin $(BUILD)/road.bin \
	  /dev/stdin > $(BUILD)/c$*.model
	@awk '/^  phase  / { on = 1; next } on && n < 3 { c[++n] = $$3 } \
	  END { printf "frame %3d: half %d, draw %d, copy %d cycles: %.1f %% of a frame\n", \
	        $*, c[1], c[2], c[3], (c[2] + c[3]) * 60 / 1e6 }' $(BUILD)/c$*.model

cycles: $(FRAMES:%=cycles-%)

window: $(BUILD)/road.bin
	@echo "0 1 120" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

.PHONY: all test cycles window $(PARTS:%=test-%) $(FRAMES:%=cycles-%)
