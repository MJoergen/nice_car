// A prototype of true 3D in software: what does a scene of textured
// polygons cost, and how much of it would hardware that draws spans of
// pixels take away? See README.md.
//
// The track is a line through the world, with curves and hills. Each of its
// segments has a road, two shoulders, the grass, and two barriers, and some
// have a building. Three cars of some 30 polygons drive on it, and the
// camera follows the first. The segments are drawn from far to near, so no
// depth buffer is needed.
//
// A frame has these phases, each measured on its own:
//   transform  the corners into the camera's space, and onto the screen
//   setup      the polygons: culled, clipped at the near plane, and listed
//   edges      the edges stepped from row to row, and each span of pixels
//              written as the 5 words of a command, and no pixel drawn:
//              what a span engine in hardware would leave to the processor
//   textured   the edges, and the spans drawn in software with textures
//   flat       the edges, and the spans drawn in software in one color
//   copy       the picture to the screen
//
// The textures are right in perspective at both ends of a span, and linear
// between them. That is exact on the ground, as the camera does not roll,
// and an approximation on the walls.
//
// All of it is in integers, so a picture is the same everywhere. The console
// gives a line of up to five numbers: the frames, whether to wait for the
// frame counter before each copy, the distance to drive from one frame to
// the next in 1/256 m, the number of the first frame, and 1 for flat
// polygons in place of textures, for a run with a wait. An empty line gives
// 4 frames far apart, and no wait. 0 frames with a wait runs on and on.

// Built with PORT, it draws the textures with the texture port (port.h), and
// the phases are transform, setup, draw, and copy. With HIRES too, the
// picture is 640 by 512 pixels of 16 colors, dithered. With SOLID as well, it
// leaves the port alone, and draws every polygon in one color: true 3D in the
// high-resolution mode on a system without the port.

#define MOST 64 // the most frames of a run that measures, a lap
#include "common.h"
#ifdef HIRES
#include "dither.h"
#endif
#ifdef PORT
#include "port.h"
#endif

#define FOCAL (W / 2) // the focal length in pixels: 90 degrees across
#define HORIZON (H * 13 / 32) // the row of the horizon
#define ROW (W / PACK * 4) // the bytes of a row
#define M 256 // a meter
#define NEAR (2 * M) // the near plane
#define SEG (8 * M) // the length of a segment
#define TRACK 256 // the segments of the track, a power of 2
#define VIEW 48 // the segments drawn
#define RING 8 // the corners at each end of a segment
#define BEHIND (7 * M) // the camera behind the first car
#define EYE 640 // and its height over the road, 2.5 m
#define CARS 3
#define MAXV 9 // the most corners of a polygon after the clip
#define MAXP 600 // the most polygons of a frame

// The palette has 32 colors at 8 levels of haze: the number of a pixel is
// the color and the level times 32, so the haze is an OR.
enum {
    SKY, G0, G1, G2, G3, A0, A1, A2, WHITE, RED, C0, C1, C2, B0, B1, B2, WIN, LIT, ROOF,
    P0, P1, P2, P3, Q0, Q1, Q2, Q3, GLASS, GLASS2, TIRE, LAMP, YELLOW, BASES
};
#ifndef HIRES
static const uint32_t base_colors[BASES] = {
    0x2860B8, 0x2C7A28, 0x348A30, 0x3C9636, 0x286E26, 0x5C5C60, 0x646468, 0x6C6C70,
    0xF0F0F0, 0xC82020, 0x9A9A96, 0xAAAAA6, 0x868682, 0x9C5038, 0xB06048, 0xC8B8A0,
    0x304058, 0xE8D880, 0x504848, 0x700C10, 0x981418, 0xC01C20, 0xE03030, 0x0C2C70,
    0x143C98, 0x2050C0, 0x3870E0, 0x203040, 0x406080, 0x181818, 0xFF6040, 0xF0D020,
};
#define HAZE_COLOR 0xB8D0E8
#endif

// The textures, 64 by 64 texels of a base color
enum { FLAT, T_ROAD, T_GRASS, T_SHOULDER, T_WALL, T_HOUSE, TEXTURES };
static uint8_t tex[TEXTURES][64 * 64];

typedef struct { int32_t x, y, z; } vec; // in the world, 1/256 m
// A corner in the camera's space; on the screen, in Q16 pixels, and 2^32 / z,
// if it is not in front of the near plane; and the sides of the view that it
// is outside of
typedef struct { int32_t x, y, z, sx, sy, iz; int code; } corner;
// A corner of a polygon to draw: its place, 1 / z, and u / z and v / z
typedef struct { int32_t x, y, iz, uz, vz; } point;
typedef struct { int n, tex, color; point p[MAXV]; } poly;

