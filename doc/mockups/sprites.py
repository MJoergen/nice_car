"""Count the sprites and the sprite images that the drafts of mock.py would take.

Usage: python3 sprites.py

An object is cut into tiles of 32x32 pixels of a sprite. The drafts are 320x256
pixels, so a tile is 32x32 of theirs when the sprites are magnified by two, and
16x16 when a sprite has the pixels of the 640x512 picture. For each, it prints
the sprites, the tiles on the screen, and the images, the tiles of each object
at each size once. It writes no picture.

It also counts the sprites of any size of nice_cpu#267, where an object is cut
into the fewest tiles of up to 127 pixels of the picture, so that an image is
shown at up to four times its size: the sprites, and the most columns that the
sprites of one row of a view have together, which that issue limits.
"""
import math

import mock
from mock import *

count = {}  # for each size of a tile: the sprites, and the tiles of each object and size
free = []   # with tiles of any size: the sprites, and for each view the columns of its rows
draw = mock.put

def edges(n):
    k = math.ceil(n / 127)
    return [round(i * n / k) for i in range(k + 1)]

def put(s, sp, x, y, w, h, fog=0, clip=999, shadow=False):
    m = np.array(sp.resize((w, h), Image.BOX if w < sp.width else 0))[..., 3] >= 120
    for t, c in count.items():
        tiles = [(u, v) for v in range(0, h, t) for u in range(0, w, t) if m[v:v + t, u:u + t].any()]
        c[0] += sum(0 <= x + u + t - 1 and x + u < W and y + v < min(s.h, clip) for u, v in tiles)
        c[1][id(sp), w, h] = len(tiles)
    ex, ey = edges(2 * w), edges(2 * h)  # in pixels of the picture, twice the draft's
    rows = free[1].setdefault(s, np.zeros(2 * s.h, int))
    for v0, v1 in zip(ey, ey[1:]):
        for u0, u1 in zip(ex, ex[1:]):
            if (m[v0 // 2:(v1 + 1) // 2, u0 // 2:(u1 + 1) // 2].any() and 0 < 2 * x + u1 and 2 * x + u0 < 2 * W
                    and 0 < 2 * y + v1 and y + v0 // 2 < min(s.h, clip)):
                free[0] += 1
                rows[max(2 * y + v0, 0):2 * y + v1] += u1 - u0
    draw(s, sp, x, y, w, h, fog, clip, shadow)

mock.put = put
for f, name in ((mock.day, '1_day_race'), (mock.night, '2_night_pursuit'), (mock.split, '3_dusk_split_screen')):
    count = {32: [0, {}], 16: [0, {}]}
    free = [0, {}]
    f()
    print(name, *('- %s: %d sprites, %d images' % (('magnified', 'at the picture\'s size')[t == 16], c[0],
                                                    sum(c[1].values())) for t, c in count.items()),
          '- at any size: %d sprites, %d columns on a row' % (free[0], max(r.max() for r in free[1].values())))
