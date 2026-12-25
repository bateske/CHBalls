// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: integer maths (Fix.h).
#pragma GCC optimize("Os")
#include "Fix.h"

namespace fix {

// sin over a quarter turn, 64 steps, Q14.
static const uint16_t SIN_Q[65] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756, 5139, 5520, 5897,
    6270, 6639, 7005, 7366, 7723, 8076, 8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702, 11003,
    11297, 11585, 11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256,
    14449, 14635, 14811, 14978, 15137, 15286, 15426, 15557, 15679, 15791, 15893, 15986, 16069,
    16143, 16207, 16261, 16305, 16340, 16364, 16379, 16384,
};

int32_t sin16(uint16_t a) {
    uint16_t q = a >> 14, r = a & 16383;
    if (q & 1) r = (uint16_t)(16384 - r);
    uint16_t i = r >> 8, f = r & 255;
    int32_t v = i >= 64 ? 16384 : SIN_Q[i] + (((int32_t)(SIN_Q[i + 1] - SIN_Q[i]) * f) >> 8);
    return (q & 2) ? -v : v;
}

// atan(i/64) for i = 0..64, in 65536-per-turn units.
static const uint16_t ATAN_T[65] = {
    0, 163, 326, 489, 652, 814, 975, 1136, 1297, 1456, 1615, 1773, 1929, 2085, 2240, 2394, 2546,
    2697, 2847, 2995, 3142, 3288, 3432, 3575, 3716, 3856, 3994, 4130, 4265, 4398, 4529, 4659, 4787,
    4913, 5038, 5161, 5282, 5402, 5520, 5636, 5750, 5863, 5974, 6083, 6191, 6297, 6401, 6504, 6605,
    6704, 6802, 6898, 6993, 7086, 7177, 7267, 7355, 7442, 7527, 7611, 7693, 7774, 7853, 7931, 8192,
};

uint16_t atan2(int32_t y, int32_t x) {
    if (!x && !y) return 0;
    int32_t ax = iabs(x), ay = iabs(y);
    bool swap = ay > ax;
    int32_t n = swap ? ax : ay, d = swap ? ay : ax;
    // ratio in 1/4096, then the table with interpolation
    while (d > 0x7FFFF) { n >>= 1; d >>= 1; }           // n <= d < 2^19: n * 4096 fits 32 bits
    int32_t r = (int32_t)(((uint32_t)n * 4096u) / (uint32_t)d);
    int32_t i = r >> 6, f = r & 63;
    int32_t a = i >= 64 ? 8192 : ATAN_T[i] + (((ATAN_T[i + 1] - ATAN_T[i]) * f) >> 6);
    if (swap) a = 16384 - a;
    if (x < 0) a = 32768 - a;
    if (y < 0) a = 65536 - a;
    return (uint16_t)a;
}

uint32_t isqrt(uint32_t v) {
    uint32_t r = 0, bit = 1UL << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}

int32_t hypot(int32_t x, int32_t y) {
    x = iabs(x); y = iabs(y);
    // scale down so the squares fit a uint32
    uint8_t s = 0;
    while ((x | y) >= 32768) { x >>= 1; y >>= 1; s++; }     // both squares then fit a uint32 sum
    return (int32_t)isqrt((uint32_t)x * (uint32_t)x + (uint32_t)y * (uint32_t)y) << s;
}

// n / d for a 64-bit n, without libgcc's __divdi3 (1.2 KB of flash with its
// table): the same answer, bit for bit, as (int32_t)(n / d). Small numerators
// take the hardware divide; the rest go 16 bits of quotient at a time (Knuth's
// algorithm D, two digits).
int32_t div64(int64_t n, int32_t d) {
    if (!d) return 0;
    if (n == (int32_t)n && d != -1) return (int32_t)n / d;
    bool neg = (n < 0) != (d < 0);
    uint64_t u = n < 0 ? 0u - (uint64_t)n : (uint64_t)n;
    uint32_t v = d < 0 ? 0u - (uint32_t)d : (uint32_t)d;
    uint32_t hi = (uint32_t)(u >> 32) % v, lo = (uint32_t)u;    // the quotient's low 32 bits
    while (!(v >> 31)) { v <<= 1; hi = (hi << 1) | (lo >> 31); lo <<= 1; }
    uint32_t q = 0, vh = v >> 16, vl = v & 0xFFFF;
    for (uint8_t i = 0; i < 2; i++) {
        uint32_t next = lo >> 16, digit = hi / vh, rem = hi - digit * vh;
        lo <<= 16;
        while (digit >> 16 || digit * vl > ((rem << 16) | next)) {
            digit--; rem += vh;
            if (rem >> 16) break;
        }
        hi = ((hi << 16) | next) - digit * v;
        q = (q << 16) | digit;
    }
    return (int32_t)(neg ? 0u - q : q);
}

int32_t mulDiv(int32_t a, int32_t b, int32_t c) { return div64((int64_t)a * b, c); }

void M3::identity() {
    for (uint8_t i = 0; i < 3; i++)
        for (uint8_t j = 0; j < 3; j++) m[i][j] = (int16_t)(i == j ? ONE : 0);
}