static int32_t sintab[4096]; // sin of 2πa/4096, in Q13
static int32_t recip[W + 1]; // 65536 / n
static vec line[TRACK + 1]; // the middle of the road
static int32_t heading[TRACK + 1];
static vec ring[TRACK + 1][RING];
static vec house[TRACK / 4][8];

static corner rings[VIEW + 1][RING], houses[VIEW / 4 + 2][8];
static poly polys[MAXP];
static int npolys;
static struct { int corners, polys, triangles, spans, pixels; } count;

// The camera
static vec cam;
static int32_t csin, ccos;

static int32_t sine(int a) { return sintab[a & 4095]; }
static int32_t cosine(int a) { return sintab[(a + 1024) & 4095]; }

// The corners of a ring, across the road and up, in 1/256 m: the end of the
// grass, the barrier's top and foot, the edge of the road, and the same on
// the right.
static const int32_t across[RING] = {
    -45 * M, -8 * M, -8 * M, -5 * M, 5 * M, 8 * M, 8 * M, 45 * M,
};
static const int32_t up[RING] = { -M, 200, 0, 0, 0, 0, 200, -M };

// The model of a car: a body of sections from the back to the front, and a
// cabin of others on it. A section has 4 corners: left and right at its
// bottom, and right and left at its top.
#define BODY 5
#define CABIN 4
#define WHEELS 4
#define CARV ((BODY + CABIN) * 4 + WHEELS * 8)
static const int16_t sections[BODY + CABIN][5] = {
    // z, half width at the bottom, height there, half width at the top, height
    { -560, 215, 80, 200, 215 }, { -480, 230, 50, 215, 235 }, { 0, 235, 45, 220, 215 },
    { 400, 230, 50, 205, 180 }, { 560, 200, 70, 180, 130 },
    { -440, 200, 230, 150, 240 }, { -250, 205, 225, 150, 330 }, { 0, 205, 214, 150, 330 },
    { 210, 200, 200, 170, 205 },
};
static const int16_t wheels[WHEELS][2] = { { -1, -340 }, { 1, -340 }, { -1, 340 }, { 1, 340 } };
static vec car_model[CARV];
static corner cars[CARS][CARV];
static int car_seg[CARS]; // the segment of each, from the camera's

// sin in Q13, by Bhaskara I's approximation.
static int32_t bhaskara(int a)
{
    int h = a & 2047;
    uint32_t p = (uint32_t)h * (uint32_t)(2048 - h);
    int32_t s = (int32_t)(((uint64_t)p << 15) / (5242880 - p));
    return a & 2048 ? -s : s;
}

// Noise from 0 to 255.
static int noise(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int)(h >> 24);
}

static uint8_t texel(int t, int u, int v)
{
    int n = noise(u + t * 64, v);
    switch (t) {
    case T_ROAD: // u goes across the road, and v along it
        if (u == 2 || u == 3 || u == 60 || u == 61)
            return WHITE;
        if ((u == 31 || u == 32) && v < 32)
            return WHITE;
        return (uint8_t)(A0 + n % 3);
    case T_GRASS:
        return (uint8_t)(G0 + noise(u / 4 + 7, v / 4) % 3 + (n > 200));
    case T_SHOULDER: // red and white curbs beside the road, which is at u = 0
        if (u < 8)
            return (uint8_t)(v / 16 % 2 ? RED : WHITE);
        return (uint8_t)(C0 + n % 3);
    case T_WALL: // v goes up
        if (v >= 24 && v < 40)
            return (uint8_t)(u / 16 % 2 ? RED : WHITE);
        return (uint8_t)(C0 + n % 3);
    case T_HOUSE:
        if (u % 16 >= 4 && u % 16 < 12 && v % 16 >= 4 && v % 16 < 12)
            return (uint8_t)(noise(u / 16, v / 16) > 170 ? LIT : WIN);
        return (uint8_t)(v % 4 == 0 ? B2 : B0 + n % 2);
    default:
        return 0;
    }
}

