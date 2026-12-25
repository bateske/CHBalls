// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: integer maths for balls (no FPU on the CH32X035).
//
//   Q14 matrices: 1.0 = 16384, the orientation of a ball and the camera's
//                 rotation; products of two fit an int32.
//   Angles:       65536 per turn (as CHCraps' dice); sin16/cos16 return Q14.
//   isqrt:        floor(sqrt(v)) of a uint32.
#pragma once
#include <stdint.h>

namespace fix {

static const int32_t ONE = 16384;                  // Q14

int32_t sin16(uint16_t a);                         // Q14
inline int32_t cos16(uint16_t a) { return sin16((uint16_t)(a + 16384)); }
uint16_t atan2(int32_t y, int32_t x);              // 65536 per turn; 0 = +x, 16384 = +y
uint32_t isqrt(uint32_t v);
inline int32_t iabs(int32_t v) { return v < 0 ? -v : v; }
inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
int32_t hypot(int32_t x, int32_t y);               // |(x, y)|, exact to 1 unit
int32_t div64(int64_t n, int32_t d);               // (int32_t)(n / d) without libgcc's 1.2 KB __divdi3 (0 for d = 0)
int32_t mulDiv(int32_t a, int32_t b, int32_t c);   // a * b / c with a 64-bit middle

struct V3 { int32_t x, y, z; };

// A rotation: rows are the body axes in world space (or world in camera
// space, for a camera). Q14.
struct M3 {
    int16_t m[3][3];
    void identity();
    // out = this * v   (v in any units up to ~2^17 without overflow)
    V3 apply(const V3 &v) const;
    // out = transpose(this) * v
    V3 applyT(const V3 &v) const;
};

M3 mul(const M3 &a, const M3 &b);                  // a * b
M3 mulT(const M3 &a, const M3 &b);                 // transpose(a) * b
M3 yawPitch(uint16_t yaw, uint16_t pitch);         // a camera: yaw about up (z), then pitch down

// Roll a ball: turn `m` by `angle` (Q14 radians, small: < ~0.5) about the
// horizontal world axis (ax, ay, 0), a unit vector in Q14. Used every tick
// with axis = up x velocity and angle = distance / radius.
void roll(M3 &m, int32_t ax, int32_t ay, int32_t angle);
// Spin about the vertical (english, a top's twist).
void spinZ(M3 &m, int32_t angle);
// Pull a drifting matrix back to a rotation (Gram-Schmidt on the rows).
void orthonormalise(M3 &m);

}  // namespace fix