V3 M3::apply(const V3 &v) const {
    V3 o;
    o.x = (m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z) >> 14;
    o.y = (m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z) >> 14;
    o.z = (m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z) >> 14;
    return o;
}

V3 M3::applyT(const V3 &v) const {
    V3 o;
    o.x = (m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z) >> 14;
    o.y = (m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z) >> 14;
    o.z = (m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z) >> 14;
    return o;
}

M3 mul(const M3 &a, const M3 &b) {
    M3 o;
    for (uint8_t i = 0; i < 3; i++)
        for (uint8_t j = 0; j < 3; j++)
            o.m[i][j] = (int16_t)((a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j]) >> 14);
    return o;
}

M3 mulT(const M3 &a, const M3 &b) {
    M3 o;
    for (uint8_t i = 0; i < 3; i++)
        for (uint8_t j = 0; j < 3; j++)
            o.m[i][j] = (int16_t)((a.m[0][i] * b.m[0][j] + a.m[1][i] * b.m[1][j] + a.m[2][i] * b.m[2][j]) >> 14);
    return o;
}

// Rows: right, down, forward (camera x, y, z) in world coordinates, with
// world x east, y north, z up. Yaw 0 looks along +x; pitch 16384 looks
// straight down.
M3 yawPitch(uint16_t yaw, uint16_t pitch) {
    int32_t cy = cos16(yaw), sy = sin16(yaw), cp = cos16(pitch), sp = sin16(pitch);
    int32_t fx = (cy * cp) >> 14, fy = (sy * cp) >> 14, fz = -sp;
    int32_t rx = sy, ry = -cy;                      // rz = 0
    // down = forward x right
    int32_t dx = (fy * 0 - fz * ry) >> 14, dy = (fz * rx - fx * 0) >> 14, dz = (fx * ry - fy * rx) >> 14;
    M3 m;
    m.m[0][0] = (int16_t)rx; m.m[0][1] = (int16_t)ry; m.m[0][2] = 0;
    m.m[1][0] = (int16_t)dx; m.m[1][1] = (int16_t)dy; m.m[1][2] = (int16_t)dz;
    m.m[2][0] = (int16_t)fx; m.m[2][1] = (int16_t)fy; m.m[2][2] = (int16_t)fz;
    return m;
}

// m holds a ball's body axes as COLUMNS in world space (world = m * body).
// A world rotation R turns it to R * m. R = I + t K + t^2/2 K^2 for the axis
// a's cross-product matrix K (Rodrigues, to second order).
static void rotate(M3 &m, int32_t ax, int32_t ay, int32_t az, int32_t t) {
    int32_t K[3][3] = {{0, -az, ay}, {az, 0, -ax}, {-ay, ax, 0}};
    int32_t R[3][3];
    for (uint8_t i = 0; i < 3; i++)
        for (uint8_t j = 0; j < 3; j++) {
            int32_t k2 = (K[i][0] * K[0][j] + K[i][1] * K[1][j] + K[i][2] * K[2][j]) >> 14;
            R[i][j] = (i == j ? ONE : 0) + ((K[i][j] * t) >> 14) + ((((k2 * t) >> 14) * t) >> 15);
        }
    M3 o;
    for (uint8_t i = 0; i < 3; i++)
        for (uint8_t j = 0; j < 3; j++)
            o.m[i][j] = (int16_t)fix::clamp((R[i][0] * m.m[0][j] + R[i][1] * m.m[1][j] + R[i][2] * m.m[2][j]) >> 14,
                                            -ONE, ONE);
    m = o;
}

void roll(M3 &m, int32_t ax, int32_t ay, int32_t angle) { rotate(m, ax, ay, 0, angle); }
void spinZ(M3 &m, int32_t angle) { rotate(m, 0, 0, ONE, angle); }

// Columns are the body axes: orthonormalise them.
void orthonormalise(M3 &m) {
    int32_t c[3][3];
    for (uint8_t j = 0; j < 3; j++)
        for (uint8_t i = 0; i < 3; i++) c[j][i] = m.m[i][j];
    for (uint8_t j = 0; j < 3; j++) {
        for (uint8_t k = 0; k < j; k++) {
            int32_t d = (c[j][0] * c[k][0] + c[j][1] * c[k][1] + c[j][2] * c[k][2]) >> 14;
            for (uint8_t i = 0; i < 3; i++) c[j][i] -= (d * c[k][i]) >> 14;
        }
        uint32_t len = isqrt((uint32_t)(c[j][0] * c[j][0] + c[j][1] * c[j][1] + c[j][2] * c[j][2]));
        if (!len) { m.identity(); return; }
        for (uint8_t i = 0; i < 3; i++) c[j][i] = (c[j][i] * 16384) / (int32_t)len;
    }
    for (uint8_t j = 0; j < 3; j++)
        for (uint8_t i = 0; i < 3; i++) m.m[i][j] = (int16_t)clamp(c[j][i], -ONE, ONE);
}

}  // namespace fix
