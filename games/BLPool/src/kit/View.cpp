// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: cameras (View.h).
#pragma GCC optimize("Os")
#include "View.h"
#include "BallFeatures.h"
#include "Stroke.h"
#ifndef CHTEST
#include <CHGame.h>
#endif

namespace view {

using fix::V3;

void Cam::orbit(const V3 &t, uint16_t y, uint16_t p, int32_t d, int32_t f) {
    ortho = false;
    target = t; yaw = y; pitch = p; dist = d; focal = f;
    rot = fix::yawPitch(y, p);
    // eye = target - forward * dist; forward is rot's third row
    eye.x = t.x - ((rot.m[2][0] * d) >> 14);
    eye.y = t.y - ((rot.m[2][1] * d) >> 14);
    eye.z = t.z - ((rot.m[2][2] * d) >> 14);
    if (!cx) { cx = 64; cy = 64; }
}

void Cam::top(const V3 &centre, int32_t pxPerMm, uint16_t y) {
    ortho = true;
    target = centre; eye = centre; yaw = y; pitch = 16384; dist = 0; focal = pxPerMm;
    rot = fix::yawPitch(y, 16384);
    if (!cx) { cx = 64; cy = 64; }
}

void Cam::pixelIso(const V3 &centre, int32_t scale, uint16_t angle) {
    top(centre,scale,angle);
    pitch=5461;
    rot=fix::yawPitch(angle,pitch);
    // Exact rational ground basis: each world axis rises one pixel per two
    // across. Geometry, actors, shadows and linework share this projection.
    for(uint8_t j=0;j<2;++j) {
        rot.m[0][j]=rot.m[0][j]<0 ? -11584 : 11584;
        rot.m[1][j]=rot.m[1][j]<0 ? -5792 : 5792;
    }
}

bool Cam::project(const V3 &w, int32_t &sx, int32_t &sy, int32_t &depth) const {
    V3 d = {w.x - eye.x, w.y - eye.y, w.z - eye.z};
    V3 c = rot.apply(d);
    if (ortho) {
        sx = cx * 16 + ((c.x * focal) >> 12);
        sy = cy * 16 + ((c.y * focal) >> 12);
        depth = 1000 + c.z;
        return true;
    }
    if (c.z < NEAR) return false;
    sx = cx * 16 + (c.x * focal * 16) / c.z;
    sy = cy * 16 + (c.y * focal * 16) / c.z;
    depth = c.z;
    return true;
}

int32_t Cam::size16(int32_t mm, int32_t depth) const {
    if (ortho) return (mm * focal) >> 12;
    return depth > 0 ? (mm * focal * 16) / depth : 0;
}

static uint16_t lerpAngle(uint16_t a, uint16_t b, int t) {
    int32_t d = (int16_t)(uint16_t)(b - a);
    return (uint16_t)(a + ((d * t) >> 8));
}

Cam blend(const Cam &a, const Cam &b, int t) {
    if (t <= 0) return a;
    if (t >= 256 || a.ortho || b.ortho) return b;      // an overhead map cuts, it does not blend
    Cam c = a;
    V3 tg = {a.target.x + (((b.target.x - a.target.x) * t) >> 8), a.target.y + (((b.target.y - a.target.y) * t) >> 8),
             a.target.z + (((b.target.z - a.target.z) * t) >> 8)};
    c.cx = (int16_t)(a.cx + (((b.cx - a.cx) * t) >> 8));
    c.cy = (int16_t)(a.cy + (((b.cy - a.cy) * t) >> 8));
    c.orbit(tg, lerpAngle(a.yaw, b.yaw, t), lerpAngle(a.pitch, b.pitch, t), a.dist + (((b.dist - a.dist) * t) >> 8),
            a.focal + (((b.focal - a.focal) * t) >> 8));
    return c;
}

// One Sutherland-Hodgman pass: keep the side of the plane where
// a*x + b*y + c*z + d >= 0. Returns the new count (at most n + 1 per pass).
static uint8_t clipPass(const V3 *in, uint8_t n, V3 *out, int32_t a, int32_t b, int32_t c, int32_t d) {
    uint8_t m = 0;
    for (uint8_t i = 0; i < n; i++) {
        const V3 &p = in[i], &q = in[(uint8_t)(i + 1) % n];
        int32_t fp = a * p.x + b * p.y + c * p.z + d, fq = a * q.x + b * q.y + c * q.z + d;
        if (fp >= 0) out[m++] = p;
        if ((fp >= 0) != (fq >= 0)) {
            int32_t num = fp, den = fp - fq;
            while (fix::iabs(num) >= (1 << 19) || fix::iabs(den) >= (1 << 19)) { num /= 2; den /= 2; }
            int32_t t = den ? (num * 4096) / den : 0;
            out[m].x = p.x + (((q.x - p.x) * t) >> 12);
            out[m].y = p.y + (((q.y - p.y) * t) >> 12);
            out[m].z = p.z + (((q.z - p.z) * t) >> 12);
            m++;
        }
    }
    return m;
}

#if CHBALLS_PIXEL_ISO
// Architecture shares one world-anchored lattice, including filled faces.
// Rounding each projected endpoint independently breaks the 2:1 slope at
// wall-piece joints. Quantize the two ground-axis contributions instead.
static void isoVertex(const Cam &c, const V3 &w, int32_t &x, int32_t &y) {
    int32_t k=c.focal*11584/16384;
    int32_t u=(w.x*k+65536)>>17, v=(w.y*k+65536)>>17, d;
    c.project(V3{0,0,w.z},x,y,d);
    x=((x+8)>>4) + 2*((c.rot.m[0][0]<0 ? -u:u)+(c.rot.m[0][1]<0 ? -v:v));
    y=((y+8)>>4) + (c.rot.m[1][0]<0 ? -u:u)+(c.rot.m[1][1]<0 ? -v:v);
    x*=16; y*=16;
}
#endif

// fillConvex()'s pixels exactly, for less: each edge steps down its rows with
// one addition, and a row is written a framebuffer word (8 pixels) at a time.
// From SRAM: it is most of what a 3D scene costs, and flash is 3x slower.
CHGAME_RAMFUNC(viewfill) void fill(const int16_t *xy, uint8_t n, uint8_t colour, int dither) {
    int cx, cy, cw, ch, ymin = 0x7FFF, ymax = -0x7FFF;
    for (uint8_t i = 0; i < n; i++) {
        int y = xy[2 * i + 1];
        if (y < ymin) ymin = y;
        if (y > ymax) ymax = y;
    }
    gfx_getClip(&cx, &cy, &cw, &ch);
    int r0 = (ymin + 7) >> 4, r1 = (ymax - 8) >> 4;      // rows whose centre is inside
    if (r0 < cy) r0 = cy;
    if (r1 > cy + ch - 1) r1 = cy + ch - 1;
    if (r0 > r1) return;
    struct Span { int16_t l, r; } span[128];
    for (int y = r0; y <= r1; y++) { span[y].l = 0x7FFF; span[y].r = -0x7FFF; }
    int px = xy[2 * n - 2], py = xy[2 * n - 1];
    for (uint8_t i = 0; i < n; i++) {
        int qx = xy[2 * i], qy = xy[2 * i + 1];
        int xa = px, ya = py, xb = qx, yb = qy;
        if (py > qy) { xa = qx; ya = qy; xb = px; yb = py; }
        px = qx; py = qy;
        int a = (ya + 7) >> 4, b = (yb - 9) >> 4;        // centres in [ya, yb)
        if (a < r0) a = r0;
        if (b > r1) b = r1;
        if (a > b) continue;
        int32_t dx = (int32_t)((uint32_t)(xb - xa) << 16) / (yb - ya);
        uint32_t x = (uint32_t)xa * 65536u + (uint32_t)dx * (uint32_t)(a * 16 + 8 - ya), step = (uint32_t)dx * 16u;
        for (Span *s = span + a, *e = span + b; s <= e; s++, x += step) {
            int16_t q = (int16_t)(x >> 16);
            if (q < s->l) s->l = q;
            if (q > s->r) s->r = q;
        }
    }
    uint32_t ink = colour * 0x11111111u;
    for (int y = r0; y <= r1; y++) {
        int a = (span[y].l + 7) >> 4, b = (span[y].r - 8) >> 4;
        if (a < cx) a = cx;
        if (b > cx + cw - 1) b = cx + cw - 1;
        if (a > b) continue;
        uint32_t on = dither < 0 ? ~0u : (y + dither) & 1 ? 0xF0F0F0F0u : 0x0F0F0F0Fu;
        uint32_t *p = (uint32_t *)(gfx_fb + y * 64) + (a >> 3), *e = p + ((b >> 3) - (a >> 3));
        uint32_t m = on & ~0u << (a & 7) * 4, end = ~0u >> (7 - (b & 7)) * 4;
        if (p < e) {
            *p = (*p & ~m) | (ink & m);
            m = on;
            if (dither < 0) while (++p < e) *p = ink;
            else while (++p < e) *p = (*p & ~m) | (ink & m);
        }
        m &= end;
        *p = (*p & ~m) | (ink & m);
    }
}

// Camera-space polygon clipped against the near plane and a guard band
// 1000 px round the screen (so no corner reaches fillConvex's 16-bit range
// and long floor quads near the camera keep their shape), then projected.
bool poly(const Cam &c, const V3 *w, uint8_t n, uint8_t colour, int dither) {
    V3 a[16], b[16];
    if (n > 8) n = 8;
    for (uint8_t i = 0; i < n; i++) {
        V3 d = {w[i].x - c.eye.x, w[i].y - c.eye.y, w[i].z - c.eye.z};
        a[i] = c.rot.apply(d);
    }
    uint8_t m = n;
    const int32_t G = 1000, F = c.focal;
    bool clip = false;                      // nearly every polygon is inside the band: nothing to clip
    if (!c.ortho)
        for (uint8_t i = 0; i < n; i++)
            clip |= a[i].z < NEAR || fix::iabs(F * a[i].x) > G * a[i].z || fix::iabs(F * a[i].y) > G * a[i].z;
    if (clip) {
        m = clipPass(a, m, b, 0, 0, 1, -NEAR);
        m = clipPass(b, m, a, -F, 0, G, 0);
        m = clipPass(a, m, b, F, 0, G, 0);
        m = clipPass(b, m, a, 0, -F, G, 0);
        m = clipPass(a, m, b, 0, F, G, 0);
        for (uint8_t i = 0; i < m; i++) a[i] = b[i];
    }
    if (m < 3) return false;
    int16_t xy[32];                         // at most 8 corners and one more a pass
    uint8_t off = 15;                       // the screen edges every corner is past
    for (uint8_t i = 0; i < m; i++) {
        int32_t sx, sy;
        if (c.ortho) {
            sx = c.cx * 16 + ((a[i].x * c.focal) >> 12);
            sy = c.cy * 16 + ((a[i].y * c.focal) >> 12);
#if CHBALLS_PIXEL_ISO
            if(c.pitch==5461) isoVertex(c,w[i],sx,sy);
#endif
        } else {
            int32_t z = a[i].z < NEAR ? NEAR : a[i].z;
            sx = c.cx * 16 + (a[i].x * c.focal * 16) / z;
            sy = c.cy * 16 + (a[i].y * c.focal * 16) / z;
        }
        xy[i * 2] = (int16_t)fix::clamp(sx, -32000, 32000);
        xy[i * 2 + 1] = (int16_t)fix::clamp(sy, -32000, 32000);
        off &= (uint8_t)((sx < 0 ? 1 : sx >= 2048 ? 2 : 0) | (sy < 0 ? 4 : sy >= 2048 ? 8 : 0));
    }
    if (off) return true;
    fill(xy, m, colour, dither);
    return true;
}

void line(const Cam &c, const V3 &a, const V3 &b, uint8_t colour) {
#if CHBALLS_PIXEL_ISO
    if(c.ortho && c.pitch==5461) {
        int32_t x,y,xx,yy;
        isoVertex(c,a,x,y); isoVertex(c,b,xx,yy);
        stroke::line(x>>4,y>>4,xx>>4,yy>>4,colour,stroke::SOLID);
        return;
    }
#endif
    V3 da = {a.x - c.eye.x, a.y - c.eye.y, a.z - c.eye.z}, db = {b.x - c.eye.x, b.y - c.eye.y, b.z - c.eye.z};
    V3 ca = c.rot.apply(da), cb = c.rot.apply(db);
    if (!c.ortho) {
        if (ca.z < NEAR && cb.z < NEAR) return;
        if (ca.z < NEAR || cb.z < NEAR) {
            V3 &p = ca.z < NEAR ? ca : cb, &q = ca.z < NEAR ? cb : ca;
            int32_t t = ((NEAR - p.z) * 4096) / (q.z - p.z);
            p.x += ((q.x - p.x) * t) >> 12; p.y += ((q.y - p.y) * t) >> 12; p.z = NEAR;
        }
    }
    auto px = [&](const V3 &v, int &x, int &y) {
        int32_t sx, sy;
        if (c.ortho) { sx = c.cx * 16 + ((v.x * c.focal) >> 12); sy = c.cy * 16 + ((v.y * c.focal) >> 12); }
        else { sx = c.cx * 16 + (v.x * c.focal * 16) / v.z; sy = c.cy * 16 + (v.y * c.focal * 16) / v.z; }
        x = (int)(fix::clamp(sx, -32000, 32000) >> 4); y = (int)(fix::clamp(sy, -32000, 32000) >> 4);
    };
    int x0, y0, x1, y1;
    px(ca, x0, y0); px(cb, x1, y1);
    // Cohen-Sutherland to the screen: a line projected from near the camera
    // can run thousands of pixels off screen, which gfx_line would walk.
    auto code = [](int x, int y) {
        return (x < 0 ? 1 : x > 127 ? 2 : 0) | (y < 0 ? 4 : y > 127 ? 8 : 0);
    };
    int c0 = code(x0, y0), c1 = code(x1, y1);
    for (uint8_t guard = 0; guard < 6 && (c0 | c1); guard++) {
        if (c0 & c1) return;
        int co = c0 ? c0 : c1, x, y;
        int32_t dx = x1 - x0, dy = y1 - y0;
        if (co & 8)      { x = x0 + (int)(dx * (127 - y0) / (dy ? dy : 1)); y = 127; }
        else if (co & 4) { x = x0 + (int)(dx * (0 - y0) / (dy ? dy : 1)); y = 0; }
        else if (co & 2) { y = y0 + (int)(dy * (127 - x0) / (dx ? dx : 1)); x = 127; }
        else             { y = y0 + (int)(dy * (0 - x0) / (dx ? dx : 1)); x = 0; }
        if (co == c0) { x0 = x; y0 = y; c0 = code(x0, y0); }
        else { x1 = x; y1 = y; c1 = code(x1, y1); }
    }
    if (c0 | c1) return;
    gfx_line(x0, y0, x1, y1, colour);
}

int32_t ball(const Cam &c, int32_t x, int32_t y, int32_t z, int16_t r, const fix::M3 &rot, const sphere::Look &look,
             uint8_t shadowColour, uint8_t glow) {
    int32_t sx, sy, d;
    if (shadowColour != 0xFF) {
        V3 g = {x, y, 0};
        if (c.project(g, sx, sy, d)) {
            int32_t rr = c.size16(r, d);
            // the shadow squashes with the view's tilt, and shrinks as the ball rises
            int32_t sq = c.ortho ? 256 : (fix::iabs(fix::sin16(c.pitch)) >> 6);
            int32_t shrink = 256 - fix::clamp((z * 256) / (r * 8), 0, 160);
            int rx = (int)((rr * shrink) >> 12), ry = (int)((((rr * shrink) >> 8) * (sq < 60 ? 60 : sq)) >> 12);
            // offset away from the light (down-right on screen)
            sphere::shadow((int)((sx + rr / 3) >> 4), (int)((sy + rr / 4) >> 4), rx, ry, shadowColour,
                           (uint8_t)((sx ^ sy) >> 4));
        }
    }
    V3 p = {x, y, z + r};
    if (!c.project(p, sx, sy, d)) return -1;
    int32_t r16 = c.size16(r, d);
    if (sx + r16 < 0 || sy + r16 < 0 || sx - r16 > 128 * 16 || sy - r16 > 128 * 16) return d;
    sphere::draw(sx, sy, r16, c.ballMatrix(rot), look, glow);
    return d;
}

void disc(const Cam &c, int32_t x, int32_t y, int32_t z, int32_t r, uint8_t colour) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return;
    int32_t r16 = c.size16(r, d);
    int32_t sq = c.ortho ? 16384 : fix::iabs(fix::sin16(c.pitch));
    int rx = (int)((r16 + 8) >> 4), ry = (int)(((r16 * sq) >> 14) + 8) >> 4;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    int x0 = (int)(sx >> 4), y0 = (int)(sy >> 4);
    if (x0 + rx < 0 || x0 - rx > 127 || y0 + ry < 0 || y0 - ry > 127) return;
    gfx_fillEllipse(x0, y0, rx, ry, colour);
}

}  // namespace view
