"""Test that a mask of sprites hides cars and trees behind a crest, in the
high-resolution mode: 640x512 pixels of 16 colors, and sprites of 4 bits a pixel
with palettes of their own. The scene is that of crest.py.

Usage: NICE_CPU=<a clone of nice_cpu, with the emulator built> python3 crest3.py [DIR]

Writes crest3_without_mask.png and crest3_with_mask.png, the frames of niceemu,
and into DIR, or a new folder, the two programs as .bin files at address 0, for
nicemon.py load on a board. The mask is magenta, so it shows where it fails.

A third program there, crest3_blink.bin, is for the display of a board. Every
2 seconds it goes on to the next of: the mask, no mask, and the mask in front
of the picture, a magenta band of 64 rows from the crest down.
"""
import os, subprocess, sys, tempfile
from hills import *
P = os.environ.get('NICE_CPU') or sys.exit(__doc__)
EMU = P + '/emulator/zig-out/bin/niceemu'
DIR = (sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()).rstrip('/') + '/'

hz = 118
b = Image.new('RGB', (W, 256))
b.paste(sky([(0, hx('2a6fd0')), (.6, hx('7fbcf0')), (1, hx('d6ecf6'))], hz + 4))
ridge(ImageDraw.Draw(b), hz - 18, 14, (122, 152, 190), 5, lit=(156, 182, 212))
v = View(256, hz, DAY, lambda z: 0, prof([(0, .04), (6, .05), (14, .17), (20, .17), (27, -.2), (400, -.2)]),
         camx=0, pos=5, back=b)
crest = 2 * int(v.top)  # the row of the grid

# The picture: each pixel of the draft twice each way, in 16 colors
q = Image.fromarray(np.repeat(np.repeat(v.a, 2, 0), 2, 1)).quantize(16, dither=0)
ix = np.array(q).astype(np.uint32)
pal = np.array(q.getpalette()[:48]).reshape(-1, 3).astype(int)
# Color 0 is not foreground, so none of it may be under the mask. It becomes
# the color with the most pixels of those above the crest alone.
free = [c for c in range(16) if (ix[:crest] == c).any() and not (ix[crest:] == c).any()]
c0 = max(free, key=lambda c: (ix == c).sum())
swap = np.arange(16); swap[[0, c0]] = c0, 0
ix = swap[ix]; pal[[0, c0]] = pal[[c0, 0]]
picture = [int(sum(int(r[8 * w + k]) << 4 * k for k in range(8))) for r in ix for w in range(80)]
print('crest row %d, color 0 down to row %d' % (crest, np.nonzero((ix == 0).any(1))[0].max()))

