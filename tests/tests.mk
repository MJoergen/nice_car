# The tests of make test. They do not depend on each other, so make -j runs
# them at the same time.

# The pictures: 32 along the drive, in 4 parts
PARTS = 1 2 3 4
# The parts of the drive that the game itself plays, with keys held down: from
# these steps, whole seconds, this many steps. The second has a hit, and
# the last the handbrake and the grass.
STARTS = 0 2760 8400
PLAYED = 840

ROM = $(NICEMON)/build/rom.bin

.PHONY: test-monitor test-driven test-track test-physics test-sprites test-state $(STARTS:%=test-game-%) $(PARTS:%=test-pictures-%)

test: test-monitor test-driven test-track test-physics test-sprites test-state $(STARTS:%=test-game-%) $(PARTS:%=test-pictures-%)
	@echo "all tests passed"

test-track:
	@$(PYTHON) tests/test_track.py

test-physics: $(BUILD)/physics
	@$(BUILD)/physics

# What the sprites and their masks show, for every fifth frame of the drive
test-sprites: $(BUILD)/sprites
	@$(BUILD)/sprites 0 1

$(BUILD)/state.pc: $(BUILD)/replay
	@echo s | $(BUILD)/replay > $@

# The same state on the PC and in niceemu at each second of the drive
test-state: $(BUILD)/state.pc $(BUILD)/replay.bin
	@echo s > $(BUILD)/state.in
	@$(EMU) --input $(BUILD)/state.in $(BUILD)/replay.bin > $(BUILD)/state.all
	@head -n $$(wc -l < $<) $(BUILD)/state.all | cmp - $<
	@test $$(grep -c '^state' $<) -gt 100
	@echo "PASS the state of the drive is that of the PC at each of $$(grep -c '^state' $<) seconds"

$(PARTS:%=test-pictures-%): test-pictures-%: $(BUILD)/replay $(BUILD)/replay.bin
	@echo "p $$(($* * 270)) 8 1100" > $(BUILD)/pictures$*.in
	@$(BUILD)/replay < $(BUILD)/pictures$*.in > $(BUILD)/pictures$*.pc
	@$(EMU) --input $(BUILD)/pictures$*.in $(BUILD)/replay.bin > $(BUILD)/pictures$*.all
	@test $$(wc -l < $(BUILD)/pictures$*.pc) -eq 8
	@head -n 8 $(BUILD)/pictures$*.all | cmp - $(BUILD)/pictures$*.pc
	@echo "PASS 8 pictures of the drive are those of the PC, part $*"

# The game itself, at a board's steps a second, with the drive's keys held:
# the states are those of the PC, and no frame is missed.
$(STARTS:%=test-game-%): test-game-%: $(BUILD)/report.bin $(BUILD)/state.pc tests/drive.keys
	@$(PYTHON) tools/drive.py keys tests/drive.keys $* $(PLAYED) > $(BUILD)/game$*.keys
	@if [ $* = 0 ]; then echo; else echo "d $* 1 1" | $(BUILD)/replay; fi > $(BUILD)/game$*.in
	@$(EMU) --step-rate $(RATE) --sprites --keys $(BUILD)/game$*.keys --input $(BUILD)/game$*.in \
	  $(BUILD)/report.bin > $(BUILD)/game$*.all
	@grep -o '^state.*' $(BUILD)/game$*.all | sed 's/.*: //' > $(BUILD)/game$*.states
	@test $$(wc -l < $(BUILD)/game$*.states) -eq $$(($(PLAYED) / 60))
	@grep '^state' $(BUILD)/state.pc | sed 's/.*: //' | tail -n +$$(($* / 60 + 1)) | \
	  head -n $$(($(PLAYED) / 60)) | cmp - $(BUILD)/game$*.states
	@grep -q '^$(PLAYED) steps, 0 frames missed' $(BUILD)/game$*.all
	@columns=$$(sed -n 's/^Sprites: \([0-9]*\) columns.*/\1/p' $(BUILD)/game$*.all); \
	  test $${columns:-9999} -le 2048 || { echo "FAIL $$columns columns of sprites on a row"; exit 1; }
	@echo "PASS the game from step $*: $$(grep -a '^$(PLAYED) steps' $(BUILD)/game$*.all), $$(grep '^Sprites' $(BUILD)/game$*.all)"

# The game for the board, under the monitor of the ROM, in niceemu
test-monitor: $(BUILD)/CAR.BIN
	@test -e $(ROM) || { echo "FAIL no $(ROM), which NiceMonMEGA65's make builds"; exit 1; }
	@$(PYTHON) tests/test_monitor.py $(EMU) $(NICEMON) $(ROM) $<

# What make board-test runs, for some seconds and in niceemu, whose frames
# missed do not count, as it does not keep a board's pace here
test-driven: $(BUILD)/driven.bin $(BUILD)/state.pc
	@$(PYTHON) tests/test_board.py --emu $(EMU) --rom $(ROM) $(NICEMON) $< $(BUILD)/state.pc 2

# On a board: the drive, for 10 minutes, and then the game with its keys. It
# replaces the program that runs there, and leaves the card alone.
BOARD_SECONDS ?= 600
board-test: $(BUILD)/driven.bin $(BUILD)/CAR.BIN $(BUILD)/state.pc
	@$(PYTHON) tests/test_board.py $(BOARDLINK) $(NICEMON) $< $(BUILD)/state.pc $(BOARD_SECONDS)
	@$(PYTHON) tests/test_monitor.py $(BOARDLINK) $(NICEMON) $(BUILD)/CAR.BIN

cycles: $(BUILD)/replay $(BUILD)/replay.bin
	@$(PYTHON) tests/cycles.py $(EMU) $(NICE_CPU)/bench/pipecycles.py $(BUILD)
