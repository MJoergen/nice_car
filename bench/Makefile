# Builds and runs the benchmarks (README.md): road, the pseudo-3D road,
# hires, the same in the high-resolution mode, and poly, the
# prototype of true 3D. flat640 is poly at 640 by 512 pixels, in one color a
# polygon. port320 and port640 are poly with the proposed texture port
# (../doc/TEXTURE_PORT.md), at 320 by 256 and 640 by 512 pixels.
#
# make              builds build/road.bin, build/hires.bin, and
#                   build/poly.bin, programs on their own at 0, and each
#                   as build/road_mon.bin and so on, for SYS 0x40000 under
#                   the monitor
# make test         compares the pictures of a lap in the emulator with
#                   those of a build for this computer
# make cycles       estimates the cycles of road on the board, with
#                   nice_cpu's model of the pipelined core, and
#                   make cycles-hires those of hires
# make cycles-poly  the same of poly, which takes a minute with -j3, and
#                   make cycles-flat of flat640
# make test-port    the same as test for port320 and port640, and
#                   make cycles-port as cycles-poly. They need a nice_cpu with
#                   nice_cpu.patch, which README.md explains.
# make window       drives in niceemu --window, and make window-poly in 3D,
#                   make window-flat in 3D at 640 by 512, or with the patch
#                   make window-port
#
# Needs nice_cpu (https://github.com/MJoergen/nice_cpu) of V4.1 or later,
# which has the high-resolution mode, in NICE_CPU, with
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

PORTS    = port320 port640
PROGRAMS = road hires poly flat640 $(PORTS)

all: $(PROGRAMS:%=$(BUILD)/%.bin) $(PROGRAMS:%=$(BUILD)/%_mon.bin)

# The bytes of each program's linear memory
$(BUILD)/road.bin $(BUILD)/road_mon.bin: MEMORY = 131072
$(BUILD)/hires.bin $(BUILD)/hires_mon.bin: MEMORY = 262144
$(BUILD)/poly.bin $(BUILD)/poly_mon.bin: MEMORY = 327680
$(BUILD)/flat640.bin $(BUILD)/flat640_mon.bin: MEMORY = 393216

$(BUILD)/port320.bin $(BUILD)/port320_mon.bin: MEMORY = 327680
$(BUILD)/port640.bin $(BUILD)/port640_mon.bin: MEMORY = 393216

# hires is road.c too, with a copy of its own
$(PROGRAMS:%=$(BUILD)/%.bin) $(PROGRAMS:%=$(BUILD)/%_mon.bin): OPTIONS =
$(BUILD)/hires.bin $(BUILD)/hires_mon.bin: OPTIONS = -D HIRES --asm copy.nasm
$(BUILD)/hires.native: DEFINES = -DHIRES
# flat640 is the port's program with no port: port.h has its dither
$(BUILD)/flat640.bin $(BUILD)/flat640_mon.bin: OPTIONS = -D PORT -D HIRES -D SOLID --asm copy.nasm
$(BUILD)/flat640.native: DEFINES = -DPORT -DHIRES -DSOLID
$(BUILD)/port320.bin $(BUILD)/port320_mon.bin: OPTIONS = -D PORT
$(BUILD)/port320.native: DEFINES = -DPORT
$(BUILD)/port640.bin $(BUILD)/port640_mon.bin: OPTIONS = -D PORT -D HIRES --asm copy.nasm
$(BUILD)/port640.native: DEFINES = -DPORT -DHIRES
HEADERS = common.h pixels4.h pixels8.h port.h dither.h

.SECONDEXPANSION:
SOURCE = $(if $(filter hires,$*),road,$(if $(filter port% flat%,$*),poly,$*)).c

$(PROGRAMS:%=$(BUILD)/%.bin): $(BUILD)/%.bin: $$(SOURCE) $(HEADERS) copy.nasm | $(BUILD)
	$(NICEBUILD) $(OPTIONS) -o $@ $<