def spr(im, w):
    h = int(w * im.height / im.width); p = np.array(im.resize((w, h), Image.BOX))
    c = np.zeros((32, 32, 4), np.uint8); c[32 - h:, (32 - w) // 2:(32 - w) // 2 + w] = p
    return c

def enc(s):
    """The 128 words of a bitmap, the leftmost pixel in bits 31..28, and its 16 colors."""
    m = s[..., 3] >= 120
    p = Image.fromarray(np.ascontiguousarray(s[..., :3][m]).reshape(1, -1, 3)).quantize(15, dither=0)
    o = np.zeros((32, 32), np.uint32); o[m] = np.array(p).ravel() + 1
    c = (p.getpalette()[:45] + [0] * 45)[:45]
    return ([int(sum(int(o[r, 8 * w + k]) << (28 - 4 * k) for k in range(8))) for r in range(32) for w in range(4)],
            [0] + [c[i] << 16 | c[i + 1] << 8 | c[i + 2] for i in range(0, 45, 3)])

near, far, tre = (enc(spr(car(Yl), 32)), enc(spr(car(Bl), 30)),
                  enc(spr(tree(1, ((34, 84, 40), (52, 116, 48), (92, 156, 62))), 26)))
solid = ([0x11111111] * 128, [0, 0xFF00FF] + [0] * 14)
bitmaps = near[0] + far[0] + tre[0] + solid[0]  # 0 to 3
SHOW, BEHIND, TWICE = 1 << 31, 1 << 12, 3 << 10
def wait(frames):
    """Waits for the frame counter to count that many times."""
    return (f"                MOVE    R5, {frames}\n:               MOVE    R3, @0xFFFFFF10\n"
            "WAIT{0}\n                MOVE    R4, @0xFFFFFF10\n                SUB[M]  R0, R4, R3\n"
            "        ?Z      JMP     WAIT{0}\n                SUB[M]  R5, R5, 1\n        ?!Z     JMP     :-\n")

def blink():
    """Gives the 10 sprites of the mask each of three control words in turn, for 2 seconds."""
    a = "LOOP\n"
    for k, c in enumerate((SHOW | TWICE | BEHIND | 3, TWICE | BEHIND | 3, SHOW | TWICE | 3)):
        a += (f"                MOVE    R7, 0x{c:X}\n                MOVE    R1, 0xFFFD0003\n"
              "                MOVE    R5, 10\n:               MOVE    @R1++, R7\n"
              "                ADD     R1, R1, 1\n                SUB[M]  R5, R5, 1\n"
              "        ?!Z     JMP     :-\n") + wait(120).format(k)
    return a + "                JMP     LOOP\n"

for name, mask in (('crest3_without_mask', 0), ('crest3_with_mask', 1), ('crest3_blink', 2)):
    sp = [0] * 256; pals = [0] * (16 * 14)
    def put_(n, x, y, bitmap, colors, flags=0):
        sp[2 * n:2 * n + 2] = [(y & 0xffff) << 16 | (x & 0xffff), SHOW | TWICE | flags | bitmap]
        pals[16 * n:16 * n + 16] = colors
    put_(0, 380, crest - 28, 0, near[1])                 # a car in front of the crest
    if mask:
        for i in range(10):                              # the mask: solid, behind the foreground
            put_(1 + i, 64 * i, crest, 3, solid[1], BEHIND)
    put_(11, 270, crest - 40, 1, far[1])                 # beyond the crest: a car and two trees
    put_(12, 352, crest - 46, 2, tre[1])
    put_(13, 168, crest - 36, 2, tre[1])
    T = [(0xFFFF0000, picture), (0xFFFD2000, [int(r << 16 | g << 8 | k) for r, g, k in pal]),
         (0xFFFD4000, bitmaps), (0xFFFD1000, pals), (0xFFFD0000, sp)]
    a = ''; d = ''
    for i, (ad, ws) in enumerate(T):
        a += (f"                MOVE    R1, 0x{ad:X}\n                MOVE    R2, T{i}\n"
              f"                MOVE    R5, {len(ws)}\n:               MOVE    @R1++, @R2++\n"
              f"                SUB[M]  R5, R5, 1\n        ?!Z     JMP     :-\n")
        d += f"T{i}\n" + ''.join('                .DAT   ' + ', '.join(f'0x{x:X}' for x in ws[k:k + 8]) + '\n'
                                 for k in range(0, len(ws), 8))
    a += "                MOVE    @0xFFFFFF80, 0\n                MOVE    @0xFFFFFF87, 0x103\n"
    a += blink() if mask == 2 else "                HALT\n"
    open(DIR + name + '.nasm', 'w').write(a + d)
    subprocess.run([sys.executable, P + '/assembler/niceasm.py', '-o', DIR + name + '.bin', DIR + name + '.nasm'],
                   check=True)
    if mask == 2:  # it runs on and on, and is tested by its frames: niceemu --step-time --frames
        print(DIR + name + '.bin')
        continue
    r = subprocess.run([EMU, '-n', '5000000', '--snap', name + '.png', DIR + name + '.bin'],
                       capture_output=True, text=True)
    print(DIR + name + '.bin', r.returncode, (r.stdout + r.stderr).splitlines()[:1])