static void setup(void)
{
    for (int i = 0; i < 4096; i++)
        sintab[i] = bhaskara(i);
    for (int i = 1; i <= W; i++)
        recip[i] = 65536 / i;
    for (int t = 1; t < TEXTURES; t++)
        for (int v = 0; v < 64; v++)
            for (int u = 0; u < 64; u++)
                tex[t][v * 64 + u] = texel(t, u, v);
    vec p = { 0, 0, 0 };
    int32_t a = 0;
    for (int i = 0; i <= TRACK; i++) {
        p.y = (sine(i * 64) + sine(i * 144) / 2) / 14;
        line[i] = p;
        heading[i] = a;
        int32_t s = sine(a), c = cosine(a);
        for (int k = 0; k < RING; k++) {
            ring[i][k].x = p.x + (across[k] * c >> 13);
            ring[i][k].y = p.y + up[k];
            ring[i][k].z = p.z - (across[k] * s >> 13);
        }
        p.x += SEG * s >> 13;
        p.z += SEG * c >> 13;
        a += (sine(i * 48) + sine(i * 112 + 700)) >> 9;
    }
    // A building every 4 segments, on alternate sides
    for (int i = 0; i < TRACK / 4; i++) {
        int g = i * 4 + 1;
        int32_t s = sine(heading[g]), c = cosine(heading[g]);
        int32_t in = (12 + noise(i, 1) % 8) * M, high = (5 + noise(i, 2) % 12) * M;
        for (int k = 0; k < 8; k++) {
            // The corners go around the foot, and then around the top
            int32_t x = k % 4 == 0 || k % 4 == 3 ? in : in + 12 * M;
            int32_t z = k % 4 < 2 ? 0 : 12 * M;
            if (i & 1)
                x = -x;
            house[i][k].x = line[g].x + ((x * c + z * s) >> 13);
            house[i][k].z = line[g].z + ((z * c - x * s) >> 13);
            house[i][k].y = line[g].y + (k < 4 ? -2 * M : high);
        }
    }
    for (int i = 0; i < BODY + CABIN; i++) {
        const int16_t *q = sections[i];
        car_model[i * 4] = (vec){ -q[1], q[2], q[0] };
        car_model[i * 4 + 1] = (vec){ q[1], q[2], q[0] };
        car_model[i * 4 + 2] = (vec){ q[3], q[4], q[0] };
        car_model[i * 4 + 3] = (vec){ -q[3], q[4], q[0] };
    }
    for (int i = 0; i < WHEELS; i++)
        for (int k = 0; k < 8; k++) {
            int b = 256 + k * 512; // an octagon
            car_model[(BODY + CABIN) * 4 + i * 8 + k] =
                (vec){ wheels[i][0] * 238, 85 + (cosine(b) * 85 >> 13),
                       wheels[i][1] + (sine(b) * 85 >> 13) };
        }
}

// Puts a corner in the camera's space onto the screen.
static inline void project(corner *c)
{
    c->code = (c->x < -c->z) | (c->x > c->z) << 1 | (c->z < NEAR) << 2;
    if (c->z < NEAR)
        return;
    uint32_t iz = 0xFFFFFFFFu / (uint32_t)c->z;
    c->iz = (int32_t)iz;
    c->sx = (W / 2 << 16) + (int32_t)((int64_t)(c->x * FOCAL) * iz >> 16);
    c->sy = (HORIZON << 16) - (int32_t)((int64_t)(c->y * FOCAL) * iz >> 16);
}

static inline void transform(corner *c, const vec *v)
{
    int32_t x = v->x - cam.x, z = v->z - cam.z;
    c->x = (x * ccos - z * csin) >> 13;
    c->y = v->y - cam.y;
    c->z = (x * csin + z * ccos) >> 13;
    project(c);
}

// The place and the heading at a distance along the track.
static vec place(int pos, int32_t *head)
{
    int g = pos / SEG % TRACK, f = pos % SEG;
    vec p;
    p.x = line[g].x + (line[g + 1].x - line[g].x) * f / SEG;
    p.y = line[g].y + (line[g + 1].y - line[g].y) * f / SEG;
    p.z = line[g].z + (line[g + 1].z - line[g].z) * f / SEG;
    *head = heading[g] + (heading[g + 1] - heading[g]) * f / SEG;
    return p;
}

