#!/usr/bin/env python3
"""Runs the game under the monitor's ROM in niceemu, over the debug link: it
starts, a key held drives the car, and Esc goes back to BASIC, on a clean screen.

    python3 test_monitor.py EMU NICEMON ROM CAR.BIN
    python3 test_monitor.py --eth HOST | --port DEVICE NICEMON CAR.BIN

The second form runs it on a board instead, under the board's own ROM.
"""
import os
import re
import subprocess
import sys
import time

if sys.argv[1] in ("--eth", "--port"):
    board, (nicemon, program) = sys.argv[1:3], sys.argv[3:]
else:
    board, (emu, nicemon, rom, program) = None, sys.argv[1:]
tool = os.path.join(nicemon, "tools", "nicemon.py")
failed = 0


def check(ok, what):
    global failed
    failed += not ok
    print("PASS" if ok else "FAIL", what)


def link(at_board, *commands):
    """Gives commands to the debugger while the core is paused, and returns
    the words that it read, by their addresses."""
    text = "\n".join(("pause",) + commands + ("go", "q", ""))
    r = subprocess.run([sys.executable, tool, "mon", *at_board], input=text,
                       capture_output=True, text=True, timeout=30, check=True)
    words = {}
    for at, row in re.findall(r"\b([0-9a-f]{8}): ((?:[0-9a-f]{8} ?)+)", r.stdout):
        for i, w in enumerate(row.split()):
            words[int(at, 16) + i] = int(w, 16)
    return words


def until(what, found):
    """Asks found, which returns a truth once it is so, for 20 s at most."""
    end = time.monotonic() + 20
    while not (r := found()) and time.monotonic() < end:
        time.sleep(0.3)
    check(bool(r), what)
    return r


def main():
    server, port, own = None, board, []
    try:
        if not board:
            server = subprocess.Popen([emu, "--link", "0"], stdout=subprocess.DEVNULL,
                                      stderr=subprocess.PIPE, text=True)
            port = ["--tcp", re.search(r"port (\d+)", server.stderr.readline()).group(1)]
            own = ["--rom", rom]
        subprocess.run([sys.executable, tool, "load", *port, "--monitor", *own, program],
                       capture_output=True, timeout=120, check=True)
        until("the game shows its picture and the car",
              lambda: (w := link(port, "r 0xFFFFFF87 1", "r 0xFFFD0001 1")).get(0xFFFFFF87) == 0x103
              and w[0xFFFD0001] >> 31)
        # The speed's digits, at columns 552 to 599 of row 434, change as it drives
        speed = ("r 0x%X 6" % (0xFFFF0000 + 434 * 80 + 69),)
        rest = link(port, *speed)
        # niceemu releases the keys at each new connection, so every look at the
        # speed holds Cursor up again, for the time until the next one.
        until("Cursor up drives", lambda: link(port, *speed, "w 0xFFFC0002 0x00040000") != rest)
        link(port, "w 0xFFFC0002 0", "w 0xFFFC0001 0x200")  # Esc

        def ready():
            w = link(port, "r 0xFFFFFF87 1", "r 0xFFFF0000 2560")
            text = "".join(chr(w[0xFFFF0000 + i] & 127) for i in range(2560))
            return w if w[0xFFFFFF87] == 0 and "READY." in text else None

        w = until("Esc goes back to BASIC", ready)
        link(port, "w 0xFFFC0001 0")
        if w:
            # A word of the text is a character of 8 bits, in the monitor's colors
            odd = sum((w[0xFFFF0000 + i] & 0xFF) not in range(32, 127) for i in range(2560))
            check(odd == 0, f"nothing of the picture is left in the text: {odd} words")
    finally:
        if server:
            server.terminate()
            server.wait()
        else:
            # A board keeps the keys that the link holds
            link(port, "w 0xFFFC0001 0", "w 0xFFFC0002 0")
    sys.exit(failed != 0)


main()
