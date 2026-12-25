// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: rolling spheres (Sphere.h).
#include "Sphere.h"
#include "Neon.h"
#include "BallFeatures.h"

namespace sphere {

using fix::ONE;

// sqrt(i / 256) in Q8, i = 0..255. Half a Q8 step of normal error
// is invisible in the discrete light ramps; bytes save 258 B of flash.
// The exact centre (i = 256) is handled separately.
static const uint8_t SQRT_T[256] = {
    0, 16, 23, 28, 32, 36, 39, 42, 45, 48, 51, 53, 55, 58, 60, 62,
    64, 66, 68, 70, 72, 73, 75, 77, 78, 80, 82, 83, 85, 86, 88, 89,
    91, 92, 93, 95, 96, 97, 99, 100, 101, 102, 104, 105, 106, 107, 109, 110,
    111, 112, 113, 114, 115, 116, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 139, 140, 141, 142,
    143, 144, 145, 146, 147, 148, 148, 149, 150, 151, 152, 153, 153, 154, 155, 156,
    157, 158, 158, 159, 160, 161, 162, 162, 163, 164, 165, 166, 166, 167, 168, 169,
    169, 170, 171, 172, 172, 173, 174, 175, 175, 176, 177, 177, 178, 179, 180, 180,
    181, 182, 182, 183, 184, 185, 185, 186, 187, 187, 188, 189, 189, 190, 191, 191,
    192, 193, 193, 194, 195, 195, 196, 197, 197, 198, 199, 199, 200, 200, 201, 202,
    202, 203, 204, 204, 205, 206, 206, 207, 207, 208, 209, 209, 210, 210, 211, 212,
    212, 213, 213, 214, 215, 215, 216, 216, 217, 218, 218, 219, 219, 220, 221, 221,
    222, 222, 223, 223, 224, 225, 225, 226, 226, 227, 227, 228, 229, 229, 230, 230,
    231, 231, 232, 232, 233, 234, 234, 235, 235, 236, 236, 237, 237, 238, 238, 239,
    239, 240, 241, 241, 242, 242, 243, 243, 244, 244, 245, 245, 246, 246, 247, 247,
    248, 248, 249, 249, 250, 250, 251, 251, 252, 252, 253, 253, 254, 255, 255, 255,
};

static int16_t LX = -7400, LY = -9800, LZ = -10700;      // ~(-0.45, -0.6, -0.65)

void setLight(int16_t x, int16_t y, int16_t z) { LX = x; LY = y; LZ = z; }

static inline void put(int x, int y, uint8_t c) {
    uint8_t *p = gfx_fb + y * GFX_FB_STRIDE + (x >> 1);
    *p = (x & 1) ? (uint8_t)((*p & 0x0F) | (c << 4)) : (uint8_t)((*p & 0xF0) | c);
}

// Soccer: the icosahedron's vertices folded into the positive octant (the
// texture uses |b|): (0, 1, phi), (1, phi, 0), (phi, 0, 1), normalised, Q14.
static const int16_t ICO_A = 8613, ICO_B = 13937;

// The colour of the ball's own surface at body normal (bx, by, bz), Q14,
// before shading. 0xFF: the shading's white glint colour (unused here).
// Returns the palette index; *flat set when the colour should not be
// shaded (the number's ink).
static uint8_t texel(const Look &L, int32_t bx, int32_t by, int32_t bz, bool big, bool small, uint8_t px) {
    switch (L.kind) {
    case PLAIN:
        return L.colour;
#if CHBALLS_TEXTURE_MASK & 3
    case SOLID:
    case STRIPE: {
        int32_t az = fix::iabs(bz);
#if CHBALLS_BALL_NUMBERS
        if (L.number && az > 13600 && !small) {     // the number circle
            if (big) {
                // the digits, 3x5 each, upright in the circle
                int32_t u = bz > 0 ? bx : -bx, v = by;
                uint8_t n = L.number;
                uint8_t digits = n >= 10 ? 2 : 1;
                int32_t w = digits == 2 ? 7 : 3;
                // u, v in -0.33..0.33 -> columns 0..w, rows 0..5
                int32_t col = ((u + 5460) * w) / 10920, row = ((v + 4800) * 5) / 9600;
                if (col >= 0 && col < w && row >= 0 && row < 5) {
                    char ch;
                    int32_t c = col;
                    if (digits == 2) {
                        if (c == 3) return WHITE;
                        ch = (char)(c < 3 ? '1' : '0' + (n - 10));
                        if (c > 3) c -= 4;
                    } else {
                        ch = (char)('0' + n);
                    }
                    const uint8_t *g = glyph35(ch);
                    if (g && (g[c] >> row) & 1) return INK;
                }
            }
            return WHITE;
        }
#endif
        if (L.kind == STRIPE && fix::iabs(by) > 9000) return WHITE;
        return L.colour;
    }
#endif
#if CHBALLS_TEXTURE_MASK & 4
    case CUE:
        if (fix::iabs(bx) > 15900 || fix::iabs(by) > 15900 || fix::iabs(bz) > 15900) return L.colour;
        return WHITE;
#endif
#if CHBALLS_TEXTURE_MASK & 16
    case BOWLING: {
        // three holes clustered round +z
        int32_t d1 = bz * 15900 + by * 3900, d2 = bz * 15900 - by * 2000 + bx * 3400,
                d3 = bz * 15900 - by * 2000 - bx * 3400;
        int32_t t = (int32_t)16180 << 14;
        if (d1 > t || d2 > t || d3 > t) return INK;
        return ((bx ^ (by * 3)) >> 12 & 3) == 0 ? L.accent : L.colour;     // speckle
    }
#endif
#if CHBALLS_TEXTURE_MASK & 32
    case SOCCER: {
        int32_t ax = fix::iabs(bx), ay = fix::iabs(by), az = fix::iabs(bz);
        int32_t t = (int32_t)15300 << 14;
        if (ay * ICO_A + az * ICO_B > t || ax * ICO_A + ay * ICO_B > t || az * ICO_A + ax * ICO_B > t)
            return L.colour;
        return WHITE;
    }
#endif
#if CHBALLS_TEXTURE_MASK & 64
    case GOLF:
        return (((bx >> 11) ^ (by >> 11) ^ (bz >> 11)) & 1) && (px & 1) ? CHROME : WHITE;
#endif
#if CHBALLS_TEXTURE_MASK & 128
    case MARBLE: {
        int32_t s = bx + ((by * bz) >> 13);
        return ((s + 30000) >> 12) % 3 == 0 ? L.accent : L.colour;
    }
#endif
#if CHBALLS_TEXTURE_MASK & 256
    case BEACH:
        if (fix::iabs(bz) > 14800) return WHITE;
        return ((bx > 0) ^ (by > 0)) ? L.accent : L.colour;
#endif
#if CHBALLS_TEXTURE_MASK & 512
    case SEAM: {
        int32_t f = ((bx * bx - by * by) >> 14) - ((bz * 6) >> 3);
        return fix::iabs(f) < 1700 ? L.accent : L.colour;
    }
#endif
    }
    return L.colour;
}

#if CHBALLS_SPHERE_RAM
RAMFUNC(sphereDraw)
#else
__attribute__((noinline))
#endif
static void drawRows(int32_t cx16, int32_t cy16, int32_t r16, const fix::M3 &m, const Look &look) {
    int cx0, cy0, cw, ch;
    gfx_getClip(&cx0, &cy0, &cw, &ch);
    int y0 = (int)((cy16 - r16) >> 4), y1 = (int)((cy16 + r16) >> 4) + 1;
    if (y0 < cy0) y0 = cy0;
    if (y1 > cy0 + ch) y1 = cy0 + ch;
    bool big = r16 >= 9 * 16;
    bool small = r16 < 64;                                     // a few pixels across: flat steps
    int32_t step = ((int32_t)16 << 14) / r16;                  // nx per pixel, Q14
    neon::Ramp rp = neon::ramp(look.colour), rw = neon::ramp(WHITE);
    for (int y = y0; y < y1; y++) {
        int32_t dy = (int32_t)(y * 16 + 8) - cy16;
        if (fix::iabs(dy) >= r16) continue;
        int32_t half = (int32_t)fix::isqrt((uint32_t)(r16 * r16 - dy * dy));
        int x0 = (int)((cx16 - half + 8) >> 4), x1 = (int)((cx16 + half - 8) >> 4) + 1;
        if (x0 < cx0) x0 = cx0;
        if (x1 > cx0 + cw) x1 = cx0 + cw;
        if (x0 >= x1) continue;
        int32_t ny = (dy * 16384) / r16;
        int32_t nx = (((int32_t)(x0 * 16 + 8) - cx16) * 16384) / r16;
        int32_t ny2 = (ny * ny) >> 14;
        // body = nx * row0 + ny * row1 + nz * row2 (rows of m), Q28 sums
        int32_t a0 = nx * m.m[0][0] + ny * m.m[1][0], s0 = step * m.m[0][0];
        int32_t a1 = nx * m.m[0][1] + ny * m.m[1][1], s1 = step * m.m[0][1];
        int32_t a2 = nx * m.m[0][2] + ny * m.m[1][2], s2 = step * m.m[0][2];
        int32_t li = nx * LX + ny * LY, ls = step * LX;
        for (int x = x0; x < x1; x++) {
            int32_t s = ONE - ((nx * nx) >> 14) - ny2;
            if (s < 0) s = 0;
            int32_t nz = s >= ONE ? -ONE : -(int32_t)SQRT_T[s >> 6] * 64;
            int32_t bx = (a0 + nz * m.m[2][0]) >> 14;
            int32_t by = (a1 + nz * m.m[2][1]) >> 14;
            int32_t bz = (a2 + nz * m.m[2][2]) >> 14;
            int32_t I = (li + nz * LZ) >> 14;                  // Q14, -1..1
            uint8_t px = (uint8_t)(x ^ y);
            uint8_t t = texel(look, bx, by, bz, big, small, px);
            neon::Ramp r = t == look.colour ? rp : t == WHITE ? rw : neon::ramp(t);
            uint8_t c;
            if (small) c = I > 13500 ? r.lt : I > -2500 ? r.md : r.dk;   // a few pixels: three flat steps
            else if (t == INK && look.colour != INK) c = INK;  // ink marks are not shaded
            else if (I > 15400) c = WHITE;                     // the glint
            else if (I > 12000) c = r.lt;
            else if (I > 10500) c = (px & 1) ? r.lt : r.md;
            else if (I > 0) c = r.md;
            else if (I > -1800) c = (px & 1) ? r.md : r.dk;
            else c = r.dk;
            // A cardinal neighbour outside this SAME disk defines its inner
            // one-pixel contour. Unlike a second concentric circle, this does
            // not create fat diagonal corners or change width with scale.
            if (!small) {
                int32_t a = fix::iabs(nx), b = fix::iabs(ny);
                if (s <= ((2 * (a > b ? a : b) * step + step * step) >> 14))
                    c = I > 6000 ? r.dk : INK;
            }
            put(x, y, c);
            nx += step;
            a0 += s0; a1 += s1; a2 += s2; li += ls;
        }
    }
}

void draw(int32_t cx16, int32_t cy16, int32_t r16, const fix::M3 &m, const Look &look, uint8_t glow) {
    // Fit the diameter, then snap the disk's bounds to the final pixel grid.
    // A rolling ball keeps a symmetric silhouette at every subpixel position.
    r16 = ((r16 + 4) / 8) * 8;
    if (r16 < 8) r16 = 8;
    cx16 = ((cx16 - r16 + 8) >> 4) * 16 + r16;
    cy16 = ((cy16 - r16 + 8) >> 4) * 16 + r16;
    if (glow) gfx_circle((int)(cx16 >> 4), (int)(cy16 >> 4), (int)((r16 + 8) >> 4) + 1, glow);
    drawRows(cx16, cy16, r16, m, look);
}

void shadow(int cx, int cy, int rx, int ry, uint8_t colour, uint8_t phase) {
    if (rx < 1 || ry < 1) return;
    int cx0, cy0, cw, ch;
    gfx_getClip(&cx0, &cy0, &cw, &ch);
    for (int dy = -ry; dy <= ry; dy++) {
        int y = cy + dy;
        if (y < cy0 || y >= cy0 + ch) continue;
        int w = (int)((rx * (int32_t)fix::isqrt((uint32_t)((ry * ry - dy * dy) * 256))) / (ry * 16));
        int x0 = cx - w, x1 = cx + w;
        if (x0 < cx0) x0 = cx0;
        if (x1 >= cx0 + cw) x1 = cx0 + cw - 1;
        bool core = dy * dy * 4 < ry * ry;
        for (int x = x0; x <= x1; x++) {
            bool edge = (x - cx) * (x - cx) * 4 > w * w * 3 || !core;
            if (!edge || ((x ^ y ^ phase) & 1)) put(x, y, colour);
        }
    }
}

}  // namespace sphere