// Phase 1: the corners of what is in view. pos is the place of the camera,
// far enough from the end of the track.
static void transform_all(int pos)
{
    static const int32_t ahead[CARS] = { BEHIND, 22 * M, 60 * M };
    static const int32_t aside[CARS] = { 0, 2 * M + 128, -2 * M - 128 };
    int32_t head;
    int base = pos / SEG;
    cam = place(pos, &head);
    cam.y += EYE;
    csin = sine(head), ccos = cosine(head);
    for (int i = 0; i <= VIEW; i++)
        for (int k = 0; k < RING; k++)
            transform(&rings[i][k], &ring[base + i][k]);
    for (int i = base / 4; i * 4 + 1 < base + VIEW; i++)
        for (int k = 0; k < 8; k++)
            transform(&houses[i - base / 4][k], &house[i][k]);
    for (int i = 0; i < CARS; i++) {
        int32_t h;
        vec p = place(pos + ahead[i], &h);
        car_seg[i] = (pos + ahead[i]) / SEG - base;
        p.x += aside[i] * cosine(h) >> 13;
        p.z -= aside[i] * sine(h) >> 13;
        p.x -= cam.x, p.y -= cam.y, p.z -= cam.z;
        int32_t x = (p.x * ccos - p.z * csin) >> 13, z = (p.x * csin + p.z * ccos) >> 13;
        int32_t s = sine(h - head), c = cosine(h - head);
        for (int k = 0; k < CARV; k++) {
            const vec *v = &car_model[k];
            corner *d = &cars[i][k];
            d->x = x + ((v->x * c + v->z * s) >> 13);
            d->y = p.y + v->y;
            d->z = z + ((v->z * c - v->x * s) >> 13);
            project(d);
        }
    }
}

// Lists a polygon of n corners, clockwise as seen from its front, unless it
// is out of view or seen from behind. u and v are those of its corners.
static void add(int n, const corner *const *c, int t, int color, const uint8_t (*uv)[2])
{
    int all = 7, any = 0;
    for (int i = 0; i < n; i++)
        all &= c[i]->code, any |= c[i]->code;
    if (all || npolys == MAXP)
        return;
    poly *q = &polys[npolys];
    point *p = q->p;
    if (!(any & 4)) {
        for (int i = 0; i < n; i++, p++) {
            p->x = c[i]->sx, p->y = c[i]->sy, p->iz = c[i]->iz;
            if (t)
                p->uz = uv[i][0] * p->iz, p->vz = uv[i][1] * p->iz;
        }
    } else { // clip it at the near plane
        for (int i = 0; i < n; i++) {
            int j = i + 1 == n ? 0 : i + 1;
            const corner *a = c[i], *b = c[j];
            if (!(a->code & 4)) {
                p->x = a->sx, p->y = a->sy, p->iz = a->iz;
                if (t)
                    p->uz = uv[i][0] * p->iz, p->vz = uv[i][1] * p->iz;
                p++;
            }
            if ((a->code ^ b->code) & 4) {
                // From the corner in front, so that the polygon on the other
                // side of the edge gets the same point
                int k = i, l = j;
                if (a->code & 4)
                    k = j, l = i;
                a = c[k], b = c[l];
                int32_t f = ((a->z - NEAR) << 12) / (a->z - b->z); // in Q12
                corner m;
                m.x = a->x + (int32_t)((int64_t)(b->x - a->x) * f >> 12);
                m.y = a->y + (int32_t)((int64_t)(b->y - a->y) * f >> 12);
                m.z = NEAR;
                project(&m);
                p->x = m.sx, p->y = m.sy, p->iz = m.iz;
                if (t) {
                    int32_t u = uv[k][0] * 4096 + (uv[l][0] - uv[k][0]) * f;
                    int32_t v = uv[k][1] * 4096 + (uv[l][1] - uv[k][1]) * f;
                    p->uz = (int32_t)((int64_t)u * m.iz >> 12);
                    p->vz = (int32_t)((int64_t)v * m.iz >> 12);
                }
                p++;
            }
        }
        n = (int)(p - q->p);
    }
    // Seen from the front, the corners go clockwise on the screen
    p = q->p;
    int32_t x1 = (p[1].x - p[0].x) >> 12, y1 = (p[1].y - p[0].y) >> 12;
    int64_t area = 0;
    for (int i = 2; i < n; i++) {
        int32_t x2 = (p[i].x - p[0].x) >> 12, y2 = (p[i].y - p[0].y) >> 12;
        area += (int64_t)x1 * y2 - (int64_t)y1 * x2;
        x1 = x2, y1 = y2;
    }
    if (area <= 0)
        return;
    q->n = n, q->tex = t, q->color = color;
    npolys++;
}

static inline void quad(const corner *a, const corner *b, const corner *c, const corner *d, int t,
                        int color, const uint8_t (*uv)[2])
{
    const corner *v[4] = { a, b, c, d };
    add(4, v, t, color, uv);
}