$(PROGRAMS:%=$(BUILD)/%_mon.bin): $(BUILD)/%_mon.bin: $$(SOURCE) $(HEADERS) copy.nasm | $(BUILD)
	$(NICEBUILD) $(OPTIONS) --monitor -D MONITOR -o $@ $<

$(PROGRAMS:%=$(BUILD)/%.native): $(BUILD)/%.native: $$(SOURCE) $(HEADERS) | $(BUILD)
	$(CC) -O2 -Wall -Wextra -Wno-maybe-uninitialized $(DEFINES) -o $@ $<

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

# The program copies the picture to the screen, and checks it there.
$(PARTS:%=test-hires-%): test-hires-%: $(BUILD)/hires.bin $(BUILD)/hires.native
	@echo "32 0 $(LAP) $*" > $(BUILD)/hires$*.in
	@$(BUILD)/hires.native < $(BUILD)/hires$*.in > $(BUILD)/hires$*.native
	@$(EMU) --input $(BUILD)/hires$*.in $(BUILD)/hires.bin > $(BUILD)/hires$*.emu
	@grep -o 'hash .*' $(BUILD)/hires$*.native > $(BUILD)/hires$*.want
	@test $$(wc -l < $(BUILD)/hires$*.want) -eq 32
	@grep -o 'hash .*' $(BUILD)/hires$*.emu | cmp - $(BUILD)/hires$*.want
	@! grep -E "wrong|no mode" $(BUILD)/hires$*.emu
	@echo "hires, frames $* on: 32 pictures match"

# Each frame has two pictures, with textures and flat
$(POLY_PARTS:%=test-poly-%): test-poly-%: $(BUILD)/poly.bin $(BUILD)/poly.native
	@echo "16 0 $(POLY_LAP) $*" > $(BUILD)/poly$*.in
	@$(BUILD)/poly.native < $(BUILD)/poly$*.in > $(BUILD)/poly$*.native
	@$(EMU) --input $(BUILD)/poly$*.in $(BUILD)/poly.bin > $(BUILD)/poly$*.emu
	@grep -o 'hash .*' $(BUILD)/poly$*.native > $(BUILD)/poly$*.want
	@test $$(wc -l < $(BUILD)/poly$*.want) -eq 16
	@grep -o 'hash .*' $(BUILD)/poly$*.emu | cmp - $(BUILD)/poly$*.want
	@echo "poly, frames $* on: 32 pictures match"

# flat640 has the rules of the port's programs, and needs no patch
PORT_TESTS = $(foreach p,$(PORTS) flat640,$(POLY_PARTS:%=test-$(p)-%))
$(PORT_TESTS): test-%: $$(BUILD)/$$(firstword $$(subst -, ,$$*)).bin $$(BUILD)/$$(firstword $$(subst -, ,$$*)).native
	@echo "16 0 $(POLY_LAP) $(lastword $(subst -, ,$*))" > $(BUILD)/$*.in
	@$(word 2,$^) < $(BUILD)/$*.in > $(BUILD)/$*.native
	@$(EMU) --input $(BUILD)/$*.in $< > $(BUILD)/$*.emu
	@grep -o 'hash .*' $(BUILD)/$*.native > $(BUILD)/$*.want
	@test $$(wc -l < $(BUILD)/$*.want) -eq 16
	@grep -o 'hash .*' $(BUILD)/$*.emu | cmp - $(BUILD)/$*.want
	@! grep -E "wrong|no mode" $(BUILD)/$*.emu
	@echo "$*: 16 pictures match"

test-port: $(foreach p,$(PORTS),$(POLY_PARTS:%=test-$(p)-%))

test-flat: $(POLY_PARTS:%=test-flat640-%)

test: $(PARTS:%=test-road-%) $(PARTS:%=test-hires-%) $(POLY_PARTS:%=test-poly-%) test-flat

