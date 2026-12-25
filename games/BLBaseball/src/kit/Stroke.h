// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// Pixel-grid line styles. No framebuffer, sprite or heap allocation.
#pragma once
#include <stdint.h>
namespace view { struct Cam; }
namespace fix { struct V3; }

namespace stroke {
enum Style : uint8_t { SOLID = 0, DOTS = 1, DEPTH = 2, REGULAR = 4 };
// Screen pixels, endpoints within signed 16-bit range. Reversing endpoints
// preserves the pattern. Clipping preserves its phase; at most 128 samples.
// REGULAR deliberately quantizes the slope to integer runs (1:1, 2:1, ...).
// Use only on matching fixed-camera architecture, never precision aim rays.
// DEPTH uses sparse far marks, medium dots, then near short dashes.
void line(int x0, int y0, int x1, int y1, uint8_t colour, uint8_t style);
// Project a painted marking. Both endpoints must be in front of the near
// plane and project within signed 16-bit pixel coordinates; the arena
// callers are orthographic. Only explicitly adding REGULAR snaps its slope.
void mark(const view::Cam &cam, const fix::V3 &a, const fix::V3 &b, uint8_t colour, uint8_t style = DOTS);

// Resample a projected polyline every 4px on its dominant axis: exact 4x2
// dot intervals on a 2:1 diagonal, without fractional Euclidean spacing.
// Coordinates are Q4 pixels, each in [-16000,16000]. Carry spacing through
// terrain and bank joints;
// neither the true aim angle nor its endpoint is snapped to a prettier slope.
struct Dots {
    int32_t x, y, next;
    Dots(int32_t sx, int32_t sy) : x(sx), y(sy), next(64) {}
    void to(int32_t sx, int32_t sy, uint8_t colour);
};
}