static void add_car(int i, int haze)
{
    static const uint8_t body[CARS] = { P0, Q0, P0 };
    const corner *v = cars[i];
    int c = body[i] | haze;
    for (int s = 0; s < BODY - 1; s++) {
        const corner *a = v + s * 4, *b = a + 4;
        quad(&b[0], &b[3], &a[3], &a[0], 0, c + 1, 0); // left
        quad(&a[1], &a[2], &b[2], &b[1], 0, c + 1, 0); // right
        quad(&a[3], &b[3], &b[2], &a[2], 0, c + 3, 0); // top
    }
    quad(&v[0], &v[3], &v[2], &v[1], 0, c + 1, 0); // the back
    const corner *f = v + (BODY - 1) * 4;
    quad(&f[1], &f[2], &f[3], &f[0], 0, c + 2, 0); // the front
    for (int w = 0; w < WHEELS; w++) {
        const corner *k = v + (BODY + CABIN) * 4 + w * 8, *o[8];
        for (int j = 0; j < 8; j++)
            o[j] = &k[w & 1 ? j : 7 - j];
        add(8, o, 0, TIRE | haze, 0);
    }
    for (int s = BODY; s < BODY + CABIN - 1; s++) {
        const corner *a = v + s * 4, *b = a + 4;
        quad(&b[0], &b[3], &a[3], &a[0], 0, GLASS | haze, 0);
        quad(&a[1], &a[2], &b[2], &b[1], 0, GLASS | haze, 0);
        quad(&a[3], &b[3], &b[2], &a[2], 0, (s == BODY + 1 ? c + 2 : GLASS2 | haze), 0);
    }
}

// Phase 2: the polygons, from far to near.
static void setup_all(int pos)
{
    // u goes across the road, and v along the track. u ends at 63, so that
    // rounding does not wrap to the other side of the texture.
    static const uint8_t along[4][2] = { { 0, 0 }, { 0, 64 }, { 63, 64 }, { 63, 0 } };
    static const uint8_t mirror[4][2] = { { 63, 0 }, { 63, 64 }, { 0, 64 }, { 0, 0 } };
    static const uint8_t field[4][2] = { { 0, 0 }, { 0, 64 }, { 192, 64 }, { 192, 0 } };
    static const uint8_t wall[4][2] = { { 0, 0 }, { 0, 64 }, { 64, 64 }, { 64, 0 } };
    int base = pos / SEG;
    npolys = 0;
    for (int i = VIEW - 1; i >= 0; i--) {
        const corner *a = rings[i], *b = rings[i + 1];
        int haze = (i * 9 / VIEW > 1 ? i * 9 / VIEW - 1 : 0) << 5;
        quad(&a[0], &b[0], &b[2], &a[2], T_GRASS, haze, field);
        quad(&a[5], &b[5], &b[7], &a[7], T_GRASS, haze, field);
        int g = base + i;
        if (g % 4 == 1) {
            const corner *h = houses[g / 4 - base / 4];
            for (int k = 0; k < 4; k++) {
                int j = (k + 1) & 3;
                if (!(g / 4 & 1)) // on the left the corners go the other way
                    quad(&h[k], &h[k + 4], &h[j + 4], &h[j], T_HOUSE, haze, wall);
                else
                    quad(&h[j], &h[j + 4], &h[k + 4], &h[k], T_HOUSE, haze, wall);
            }
        }
        quad(&a[2], &b[2], &b[3], &a[3], T_SHOULDER, haze, mirror);
        quad(&a[4], &b[4], &b[5], &a[5], T_SHOULDER, haze, along);
        quad(&a[3], &b[3], &b[4], &a[4], T_ROAD, haze, along);
        quad(&a[2], &a[1], &b[1], &b[2], T_WALL, haze, wall); // the left barrier
        quad(&b[5], &b[6], &a[6], &a[5], T_WALL, haze, wall); // the right one
        for (int k = CARS - 1; k >= 0; k--)
            if (car_seg[k] == i)
                add_car(k, haze);
    }
}

// Where the edges' phase writes its commands. The registers of a span
// engine would be in the I/O range; a store there takes about as long.
static volatile uint32_t engine[8];

enum { COUNT, ENGINE, TEXTURED, PLAIN, PORTED };

static inline void fill(uint8_t *p, int n, uint32_t c)
{
    while (n > 0 && ((uintptr_t)p & 3))
        *p++ = (uint8_t)c, n--;
    uint32_t *q = (uint32_t *)p;
    c *= 0x01010101u;
    for (; n >= 16; n -= 16, q += 4)
        q[0] = c, q[1] = c, q[2] = c, q[3] = c;
    for (; n >= 4; n -= 4)
        *q++ = c;
    for (p = (uint8_t *)q; n > 0; n--)
        *p++ = (uint8_t)c;
}

