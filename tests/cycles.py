#!/usr/bin/env python3
"""Estimates the cycles on a board of the slowest frames of the recorded drive.

    python3 cycles.py EMU PIPECYCLES.py BUILD

It runs frames all along the drive in the emulator, picks the slowest by their
steps, and puts the traces of these through nice_cpu's model of the core. It
fails if one takes more than 80 % of a frame of the display.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

EVERY = 40        # steps between two frames that are tried
TRACED = 4        # how many of the slowest go through the model
FRAME = 100e6 / 60
LIMIT = 0.80

emu, model, build = sys.argv[1:]
program = os.path.join(build, "replay.bin")


def words(first, count, step):
    r = subprocess.run([os.path.join(build, "replay")], input=f"d {first} {count} {step}\n",
                       capture_output=True, text=True, check=True)
    return r.stdout.splitlines()


def write(n, state):
    path = os.path.join(build, f"cycles{n}.in")
    with open(path, "w", encoding="ascii") as f:
        f.write(f"c {state}\n")
    return path


def steps(job):
    n, state = job
    r = subprocess.run([emu, "--input", write(n, state), program],
                       capture_output=True, text=True, check=True)
    return int(re.search(r"after (\d+) steps", r.stdout + r.stderr).group(1)), n, state


def cycles(job):
    _, n, state = job
    with subprocess.Popen([emu, "--trace", "--input", write(n, state), program],
                          stdout=subprocess.PIPE) as trace:
        r = subprocess.run([sys.executable, model, "--phases", "3", "--bin", program, "/dev/stdin"],
                           stdin=trace.stdout, capture_output=True, text=True, check=True)
    return n, [int(c) for c in re.findall(r"^  phase\d\s+\d+\s+(\d+)", r.stdout, re.M)]


def main():
    states = list(enumerate(words(1, 10**6, EVERY)))
    with ThreadPoolExecutor(max_workers=max(1, min(8, (os.cpu_count() or 2) // 2))) as pool:
        slowest = sorted(pool.map(steps, states), reverse=True)[:TRACED]
        worst = 0
        for n, (step, draw, show) in pool.map(cycles, slowest):
            part = (step + draw + show) / FRAME
            worst = max(worst, part)
            print(f"step {1 + n * EVERY}: physics {step}, drawing {draw}, sprites and copy {show} "
                  f"cycles: {100 * part:.1f} % of a frame")
    print(f"{'PASS' if worst <= LIMIT else 'FAIL'} the slowest of {len(states)} frames takes "
          f"{100 * worst:.1f} %, and may take {100 * LIMIT:.0f} %")
    sys.exit(worst > LIMIT)


main()
