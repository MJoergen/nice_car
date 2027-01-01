# nice_car: a car racing game for the MEGA65 (PLAN.md). make help lists the
# targets.

# Checkouts of nice_cpu of V4.2 or later, for the sprites of any size, with its
# emulator built, and of NiceMonMEGA65, of V4.1 or later
NICE_CPU ?= ../nice_cpu
NICEMON  ?= ../NiceMonMEGA65
PYTHON   ?= python3
CC       ?= cc
EMU      ?= $(NICE_CPU)/emulator/zig-out/bin/niceemu
BUILD     = build
TRACK    ?= tracks/first.txt

# The steps a second of a board: 100 MHz at 1.75 cycles a step
RATE = 57142857
# and those of make play. With its sprites, the window falls behind at a board's
# rate, and the game needs little more than half of a frame, so it still makes
# 60 frames a second at this one.
PLAY_RATE = 40000000

# The bytes of the program's linear memory, in whole pages. Only those up to the
# end of its data are kept in the RAM, as it has no heap.
MEMORY    = 393216
# A check of each access to the memory would take a tenth of a frame. The PC's
# builds have the checks in its place, by the sanitizers.
NICEBUILD = $(PYTHON) $(NICE_CPU)/translator/nicebuild.py --byte-windows \
            --trust-alignment --no-bounds-checks --memory $(MEMORY) --memory-bytes auto -I src -I $(BUILD)
BOARDLINK = $(if $(ETH),--eth $(ETH),$(if $(PORT),--port $(PORT),$(error ETH=IP or PORT=DEVICE names the board)))

GAME    = $(addprefix src/,track.c physics.c road.c sprites.c hud.c game.c platform.c)
HEADERS = $(wildcard src/*.h) $(addprefix $(BUILD)/,track_first.h tables_math.h tables_ink.h glyphs.h gauges.h car_art.h roadside_art.h)

.PHONY: help all test board-test cycles play load emu record clean
.DELETE_ON_ERROR:

help:
	@echo "make                      build build/car.bin, on its own, and build/CAR.BIN, for the monitor"
	@echo "make -j test              run the tests, on the PC and in niceemu"
	@echo "make -j cycles            estimate the cycles of the drive's slowest frames on a board"
	@echo "make play                 drive in a window of niceemu, in real time; it needs a"
	@echo "                          nice_cpu of V4.2, and make emu"
	@echo "make emu                  build niceemu with its window, for make play"
	@echo "make load PORT=DEVICE     load the game into the board under its monitor, and start it;"
	@echo "                          ETH=IP reaches the board over its Ethernet"
	@echo "make board-test ETH=IP    the drive on the board, for 10 minutes, and the game's keys;"
	@echo "                          PORT=DEVICE reaches it over its UART"
	@echo "make record               record tests/drive.keys anew, after a change of the handling"
	@echo "make clean                delete build/"

all: $(BUILD)/car.bin $(BUILD)/CAR.BIN

$(BUILD):
	mkdir -p $@

$(BUILD)/track_first.h: $(TRACK) tools/track.py | $(BUILD)
	$(PYTHON) tools/track.py $< --header $@ --map $(BUILD)/track_first.png
$(BUILD)/tables_%.h: tools/tables.py | $(BUILD)
	$(PYTHON) $< $* > $@
$(BUILD)/glyphs.h: tools/tables.py | $(BUILD)
	$(PYTHON) $< glyphs > $@
$(BUILD)/gauges.h: tools/tables.py | $(BUILD)
	$(PYTHON) $< gauges > $@
$(BUILD)/car_art.h: tools/art.py art/car.py | $(BUILD)
	$(PYTHON) $< --header $@ --sheet $(BUILD)/car.png
$(BUILD)/roadside_art.h: tools/art.py art/roadside.py | $(BUILD)
	$(PYTHON) $< --roadside $@
$(BUILD)/drive.h: tests/drive.keys tools/drive.py | $(BUILD)
	$(PYTHON) tools/drive.py header $< > $@

$(BUILD)/car.bin: src/main.c $(GAME) $(HEADERS)
	$(NICEBUILD) -o $@ src/main.c $(GAME)
$(BUILD)/CAR.BIN: src/main.c $(GAME) $(HEADERS)
	$(NICEBUILD) --monitor -D MONITOR -I $(NICEMON)/monitor --asm $(NICEMON)/monitor/mon.nasm \
	  -o $@ src/main.c $(GAME)
$(BUILD)/report.bin: src/main.c $(GAME) $(HEADERS)
	$(NICEBUILD) -D REPORT -o $@ src/main.c $(GAME)
$(BUILD)/driven.bin: src/main.c tests/drive_keys.h $(BUILD)/drive.h $(GAME) $(HEADERS)
	$(NICEBUILD) --monitor -D MONITOR -D DRIVEN -I tests -I $(NICEMON)/monitor \
	  --asm $(NICEMON)/monitor/mon.nasm -o $@ src/main.c $(GAME)
$(BUILD)/replay.bin: tests/replay.c tests/drive_keys.h $(BUILD)/drive.h $(GAME) $(HEADERS)
	$(NICEBUILD) -o $@ tests/replay.c $(GAME)

PC = $(CC) -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover -I src -I $(BUILD)
$(BUILD)/replay: tests/replay.c tests/drive_keys.h $(BUILD)/drive.h $(GAME) $(HEADERS)
	$(PC) -o $@ tests/replay.c $(GAME) -lm
$(BUILD)/physics: tests/physics.c $(GAME) $(HEADERS)
	$(PC) -o $@ tests/physics.c $(GAME) -lm
$(BUILD)/sprites: tests/sprites.c tests/drive_keys.h $(BUILD)/drive.h $(GAME) $(HEADERS)
	$(PC) -o $@ tests/sprites.c $(GAME) -lm

include tests/tests.mk

emu:
	cd $(NICE_CPU)/emulator && zig build -Doptimize=ReleaseSafe -Dwindow \
	  --cache-dir $(CURDIR)/$(BUILD)/emu/cache -p $(CURDIR)/$(BUILD)/emu

play: $(BUILD)/car.bin
	@test -x $(BUILD)/emu/bin/niceemu || { echo "make emu builds the window first"; exit 1; }
	$(BUILD)/emu/bin/niceemu --window --step-rate $(PLAY_RATE) --speed $(PLAY_RATE) $<

load: $(BUILD)/CAR.BIN
	$(PYTHON) $(NICEMON)/tools/nicemon.py load $(BOARDLINK) --monitor $<

# The driver of tests/replay.c drives, and what it does is the drive.
record: $(BUILD)/replay
	echo a | $(BUILD)/replay > $(BUILD)/drive.new
	mv $(BUILD)/drive.new tests/drive.keys

clean:
	rm -rf $(BUILD)