// Draws n pixels. t has u in bits 15..0 and v in bits 31..16, 6 bits of
// texel and 10 of fraction each, so one addition steps both.
static inline void texture(uint8_t *p, int n, const uint8_t *s, uint32_t t, uint32_t dt, int haze)
{
#define PIXEL(i) p[i] = (uint8_t)(s[(t >> 20 & 0xFC0) | (t >> 10 & 63)] | haze), t += dt
    for (; n >= 4; n -= 4, p += 4) {
        PIXEL(0);
        PIXEL(1);
        PIXEL(2);
        PIXEL(3);
    }
    for (; n > 0; n--, p++)
        PIXEL(0);
#undef PIXEL
}

static inline void flat_span(int kind, uint8_t *p, int n, int color)
{
    if (kind == COUNT) {
        count.spans++, count.pixels += n;
    } else if (kind == ENGINE) {
        engine[0] = (uint32_t)(uintptr_t)p, engine[1] = (uint32_t)n, engine[2] = 0;
        engine[3] = 0, engine[4] = (uint32_t)color;
    } else {
        fill(p, n, (uint32_t)color);
    }
}

// An edge of a polygon, at a row: x in Q16, and what a point has
typedef struct { int32_t x, iz, uz, vz, dx, diz, duz, dvz; int end; } edge;

// Inlined whatever the compiler thinks: a call would keep the edges in
// memory, and the phase of the edges would take half as long again.
#define INLINE __attribute__((always_inline)) static inline

static inline int32_t mul(int32_t a, uint32_t r) { return (int32_t)((int64_t)a * r >> 23); }

static inline int32_t between(int32_t a, int32_t b, int32_t t)
{
    return a + (int32_t)((int64_t)(b - a) * t >> 16);
}

// One row down. The step past the last row of an edge may wrap, and is not
// used.
static inline void step_to(int32_t *a, int32_t d) { *a = (int32_t)((uint32_t)*a + (uint32_t)d); }

// Starts the edge from a down to b at the row y, the first of it. Its end is
// set.
INLINE void start(edge *e, const point *a, const point *b, int y, int textured)
{
    int32_t dy = (b->y - a->y) >> 8;
    uint32_t r = 0x80000000u / (uint32_t)(dy < 1 ? 1 : dy);
    int32_t f = (int32_t)(((int64_t)y << 16) - a->y); // from a down to the row
    if (e->end == y + 1) { // one row: no slope, which could be too large
        int32_t t = (int32_t)((uint64_t)(uint32_t)f * r >> 23); // of the way, in Q16
        if (t > 65536)
            t = 65536;
        e->x = between(a->x, b->x, t), e->dx = 0;
        if (textured) {
            e->iz = between(a->iz, b->iz, t), e->diz = 0;
            e->uz = between(a->uz, b->uz, t), e->duz = 0;
            e->vz = between(a->vz, b->vz, t), e->dvz = 0;
        }
        return;
    }
    e->dx = mul(b->x - a->x, r);
    e->x = a->x + (int32_t)((int64_t)e->dx * f >> 16);
    if (textured) {
        e->diz = mul(b->iz - a->iz, r);
        e->duz = mul(b->uz - a->uz, r);
        e->dvz = mul(b->vz - a->vz, r);
        e->iz = a->iz + (int32_t)((int64_t)e->diz * f >> 16);
        e->uz = a->uz + (int32_t)((int64_t)e->duz * f >> 16);
        e->vz = a->vz + (int32_t)((int64_t)e->dvz * f >> 16);
    }
}

static inline int ceil16(int32_t a) { return (int)((a + 0xFFFF) >> 16); }

