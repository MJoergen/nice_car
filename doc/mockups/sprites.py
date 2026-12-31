"""Count the sprites and the sprite images that the drafts of mock.py would take.

Usage: python3 sprites.py

An object is cut into tiles of 32x32 pixels of a sprite. The drafts are 320x256
pixels, so a tile is 32x32 of theirs when the sprites are magnified by two, and
16x16 when a sprite has the pixels of the 640x512 picture. For each, it prints
the sprites, the tiles on the screen, and the images, the tiles of each object
at each size once. It writes no picture.
"""
import mock
from mock import *

count = {}  # for each size of a tile: the sprites, and the tiles of each object and size
draw = mock.put

def put(s, sp, x, y, w, h, fog=0, clip=999, shadow=False):
    m = np.array(sp.resize((w, h), Image.BOX if w < sp.width else 0))[..., 3] >= 120
    for t, c in count.items():
        tiles = [(u, v) for v in range(0, h, t) for u in range(0, w, t) if m[v:v + t, u:u + t].any()]
        c[0] += sum(0 <= x + u + t - 1 and x + u < W and y + v < min(s.h, clip) for u, v in tiles)
        c[1][id(sp), w, h] = len(tiles)
    draw(s, sp, x, y, w, h, fog, clip, shadow)

mock.put = put
for f, name in ((mock.day, '1_day_race'), (mock.night, '2_night_pursuit'), (mock.split, '3_dusk_split_screen')):
    count = {32: [0, {}], 16: [0, {}]}
    f()
    print(name, *('- %s: %d sprites, %d images' % (('magnified', 'at the picture\'s size')[t == 16], c[0],
                                                    sum(c[1].values())) for t, c in count.items()))
