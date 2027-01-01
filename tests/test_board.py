#!/usr/bin/env python3
"""Plays the recorded drive on a board, under its monitor, for some seconds: each
second ends in the state of the PC, and no frame is missed.

    python3 test_board.py --eth HOST | --port DEVICE NICEMON DRIVEN.BIN STATE.PC SECONDS
    python3 test_board.py --emu EMU --rom ROM NICEMON DRIVEN.BIN STATE.PC SECONDS

The second form tries the same in niceemu, without the count of frames missed.
"""
import argparse
import os
import re
import signal
import subprocess
import sys
import time


def main():
    p = argparse.ArgumentParser()
    for option in ("--eth", "--port", "--emu", "--rom"):
        p.add_argument(option)
    for name in ("nicemon", "program", "states"):
        p.add_argument(name)
    p.add_argument("seconds", type=int)
    a = p.parse_args()
    server = None
    if a.emu:
        server = subprocess.Popen([a.emu, "--link", "0"], stdout=subprocess.DEVNULL,
                                  stderr=subprocess.PIPE, text=True)
        port = re.search(r"port (\d+)", server.stderr.readline()).group(1)
        where = ["--tcp", port, "--rom", a.rom]
    else:
        where = ["--eth", a.eth] if a.eth else ["--port", a.port]
    begin = time.monotonic()
    try:
        # The program returns to the monitor, which runs on, so the tool is stopped
        # after the last line, and not at its timeout.
        with subprocess.Popen([sys.executable, "-u", os.path.join(a.nicemon, "tools", "nicemon.py"), "run", *where,
                               "--monitor", "--timeout", str(a.seconds + 120), a.program],
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) as r:
            r.stdin.write(f"{a.seconds}\n")
            r.stdin.close()
            out = ""
            for line in r.stdout:
                out += line
                if "frames missed" in line:
                    r.send_signal(signal.SIGINT)
                    break
            took = time.monotonic() - begin
    finally:
        if server:
            server.terminate()
            server.wait()

    with open(a.states, encoding="ascii") as f:
        pc = re.findall(r"^state \d+: (\w+)", f.read(), re.M)
    got = re.findall(r"state \d+: ([0-9A-F]{8})", out)
    wrong = [i + 1 for i, h in enumerate(got) if h != pc[i % len(pc)]]
    end = re.search(r"(\d+) steps, (\d+) frames missed.*", out)
    if not end:
        print(f"FAIL the drive did not end, with status {r.returncode}:\n{out[-1600:]}")
        sys.exit(1)
    same = len(got) == a.seconds and not wrong
    print("PASS" if same else "FAIL", f"the drive's state is that of the PC at {len(got) - len(wrong)} "
          f"of {a.seconds} seconds" + (f", first wrong at {wrong[0]}" if wrong else ""))
    smooth = a.emu or (int(end[2]) == 0 and int(end[1]) == a.seconds * 60)
    if not a.emu:
        print("PASS" if smooth else "FAIL", f"{end[0].strip()}, in {took:.0f} s with the loading")
    sys.exit(not (same and smooth))


main()
