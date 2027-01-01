#include "track.h"
#include "tables_math.h"
#include "track_first.h"

const Track track_first = {
    track_segments, TRACK_COUNT, track_things, track_first_thing, track_checks, TRACK_CHECKS,
    track_map, track_dots,
};

Fix fix_sin(Angle a)
{
    unsigned i = a >> 22;
    Fix part = (Fix)(a >> 6 & 0xFFFF);
    return sine_table[i] + fix_mul(sine_table[i + 1] - sine_table[i], part);
}

Fix fix_cos(Angle a) { return fix_sin(a + 0x40000000u); }

void track_find(const Track *t, Place *p, Fix x, Fix y)
{
    int way = 0; // between two segments of a bend it could go back and forth
    for (int i = 0; i < 16; i++) {
        const Segment *s = &t->segments[p->seg];
        Fix dx = x - s->x, dy = y - s->y;
        p->along = fix_mul(dx, s->sin) + fix_mul(dy, s->cos);
        p->across = fix_mul(dx, s->cos) - fix_mul(dy, s->sin);
        int next = p->along < 0 ? -1 : p->along >= FIX(SEG) ? 1 : 0;
        if (next == 0 || next == -way)
            break;
        way = next;
        p->seg = track_step(t, p->seg, way);
    }
    p->along = fix_clamp(p->along, 0, FIX(SEG) - 1);
}

Fix track_slope(const Track *t, const Place *p)
{
    return (t->segments[track_step(t, p->seg, 1)].height - t->segments[p->seg].height) / SEG;
}

Fix track_height(const Track *t, const Place *p)
{
    return t->segments[p->seg].height + fix_mul(track_slope(t, p), p->along);
}