INLINE void draw_poly(int kind, const poly *q, int textured)
{
    static const uint8_t plain[TEXTURES] = { 0, A1, G1, C0, C1, B0 };
    const point *p = q->p;
    int n = q->n, top = 0;
    int32_t low = p[0].y;
    for (int i = 1; i < n; i++) {
        if (p[i].y < p[top].y)
            top = i;
        if (p[i].y > low)
            low = p[i].y;
    }
    int y = ceil16(p[top].y), end = ceil16(low);
    if (y < 0)
        y = 0;
    if (end > H)
        end = H;
    if (y >= end)
        return;
    const uint8_t *s = tex[q->tex];
    int color = q->tex ? plain[q->tex] | q->color : q->color;
    uint8_t *row = (uint8_t *)frame + y * ROW;
#ifdef PORT
    const int go = q->tex << 8 | q->color | (PACK == 4 ? 1 << 16 : 0);
#endif
    edge l, r;
    int li = top, ri = top;
    l.end = r.end = y; // so the first row starts both
    for (; y < end; y++, row += ROW) {
        while (l.end <= y) { // the left edges go up in a clockwise polygon
            int j = li == 0 ? n - 1 : li - 1;
            l.end = ceil16(p[j].y);
            if (l.end > y)
                start(&l, &p[li], &p[j], y, textured);
            else if (j == top)
                return;
            li = j;
        }
        while (r.end <= y) {
            int j = ri == n - 1 ? 0 : ri + 1;
            r.end = ceil16(p[j].y);
            if (r.end > y)
                start(&r, &p[ri], &p[j], y, textured);
            else if (j == top)
                return;
            ri = j;
        }
        int x0 = ceil16(l.x), x1 = ceil16(r.x), left = x0;
        if (x0 < 0)
            x0 = 0;
        if (x1 > W)
            x1 = W;
        if (x0 < x1) {
#ifdef PORT
            if (kind == PORTED) {
                if (textured) {
                    port_set(0, (uint32_t)ceil16(r.x) << 16 | (left & 0xFFFF));
                    port_set(1, l.iz), port_set(2, l.uz), port_set(3, l.vz);
                    port_set(4, r.iz), port_set(5, r.uz), port_set(6, r.vz);
                    port_set(7, go | (y & 3) << 12);
                }
                port_span((uint32_t *)(void *)row, x0, x1, textured, tint[color][y & 3]);
            } else
#endif
            if (textured) {
                // u and v at both ends, in 1/1024 texels
                int32_t wide = ceil16(r.x) - left;
                uint32_t w = 0xFFFFFFFFu / (uint32_t)(l.iz >> 4);
                int32_t ul = (int32_t)((int64_t)l.uz * w >> 26);
                int32_t vl = (int32_t)((int64_t)l.vz * w >> 26);
                int32_t d = r.iz - l.iz;
                if (d > l.iz >> 7 || -d > l.iz >> 7) // not on the ground
                    w = 0xFFFFFFFFu / (uint32_t)(r.iz >> 4);
                int32_t ur = (int32_t)((int64_t)r.uz * w >> 26) - ul;
                int32_t vr = (int32_t)((int64_t)r.vz * w >> 26) - vl;
                int32_t k = wide <= W ? recip[wide] : 65536 / wide;
                int32_t du = (int32_t)((int64_t)ur * k >> 16), dv = (int32_t)((int64_t)vr * k >> 16);
                if (x0 != left) { // from the end off the screen, precisely
                    uint32_t c = 0xFFFFFFFFu / (uint32_t)wide * (uint32_t)(x0 - left) >> 16;
                    ul += (int32_t)((int64_t)ur * c >> 16), vl += (int32_t)((int64_t)vr * c >> 16);
                }
                uint32_t t = ((uint32_t)vl << 16) + ((uint32_t)ul & 0xFFFF);
                uint32_t dt = ((uint32_t)dv << 16) + (uint32_t)du;
                if (kind == COUNT) {
                    count.spans++, count.pixels += x1 - x0;
                } else if (kind == ENGINE) {
                    engine[0] = (uint32_t)(uintptr_t)(row + x0), engine[1] = (uint32_t)(x1 - x0);
                    engine[2] = t, engine[3] = dt;
                    engine[4] = (uint32_t)(uintptr_t)s | (uint32_t)q->color;
                } else {
                    texture(row + x0, x1 - x0, s, t, dt, q->color);
                }
            } else {
                flat_span(kind, row + x0, x1 - x0, color);
            }
        }
        step_to(&l.x, l.dx), step_to(&r.x, r.dx);
        if (textured) {
            step_to(&l.iz, l.diz), step_to(&l.uz, l.duz), step_to(&l.vz, l.dvz);
            step_to(&r.iz, r.diz), step_to(&r.uz, r.duz), step_to(&r.vz, r.dvz);
        }
    }
}

// Phases 3 to 5: the sky, and the polygons.
static inline void raster(int kind)
{
    // The hills may leave some rows below the horizon to the sky
    for (int y = 0; y < HORIZON + H * 3 / 32; y++) {
        int color = SKY | (y < HORIZON ? y * 8 / HORIZON : 7) << 5;
#ifdef PORT
        if (kind == PORTED)
            port_span(frame + y * (W / PACK), 0, W, 0, tint[color][y & 3]);
        else
#endif
            flat_span(kind, (uint8_t *)frame + y * ROW, W, color);
    }
    for (int i = 0; i < npolys; i++) {
#ifndef SOLID
        if (kind != PLAIN && polys[i].tex)
            draw_poly(kind, &polys[i], 1);
        else
#endif
            draw_poly(kind, &polys[i], 0);
    }
}