# The three phases that the model lists are, in order, every second row,
# the whole picture, and the copy.
$(FRAMES:%=cycles-road-%): cycles-road-%: $(BUILD)/road.bin
	@echo "1 0 $(LAP) $*" > $(BUILD)/road_c$*.in
	@$(EMU) --trace --input $(BUILD)/road_c$*.in $(BUILD)/road.bin | \
	  $(MODEL) --phases 3 --bin $(BUILD)/road.bin /dev/stdin > $(BUILD)/road_c$*.model
	@awk '/^  phase  / { on = 1; next } on && n < 3 { c[++n] = $$3 } \
	  END { printf "frame %3d: half %d, draw %d, copy %d cycles: %.1f %% of a frame\n", \
	        $*, c[1], c[2], c[3], (c[2] + c[3]) * 60 / 1e6 }' $(BUILD)/road_c$*.model

$(FRAMES:%=cycles-hires-%): cycles-hires-%: $(BUILD)/hires.bin
	@echo "1 0 $(LAP) $*" > $(BUILD)/hires_c$*.in
	@$(EMU) --trace --input $(BUILD)/hires_c$*.in $(BUILD)/hires.bin | \
	  $(MODEL) --phases 3 --bin $(BUILD)/hires.bin /dev/stdin > $(BUILD)/hires_c$*.model
	@awk '/^  phase  / { on = 1; next } on && n < 3 { c[++n] = $$3 } \
	  END { printf "frame %3d: half %d, draw %d, copy %d cycles: %.1f %% of a frame\n", \
	        $*, c[1], c[2], c[3], (c[2] + c[3]) * 60 / 1e6 }' $(BUILD)/hires_c$*.model

cycles: $(FRAMES:%=cycles-road-%)

cycles-hires: $(FRAMES:%=cycles-hires-%)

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

PORT_CYCLES = $(foreach p,$(PORTS) flat640,$(POLY_FRAMES:%=cycles-$(p)-%))
$(PORT_CYCLES): cycles-%: $$(BUILD)/$$(firstword $$(subst -, ,$$*)).bin
	@echo "1 0 $(POLY_LAP) $(lastword $(subst -, ,$*))" > $(BUILD)/c-$*.in
	@$(EMU) --trace --input $(BUILD)/c-$*.in $< | \
	  $(MODEL) --phases 4 --bin $< /dev/stdin > $(BUILD)/c-$*.model
	@awk '/^  phase  / { on = 1; next } on && n < 4 { c[++n] = $$3 } \
	  END { printf "$*: transform %d, setup %d, draw %d, copy %d: %.1f %% of a frame\n", \
	        c[1], c[2], c[3], c[4], (c[1] + c[2] + c[3] + c[4]) * 60 / 1e6 }' $(BUILD)/c-$*.model

cycles-port: $(foreach p,$(PORTS),$(POLY_FRAMES:%=cycles-$(p)-%))

cycles-flat: $(POLY_FRAMES:%=cycles-flat640-%)

window: $(BUILD)/road.bin
	@echo "0 1 120" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

window-poly: $(BUILD)/poly.bin
	@echo "0 1 300" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

window-flat: $(BUILD)/flat640.bin
	@echo "0 1 300" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

window-port: $(BUILD)/port640.bin
	@echo "0 1 300" > $(BUILD)/window.in
	$(EMU) --window --input $(BUILD)/window.in $<

.PHONY: all test cycles cycles-hires cycles-poly window window-poly \
        test-port cycles-port window-port $(PORT_TESTS) $(PORT_CYCLES) \
        test-flat cycles-flat window-flat \
        $(PARTS:%=test-road-%) $(FRAMES:%=cycles-road-%) \
        $(PARTS:%=test-hires-%) $(FRAMES:%=cycles-hires-%) \
        $(POLY_PARTS:%=test-poly-%) $(POLY_FRAMES:%=cycles-poly-%)