__attribute__((noinline)) static void raster_count(void) { raster(COUNT); }
#ifdef PORT
__attribute__((noinline)) static void raster_port(void) { raster(PORTED); }
#else
__attribute__((noinline)) static void raster_engine(void) { raster(ENGINE); }
__attribute__((noinline)) static void raster_textured(void) { raster(TEXTURED); }
__attribute__((noinline)) static void raster_plain(void) { raster(PLAIN); }
#endif

int main(void)
{
    static struct {
        unsigned transform, setup, edges, textured, flat, copy, hash, hash_flat;
        int polys, triangles, spans, pixels;
    } res[MOST];
    long frames = number(), wait = number(), step = number(), start_frame = number();
    int plain = number() > 0;
    // The view ends before the track does
    const int lap = (TRACK - VIEW - 10) * SEG;
    if (frames < 0)
        frames = 4;
    if (step < 0)
        step = 100003;
    int pos = start_frame < 0 ? 0 : (int)((long long)start_frame * step % lap);
#if defined(PORT) && !defined(SOLID)
    if (!port_there()) {
        printf("the system has no texture port\n");
        return 0;
    }
#endif
    setup();
#ifdef PORT
    port_setup(tex[0], sizeof tex);
#endif
#ifdef HIRES
    for (int i = 0; i < 16; i++)
        nice_poke(NICE_PALETTE + (unsigned)i, dither_colors[i]);
#else
    for (int i = 0; i < 256; i++) {
        uint32_t c = 0, a = base_colors[i & 31];
        for (int s = 0; s < 24; s += 8) {
            int from = (int)(a >> s & 255), to = HAZE_COLOR >> s & 255;
            c |= (uint32_t)(from + (to - from) * (i >> 5) / 7) << s;
        }
        nice_poke(NICE_PALETTE + (unsigned)i, c);
    }
#endif
    show();
    if (wait > 0) {
        unsigned first = 0, last = 0;
        for (long f = 0; frames == 0 || f < frames; f++) {
            transform_all(pos);
            setup_all(pos);
#ifdef PORT
            raster_port();
            (void)plain;
#else
            if (plain)
                raster_plain();
            else
                raster_textured();
#endif
            last = nice_frame_wait();
            if (f == 0)
                first = last;
            copy();
            pos = (int)((pos + step) % lap);
        }
        hide();
        printf("%ld frames in %ld of the display\n", frames, (long)(last - first) + 1);
        check();
        return 0;
    }
    if (frames == 0 || frames > MOST)
        frames = MOST;
    for (long f = 0; f < frames; f++) {
        PHASE(res[f].transform, transform_all(pos));
        PHASE(res[f].setup, setup_all(pos));
#ifdef PORT
        PHASE(res[f].textured, raster_port());
#else
        PHASE(res[f].edges, raster_engine());
        PHASE(res[f].flat, raster_plain());
        res[f].hash_flat = hash();
        PHASE(res[f].textured, raster_textured());
#endif
        PHASE(res[f].copy, copy());
        res[f].hash = hash();
        count.spans = count.pixels = 0;
        raster_count();
        res[f].polys = npolys;
        for (int i = 0; i < npolys; i++)
            res[f].triangles += polys[i].n - 2;
        res[f].spans = count.spans, res[f].pixels = count.pixels;
        pos = (int)((pos + step) % lap);
    }
    hide();
    for (long f = 0; f < frames; f++) {
        printf("frame %ld: polygons %d, triangles %d, spans %d, pixels %d\n", f, res[f].polys,
               res[f].triangles, res[f].spans, res[f].pixels);
#ifdef PORT
        printf(" transform %u, setup %u, draw %u, copy %u\n", res[f].transform, res[f].setup,
               res[f].textured, res[f].copy);
        printf(" hash %08X\n", res[f].hash);
#else
        printf(" transform %u, setup %u, edges %u, flat %u, textured %u, copy %u\n",
               res[f].transform, res[f].setup, res[f].edges, res[f].flat, res[f].textured,
               res[f].copy);
        printf(" hash %08X %08X\n", res[f].hash, res[f].hash_flat);
#endif
    }
    check();
    return 0;
}
