// BLFootball: the field, the players, the cues and the camera (Field.h).
// Smaller code (measured on the release build, P1-11): switches as compare
// chains, not jump tables, and no tree forward propagation (it fattens -Os).
// P2: more passes off, each measured smaller (NOTES.md, size log p2); Screens
// and Field keep the same set so field::draw still inlines into render.
#pragma GCC optimize("no-partial-inlining", "no-move-loop-invariants", "no-ipa-sra", "no-caller-saves", "no-tree-loop-im", "no-tree-dominator-opts", "no-jump-tables", "no-tree-forwprop", "Os")
#include "Field.h"
#include <CHGame.h>
#include <string.h>
#include "Sprites.h"
#include "src/kit/Neon.h"

namespace field {
using namespace fb;

static int32_t cx, cy, tx, ty, vx, vy, lx, ly;   // the camera: centre, target, velocity, lead
static const int32_t ppy = 1638;                // pixels a yard, Q8 (6.4)
static int32_t camL, camT;                      // the screen's top left (world)
// The camera in whole pixels (step j): everything on the turf is placed at
// its own world pixel less these, so it all steps on the same frames by the
// same pixels (each thing rounding (x - camL) on its own made the lines, the
// hashes, the flecks and the men step a frame apart). pxU is along -y (rows).
static int32_t pxL, pxU, lastL, lastT;
static int32_t ax, ay;                          // the anchor: the man the camera rides (else its aim)
static int16_t kx, ky, kvx, kvy;               // the kick: offset and velocity, 1/16 px
static uint8_t scratch[16];
uint8_t focus = 72, flip;
Impact imp;
Decal dec[8];
uint8_t spike, wallHit;
static uint8_t decN;
// The ball's trail: its last 16 places in the air (world, lifted), one a tick.
// Its colours, white hot to plum (the aim arc's dots take 0, 2 and 4).
static const uint8_t TC[8] = {WHITE, WHITE, GOLD, GOLD, ORANGE, HOT, PLUM, PLUM};
static int32_t trl[16][2];
static uint8_t trN;

void track(const Ball &b) {
    if (b.t < 2) trN = 0;
    int32_t *q = trl[trN++ & 15], z = b.state == B_KICK ? b.z / 2 : b.z * 3 / 2;   // a pass drawn 1.5x as high
    q[0] = b.x; q[1] = b.y + (flip ? -z : z);       // lifted up the screen, turned or not
}

// A slide's scuffs: from `back` ticks of his velocity behind him to 4 ahead
// (he slides about that far at friction 13/16), so they show past his body.
void decal(const Man &m, int back) {
    Decal &d = dec[decN++ & 7];
    d.x = m.x - m.vx * back; d.y = m.y - m.vy * back; d.ex = m.x + m.vx * 4; d.ey = m.y + m.vy * 4;
}

// Turned (flip), a pixel p of the unturned picture is at 127 - p: the turf
// still steps whole pixels with the camera, everything with it.
__attribute__((noinline)) int sx(int32_t x) { int v = (int)((x * ppy >> 20) - pxL); return flip ? 127 - v : v; }
__attribute__((noinline)) int sy(int32_t y) { int v = (int)((-y * ppy >> 20) - pxU); return flip ? 127 - v : v; }
static int32_t toWorld(int px) { return (int32_t)px * (YD * 256 / ppy); }

__attribute__((noinline)) void aim(int32_t x, int32_t y, bool cut) {
    tx = ax = x; ty = ay = y;
    if (cut) { cx = x; cy = y; vx = vy = lx = ly = 0; }
}
__attribute__((noinline)) void anchor(const Man &m) { ax = m.x; ay = m.y; }
__attribute__((noinline)) void lead(const Man &m) { lx = m.vx; ly = m.vy; anchor(m); }
void kick(int dx, int dy) { kvx = (int16_t)(kvx + dx); kvy = (int16_t)(kvy + dy); lx /= 2; ly /= 2; }

// The kick's spring, one axis: it peaks about 2 ticks in and swings back
// about 45 % around tick 7 (a thud with a wobble), still by about tick 25.
static void spring(int16_t &k, int16_t &kv) {
    kv = (int16_t)(kv - (k * 80 >> 8) - (kv * 56 >> 8));
    k = (int16_t)(k + kv);
    if (k > -4 && k < 4 && kv > -4 && kv < 4) k = kv = 0;
}

void update(bool glide) {
    // A stiff, critically damped spring: the camera snaps onto a new player
    // and rides the carrier without jitter. It holds through the play's
    // frozen ticks (the hitstop, slow motion's skipped ones), so the turf and
    // the men move on the same frames; the kick's spring runs on.
    if (glide) {
        int32_t gx = tx + lx * 14, gy = ty + ly * 18;
        vx += ((gx - cx) * 30 >> 10) - (vx * 88 >> 8);
        vy += ((gy - cy) * 30 >> 10) - (vy * 88 >> 8);
        cx += vx; cy += vy;
        lx = lx * 7 / 8; ly = ly * 7 / 8;
    }
    spring(kx, kvx); spring(ky, kvy);
    if (imp.vib) imp.vib--;
    if (spike && spike < 21) spike++;
    if (wallHit) wallHit--;
}

// The whole-pixel camera, one axis: the floor of the true one (fl) or a pixel
// past it. `want` (always one of the two) keeps the anchor at the floor of his
// true offset from the camera, so the man it rides never rocks a pixel back
// and forth against the screen as his pixel and the camera's step out of
// phase; but the picture only ever steps the way the camera moved (still:
// it holds), so the turf never rocks either.
__attribute__((noinline)) static int32_t snap(int32_t want, int32_t fl, int32_t old, int32_t move) {
    if ((old == fl || old == fl + 1) && (move > 0 ? want < old : move < 0 ? want > old : true)) return old;
    return want;
}

static void place() {
    // Turned, the aim's row is mirrored too, so it still sits on row `focus`.
    int f = flip ? 127 - focus : focus;
    int32_t halfW = toWorld(64), up = toWorld(f), down = toWorld(128 - f);
    int32_t c = cx, margin = 4 * YD;
    if (c - halfW < -margin) c = halfW - margin;
    if (c + halfW > FIELD_W + margin) c = FIELD_W + margin - halfW;
    int32_t y = cy;
    if (y + up > FIELD_L + 8 * YD) y = FIELD_L + 8 * YD - up;      // 8 yd past the end lines: the walls in view
    if (y - down < -8 * YD) y = down - 8 * YD;
    int32_t k16 = YD * 16 / ppy;                    // world units in 1/16 px
    camL = c - halfW - kx * k16; camT = y + up + ky * k16;
    pxL = snap((ax * ppy >> 20) - ((ax - camL) * ppy >> 20), camL * ppy >> 20, pxL, camL - lastL);
    pxU = snap((-ay * ppy >> 20) - ((camT - ay) * ppy >> 20), -camT * ppy >> 20, pxU, lastT - camT);
    lastL = camL; lastT = camT;
}

const uint8_t *remap(const uint8_t *col, uint8_t skin) {
    for (uint8_t i = 0; i < 16; i++) scratch[i] = i;
    scratch[6] = col[0]; scratch[7] = neon::ramp(col[0]).dk;
    scratch[10] = col[1]; scratch[11] = neon::ramp(col[1]).dk;
    scratch[8] = col[2]; scratch[12] = skin; scratch[13] = neon::ramp(col[0]).lt;
    if (scratch[7] == col[0]) scratch[7] = INK;
    if (scratch[11] == col[1]) scratch[11] = INK;
    return scratch;
}

__attribute__((noinline)) const uint8_t *solid(uint8_t c) {
    memset(scratch, c, 15);                 // sprite4 never reads 15 (the skip)
    return scratch;
}

// A pose: its parts at their offsets from the feet; mirrored, each part's box
// turns about the feet line (x) and the part itself is drawn mirrored.
void pose(int x, int y, uint8_t id, const uint8_t *r, uint8_t flip, int sc) {
    const uint8_t *p = fr::POSE + fr::POSE_AT[id];
    for (uint8_t n = *p++; n--; p += 3) {
        const uint8_t *s = fr::PART_DATA + fr::PART_AT[p[0] & 63];
        int dx = (int8_t)p[1];
        if (flip) dx = -dx - s[0];
        sprite4(s, x + dx * sc / 256, y + (int8_t)p[2] * sc / 256, r, sc, (uint8_t)((p[0] >> 6) ^ flip));
    }
}

// The pose for a man's state. Facing: 0 up, 1 right, 2 down, 3 left (the R pose mirrored).
// Turned (field::flip), he is drawn as his mirror: his facing and his run reversed.
static uint8_t poseFor(const Man &m, uint32_t t, bool off, uint8_t &mir, uint8_t dr) {
    uint8_t face = (m.face ^ flip * 2) & 3, left = face == 3 ? SPR_FLIP_H : 0;
    int32_t vx = flip ? -m.vx : m.vx, vy = flip ? -m.vy : m.vy;
    int32_t ax = vx < 0 ? -vx : vx, ay = vy < 0 ? -vy : vy;
    uint8_t &flip = mir;
    flip = 0;
    switch (m.pose) {
    case P_STANCE: return off ? fr::STANCE_U : fr::LOAD_D;
    case P_LOAD:
        if (face & 1) { flip = left; return fr::LOAD_R; }
        return face ? fr::LOAD_D : fr::STANCE_U;
    case P_BLOCK: return face == 2 ? fr::LOAD_D : fr::STANCE_U;
    // THROW and KICK are back views; turned, the throw and the kick come down
    // the screen, so he faces the camera (the arm up; the stride's leg out).
    case P_THROW: return field::flip ? fr::CATCH : fr::THROW;
    case P_CATCH: return fr::CATCH;
    case P_KICK: return field::flip ? fr::RUN_D : fr::KICK;
    case P_CHEER: return fr::FLEX;
    case P_DIVE:                            // by the way he flies (+y is up the screen); still: as he faces
        if (ax | ay) {
            if (2 * ax >= ay) { flip = vx < 0 ? SPR_FLIP_H : 0; return fr::FLY_R; }
            return vy > 0 ? fr::FLY_U : fr::FLY_D;
        }
        // fall through
    case P_DOWN:
        if (face & 1) { flip = left; return fr::FLY_R; }
        return face ? fr::FLY_D : fr::FLY_U;
    case P_HIT:                             // by the knock: he faces the hitter
        if (ay >= ax) return vy < 0 ? fr::RECOIL_U : fr::RECOIL_D;
        flip = vx > 0 ? SPR_FLIP_H : 0;   // legs toward the hitter
        return fr::RECOIL_R;
    case P_TUMBLE: {
        // Head over heels, a quarter turn every 3 ticks (face 3 tumbles left); the
        // engine rests the act's tick on the last turn, so he ends lying down.
        static const uint8_t CYC[4] = {fr::RECOIL_R, fr::FLY_R, fr::RECOIL_RV, fr::FLY_RV};
        flip = left;
        return CYC[(m.at / 3 + 1) & 3];
    }
    case P_STIFF: flip = left; return fr::STIFF_R;
    default: break;
    }
    if ((m.st & JUKED) && m.cool > 8) { flip = vx < 0 ? SPR_FLIP_H : 0; return fr::JUKE_R; }   // away from the diver
    // Standing and the run: RUN, STAND, RUN2, STAND; quicker at full tilt.
    static const uint8_t CYCLE[3][4] = {{fr::STAND_U, fr::STAND_R, fr::STAND_D, fr::STAND_R},
                                        {fr::RUN_U, fr::RUN1_R, fr::RUN_D, fr::RUN1_R},
                                        {fr::RUN_U2, fr::RUN2_R, fr::RUN_D2, fr::RUN2_R}};
    flip = left;
    uint8_t ph = m.pose == P_RUN ? (uint8_t)(t / (dist(m.vx, m.vy) > 700 ? 3 : 4) & 3) : 1;
    if (dr) ph = dr > 1 ? (uint8_t)(t & 2) : 0;     // a drift: braced on planted feet; charged, they judder
    return CYCLE[ph & 1 ? 0 : ph / 2 + 1][face];
}

// The numbers along the sidelines, turned to read from their sideline (3x5 at 2x).
static void digit(int x, int y, char ch, int8_t dir, uint8_t c) {
    const uint8_t *g = glyph35(ch);
    if (!g) return;
    for (uint8_t col = 0; col < 3; col++)
        for (uint8_t row = 0; row < 5; row++)
            if (g[col] >> row & 1) {
                int px = dir > 0 ? x + 8 - row * 2 : x + row * 2, py = dir > 0 ? y + col * 2 : y + 4 - col * 2;
                gfx_fillRect(px, py, 2, 2, c);
            }
}

__attribute__((noinline)) static void ground(const Look &look, bool blink) {
    int x0 = sx(0), x1 = sx(FIELD_W), w = x1 - x0 + 1;
    int32_t yTop = camT, yBot = camT - toWorld(128);
    gfx_clear(NIGHT);
    // The track (the crowd and its fans went for room: fallback F1, step d).
    gfx_fillRect(x0 - 14, 0, 14, 128, PLUM);
    gfx_fillRect(x1 + 1, 0, 14, 128, PLUM);
    // Grass in five-yard mowing bands, flecked: 1x2 blades on a 4 px grid
    // anchored to the turf (world px, as sx/sy), in a quarter of the cells,
    // half a step lighter than their band and half a step darker.
    for (int32_t y = GOAL_OWN; y < GOAL_OPP; y += 5 * YD) {
        if (y + 5 * YD < yBot || y > yTop) continue;
        int a = sy(y + 5 * YD), b = sy(y);
        uint8_t band = ((y / (5 * YD)) & 1) ? SURF : SURF_DK;
        gfx_fillRect(x0, a, w, b - a, band);
        for (int r = a + (int)(-(pxU + a) & 3); r < b; r += 4)
            for (int c = (int)(-pxL & 3); c < 128; c += 4) {
                uint32_t h = (uint32_t)((pxL + c) >> 2) * 0x9E3779B1u ^ (uint32_t)((pxU + r) >> 2) * 0x85EBCA77u;
                int fx = c + (int)(h & 3);
                if ((h >> 29) < 2 && fx >= x0 && fx <= x1)
                    gfx_fillRect(fx, r - (int)(h >> 2 & 1), 1, 2, h & 16 ? band + 1 : band == SURF ? SURF_DK : NIGHT);
            }
    }
    // End zones: the team's dark colour (the name: names(); the fill clips).
    for (uint8_t e = 0; e < 2; e++) {
        int a = sy(e ? FIELD_L : GOAL_OWN);
        gfx_fillRect(x0, a, w, sy(e ? GOAL_OPP : 0) - a, neon::ramp(look.endColour[e]).dk);
    }
    // Every yard: a line each five, its paint bleeding into the grass (the goal
    // lines doubled), the numbers each ten, the hashes between; the borders.
    const int hash[4] = {sx(HASH) - 2, sx(FIELD_W - HASH) - 1, sx(YD) - 2, sx(FIELD_W - YD) - 1};
    int lx0 = sx(9 * YD) - 5, rx0 = sx(FIELD_W - 9 * YD) - 4;
    for (uint8_t k = 0; k <= 100; k++) {
        int32_t y = GOAL_OWN + k * YD;
        if (y < yBot - 3 * YD || y > yTop + 3 * YD) continue;
        int r = sy(y);
        if (k % 5) {
            for (int q : hash) gfx_hline(q, r, 4, WHITE);
            continue;
        }
        gfx_hline(x0, r + 1, w, SURF_LT);
        gfx_hline(x0, r, w, WHITE);
        if (k % 100 == 0) gfx_hline(x0, r - 1, w, WHITE);
        else if (k % 10 == 0) {
            uint8_t n = k <= 50 ? k : (uint8_t)(100 - k);
            char a = (char)('0' + n / 10), b = (char)('0' + n % 10);
            digit(lx0, r - 14, a, 1, WHITE); digit(lx0, r + 2, b, 1, WHITE);
            digit(rx0, r - 14, b, -1, WHITE); digit(rx0, r + 2, a, -1, WHITE);
        }
    }
    // The slides' scuffs: two strokes, 3 px apart on the slant, half a step
    // darker than their band (an empty slot is at x 0).
    for (const Decal &d : dec) {
        if (!d.x) continue;
        int x = sx(d.x), y = sy(d.y), ex = sx(d.ex), ey = sy(d.ey);
        uint8_t c = (d.y / (5 * YD)) & 1 ? SURF_DK : NIGHT;
        gfx_line(x, y - 2, ex, ey - 2, c); gfx_line(x + 3, y + 1, ex + 3, ey + 1, c);
    }
    // The walls 3 yd past the end lines (where a scorer rolls to): padded, hot,
    // a white edge on the field side, ink seams; a slam strobes them white.
    // Over each, its goalpost on the end line (it stands in front), leaning
    // away from us: the post from its base on the end line up to the
    // crossbar, the uprights on from its ends. Three passes for depth: the
    // shadow, the orange side, the gold face, each a pixel up and left.
    for (uint8_t e = 0; e < 2; e++) {
        int r = e ? sy(FIELD_L + 3 * YD) - 6 : sy(-3 * YD), lean = e ? -1 : 1;
        gfx_fillRect(x0 - 14, r, w + 28, 6, wallHit & 2 ? WHITE : HOT);
        gfx_hline(x0 - 14, r + (e ? 5 : 0), w + 28, WHITE);
        for (int x = x0 - 10; x < x1 + 14; x += 8) gfx_vline(x, r + 1, 4, INK);
        for (uint8_t k = 3; k--;) {
            int q = sy(e ? FIELD_L : 0) + lean * 7 + k;
            int pa = sx(MID_X - 3 * YD) + k, pb = sx(MID_X + 3 * YD) + k, pm = (pa + pb) >> 1;
            uint8_t c = k > 1 ? INK : k ? ORANGE : GOLD;
            gfx_fillRect(pm, lean > 0 ? q - 7 : q, 2, 7, c);
            gfx_hline(pa, q, pb - pa + 1, c);
            const int tops[2] = {pa, pb};
            for (int u : tops) gfx_line(u, q, u - (u - 64) / 12, q + lean * 16, c);
        }
    }
    int top = sy(FIELD_L), side = sy(0) - top + 3;
    gfx_fillRect(x0 - 3, top, 3, side, WHITE);
    gfx_fillRect(x1 + 1, top, 3, side, WHITE);
    // The line of scrimmage (aqua) and the line to gain (gold) blink white
    // together while the play is on: 12 ticks each way (2.5 Hz).
    if (look.los) gfx_fillRect(x0, sy(look.los) - 1, w, 2, blink ? WHITE : AQUA);
    if (look.toGain && look.toGain < GOAL_OPP) gfx_fillRect(x0, sy(look.toGain) - 1, w, 2, blink ? WHITE : GOLD);
}

// The end zones' names, drawn after the turn (field::flip) so they read
// upright either way: once, huge (50 px tall, about 330 wide: nearly the
// whole end zone), each font pixel a block dithered half and half in NIGHT
// (darker than either fill, PLUM or VIOLET), no shadow. The checker is anchored
// to the turf's pixels (pxL + pxU, the same parity turned), so it rides
// with the field and never crawls.
static void names(const Look &look) {
    // (>> 1, not / 2: halving a negative sum rounds the other way, a step off.)
    int mx = (sx(0) + sx(FIELD_W)) >> 1;
    for (uint8_t e = 0; e < 2; e++) {
        int my = (sy(e ? GOAL_OPP : 0) + sy(e ? FIELD_L : GOAL_OWN)) >> 1;
        const char *s = look.endName[e];
        int w = text35Width(s), cw = 330 / w, x = mx - (cw * w >> 1);
        // Row by row on the screen; along each, the name's columns (a blank
        // one between letters), each font pixel a block cw by 10.
        int top = my - 25;
        for (int py = top < 0 ? 0 : top; py < top + 50 && py < 128; py++) {
            uint8_t *row = gfx_fb + py * GFX_FB_STRIDE, m = (py + pxL + pxU) & 1 ? 0xF0 : 0x0F, bit = (uint8_t)(1 << (py - top) / 10);
            for (int i = 0, a = x; i < w; i++, a += cw)
                if ((i & 3) != 3 && glyph35(s[i >> 2])[i & 3] & bit)
                    for (int k = a < 0 ? 0 : a >> 1; k < 64 && k <= (a + cw - 1) >> 1; k++) row[k] = (uint8_t)((row[k] & ~m) | (NIGHT * 0x11 & m));
        }
    }
}

// An arrow at the screen's edge toward something off it.
static void edge(int x, int y, uint8_t c) {
    int ex = x < 5 ? 4 : x > 123 ? 123 : x, ey = y < 14 ? 14 : y > 110 ? 110 : y;
    if (ex == x && ey == y) return;
    gfx_fillRect(ex - 3, ey - 3, 7, 7, INK);
    gfx_fillRect(ex - 2, ey - 2, 5, 5, c);
}

// The target: a small inked gold triangle pointing down, its tip at (x, y)
// (the defense's carrier, the passer's receiver); white: solid white.
static void marker(int x, int y, uint8_t c) { pose(x, y, fr::MARK, c == WHITE ? solid(WHITE) : nullptr); }

static uint8_t openColour(int16_t o) { return o > 24 ? AQUA : o > 0 ? GOLD : HOT; }

// The smash frame's remaps. NEG: an ink field, white figures (the plum stands
// go dark, shadows stay NIGHT); INVERT: a white field, ink figures, CHROME shadows.
static const uint8_t SMASH[2][16] = {
    {WHITE, INK, INK, INK, INK, WHITE, WHITE, INK, WHITE, WHITE, WHITE, NIGHT, WHITE, WHITE, WHITE, WHITE},
    {INK, WHITE, WHITE, WHITE, WHITE, INK, INK, CHROME, INK, INK, INK, CHROME, INK, INK, INK, INK},
};
// The spark's eight rays: right, then round clockwise on the screen.
static const int8_t DIR8[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
// The dive's cues on our carrier: the "!" over a diver winding up on him
// (white once his aim locks), and the diver strobing white through his window.
__attribute__((noinline)) void draw(const Play &p, const Look &look, uint32_t frame, bool live) {
    place();
    // The turf is drawn unturned, then turned as a whole (the framebuffer
    // reversed, each byte's two pixels swapped); the names, the men, the ball
    // and the cues are drawn turned (sx, sy), the men facing as their mirror.
    uint8_t f = flip;
    flip = 0;
    ground(look, live && frame % 24 < 12);
    flip = f;
    if (f)
        for (uint8_t *lo = gfx_fb, *hi = lo + GFX_FB_BYTES; lo < hi;) {
            uint8_t a = *lo, b = *--hi;
            *lo++ = (uint8_t)(b >> 4 | b << 4); *hi = (uint8_t)(a >> 4 | a << 4);
        }
    names(look);
    // The passer's read (the human's QB, the ball still his): the cues below.
    bool read = live && p.human == QB && passing(p);
    // Players far to near so the nearer overlap; the airborne and the pile on
    // top; the passer's chosen man over all (his glow never hides behind the
    // QB or a rusher in front of him).
    uint8_t order[N];
    auto key = [&](uint8_t j) { return read && j == (uint8_t)p.sel ? INT32_MIN : (p.m[j].y ^ -(int32_t)flip) - p.m[j].z * (YD / 2); };
    for (uint8_t i = 0; i < N; i++) {
        uint8_t k = i;
        while (k > 0 && key(order[k - 1]) < key(i)) { order[k] = order[k - 1]; k--; }
        order[k] = i;
    }
    static const uint8_t SKIN[4] = {PEACH, ORANGE, PEACH, PLUM};
    for (uint8_t k = 0; k < N; k++) {
        uint8_t i = order[k];
        const Man &m = p.m[i];
        int x = sx(m.x), y = sy(m.y), z = m.z;
        if (x < -10 || x > 138 || y < -4 || y > 146) continue;
        bool off = offense(i);
        // The contact shadow stays on the turf as he lifts, and under a man
        // running to the pile (none for one lying on the pile, or riding the
        // victim: lifted and done, it would fall across the bodies).
        if (!(m.z && m.act >= A_LIE)) gfx_fillRect(x - 4, y + 1, 9, 2, NIGHT);
        if (i == (uint8_t)p.human && live) {
            uint8_t c = (frame >> 2 & 1) ? FX_A : WHITE;
            gfx_hline(x - 6, y + 3, 13, c); gfx_pixel(x - 7, y + 2, c); gfx_pixel(x + 7, y + 2, c);
        }
        uint8_t fl, id = poseFor(m, frame + i * 3, off != flip, fl, live ? dust(p, i) : 0);
        // The chosen receiver: outlined in gold (before his remap: they share
        // the scratch), strobing white.
        if (read && i == (uint8_t)p.sel)
            for (uint8_t o = 0; o < 8; o += 2) pose(x + DIR8[o][0], y - z + DIR8[o][1], id, solid(GOLD), fl);
        const uint8_t *r = remap(look.colour[off ? 0 : 1], SKIN[(i * 3 + off) & 3]);
        int dx = 0, dy = -z;
        if (i == imp.v) {
            // The hit: the victim goes WHITE (then HOT if he is ours) and
            // shivers a pixel along the knock through the hitstop.
            if (imp.flashV) r = solid(WHITE); else if (imp.hotV) r = solid(HOT);
            if (imp.vib) { int s = imp.vib & 1 ? 1 : -1; dx = s * imp.dx; dy += s * imp.dy; }
        }
        if (i == imp.h && imp.flashH) r = solid(WHITE);
        if (read && i == (uint8_t)p.sel && (frame & 4)) r = solid(WHITE);
        // Locked on our carrier: his window (Screens shuts it when the play
        // ends and on a perfect juke).
        if (p.qte && i == (uint8_t)p.lunger && (frame & 2)) r = solid(WHITE);
        pose(x + dx, y + dy, id, r, fl);
        if (i == (uint8_t)p.carrier) {
            // The ball at his hands; spiked after a touchdown, bouncing at his feet.
            static const uint8_t BOUNCE[11] = {0, 3, 5, 6, 5, 3, 0, 2, 3, 2, 0};
            if (spike && !m.act) pose(x + 6, y - BOUNCE[spike / 2], fr::BALL_V, nullptr);
            else pose(x + dx, y + dy, fr::HANDS[id], r, fl);
        }
        if (live && m.act == A_SET && !(m.fl & F_BEATEN) && m.mate == p.carrier && p.carrier == p.human) {
            // The "!": a hot bar and dot in a box, ink until his aim locks, then
            // white; gone once a juke has beaten him.
            int bx = x - 2, by = y - 24 - z;
            uint8_t c = (m.fl & F_LOCKED) ? WHITE : INK;
            gfx_fillRect(bx, by, 5, 9, HOT);
            gfx_rect(bx, by, 5, 9, c);
            gfx_hline(bx + 1, by + 5, 3, c);
        }
    }
    const Ball &b = p.b;
    if (b.state == B_AIR || b.state == B_KICK) {
        // In the air: a pass spirals (two frames, 3 ticks each) or, thrown up
        // or down the field, flies end on; a kick tumbles end over end. Its
        // shadow on the turf narrows once it is high. A kick's height is drawn
        // at half scale, so it and its shadow share the screen.
        int x = sx(b.x), y = sy(b.y), lift = (int)((b.z * ppy) >> (b.state == B_KICK ? 21 : 20)), hi = lift > 12;
        if (b.state == B_AIR) lift += lift >> 1;            // a pass's arc exaggerated: 1.5x its height
        gfx_fillRect(x - 2 + hi, y, 5 - 2 * hi, 2, NIGHT);
        // Its trail (a pass or a kick): from the ball back through its last 16
        // places along its arc, with depth: 3 px thick and white hot where it
        // flew highest (nearest us), 2, then 1 and dimmer toward the ends of
        // its flight, fading to plum down its tail (thick across the line; the
        // ball draws over its head). Under it on the turf its shadow, a dot a
        // place. (Place trN - k is tick b.t - k + 1: one a play tick.)
        for (uint8_t k = 1; k < 16 && k < trN && (p.thrown || b.state == B_KICK); k++) {
            const int32_t *a = trl[(trN - k) & 15], *c = trl[(trN - k - 1) & 15];
            int32_t tt = (int32_t)b.t - k, s = tt * 256 / b.T, h = s * (256 - s);
            int x0 = sx(a[0]), y0 = sy(a[1]), x1 = sx(c[0]), y1 = sy(c[1]), n = 1 + (h > 6000) + (h > 12000), ci = (k >> 2) + 6 - 2 * n;
            gfx_pixel(x1, sy(b.y0 + ((b.y1 - b.y0) * s >> 8)), NIGHT);
            bool steep = (y1 - y0) * (y1 - y0) > (x1 - x0) * (x1 - x0);
            for (int w = n > 2 ? -1 : 0; w < n - (n > 2); w++) gfx_line(x0 + steep * w, y0 + !steep * w, x1 + steep * w, y1 + !steep * w, TC[ci]);
        }
        // Bigger the higher it flies: a pass 1.6x off the hand, 3x at a bomb's
        // peak (the snap and a pitch from 1.1x). From 2x up (near the top,
        // nearest us) it is the big ball, twice the size and detail, drawn at
        // half the scale: it zooms at us and away again. Its spiral (and a
        // kick's tumble, square on and end on) flips it upside down.
        int32_t ax = b.x1 - b.x0, ay = b.y1 - b.y0, sc = (p.thrown || b.state == B_KICK ? 384 : 256) + lift * 5;
        uint8_t k = b.t >> 2 & 3, sp = b.t / 3 & 1;
        bool vert = (ax < 0 ? -ax : ax) < (ay < 0 ? -ay : ay);
        if (b.state == B_KICK) vert = (k ^ k >> 1) & 1, sp = k >> 1;
        if (sc >= 512) {
            const uint8_t *s = fr::PART_DATA + fr::PART_AT[vert ? fr::PT_BALL_BIG_V : fr::PT_BALL_BIG_H];
            int h = sc > 768 ? 384 : sc >> 1;
            sprite4(s, x - (s[0] * h >> 9), y - lift - (s[1] * h >> 9), nullptr, h, sp);
        } else pose(x, y - lift, b.state == B_KICK ? (uint8_t)(fr::BALL_H + k) : vert ? (sp ? fr::BALL_V2 : fr::BALL_V) : (uint8_t)(fr::BALL_H - sp), nullptr, 0, sc);
        edge(x, y - lift, ORANGE);
    }
    if (imp.flashV) imp.flashV--; else if (imp.hotV) imp.hotV--;
    if (imp.flashH) imp.flashH--;
    // The smash frame: the field turned to a silhouette for a frame or two
    // (the spark and the pops draw over it in colour).
    if (imp.smash) gfx_remapRect(0, 9, 128, 119, SMASH[--imp.smash]);
    // The spark: a comic star at helmet height that breaks outward over three
    // frames: the star (white spokes), the spokes flying off, a ring of dots.
    if (imp.spark) {
        uint8_t f = (uint8_t)(3 - imp.spark--), r = imp.r;
        int x = sx(imp.x), y = sy(imp.y) - 9;
        for (uint8_t k = 0; k < 8; k++) {
            int ux = DIR8[k][0], uy = DIR8[k][1];
            bool diag = k & 1;
            int b = (diag ? r * 2 / 3 : r) + f + (f && !diag);
            int a = f == 2 ? b++ : f ? (diag ? r / 3 : r / 2) : 0;     // the last frame: a dash at the tip
            gfx_line(x + ux * a, y + uy * a, x + ux * b, y + uy * b, f || diag ? imp.c : WHITE);
        }
        if (!f) gfx_fillRect(x - 1, y - 1, 3, 3, WHITE);
    }
    if (!live) return;
    // The cues. The passer: each receiver's ring by how open he is, the D-pad
    // way to pick him, and the sack clock over the passer.
    if (read) {
        // The read: the picked receiver glows (gold outline, white strobe: the
        // men above), a big arrow over him and a dotted line from the passer;
        // the others' D-pad way in chrome; an arrow at the edge for one off
        // the screen (the picked one strobing). At the bottom, over the sack
        // clock (a bar along the edge), the D-pad with its DOWN lit: the back
        // is a pick too. Its down key flashes white, and is gold when he is it.
        static const uint8_t R[3] = {WL, RB, WR};
        static const char *const KEY[3] = {"<", "V", ">"};
        gfx_fillRect(0, 125, 128, 3, INK);
        int wbar = p.sackT ? 126 * p.sack / p.sackT : 0;
        gfx_fillRect(1, 126, wbar, 2, wbar > 80 ? AQUA : wbar > 40 ? GOLD : HOT);
        sprite4(fr::PART_DATA + fr::PART_AT[fr::PT_DPAD_DOWN], 57, 109);
        gfx_fillRect(63, 120, 3, 3, p.sel == RB ? GOLD : frame & 16 ? WHITE : CHROME);
        for (uint8_t k = 0; k < 3; k++) {
            const Man &r = p.m[R[k]];
            uint8_t c = openColour(openness(p, R[k]));
            bool sel = p.sel == (int8_t)R[k];
            int x = sx(r.x), y = sy(r.y) - 20;
            if (x < 2 || x > 126 || y < 0 || y > 112) edge(x, y, sel && (frame & 4) ? WHITE : c);
            else if (sel) {
                // The chosen one: a marching dotted line from the passer's hands,
                // a lock-on's four corners breathing round him and a big arrow
                // riding the top ones (white on his strobe, else gold). Within
                // 16 px of the passer (the back at the snap) or under the
                // score bar, the arrow points at him from his side, away from
                // the passer, and there is no line.
                const Man &q = p.m[QB];
                int qx = sx(q.x), qy = sy(q.y) - 12, o = 3 - (int)(frame >> 1 & 3), ay = y - 2 - o, dx = x - qx, dy = y + 8 - qy;
                bool close = dx * dx + dy * dy < 256;
                uint8_t lc = frame & 4 ? WHITE : GOLD;
                // The line is the throw's arc: lifted as the ball would fly (its
                // peak 6.4 px a whole 5 yd of the throw, at least one), the dots
                // bigger and brighter near the top (nearer us), its shadow
                // dotted on the turf under it.
                if (!close) {
                    int32_t pk = dist(r.x - q.x, r.y - q.y) / (5 * YD);
                    int lift = (int)(pk ? pk : 1) * 48 / 5;              // the ball's 1.5x
                    // Seven 2-px gold dots marching to him (a step every 2 ticks), blinking.
                    for (int s = frame >> 1 & 7; s < 60; s += 8) {
                        int h = s * (64 - s), px = qx + ((x - qx) * s >> 6), py = qy + ((y + 10 - qy) * s >> 6);
                        gfx_pixel(px, py + 11, NIGHT);
                        if (frame & 8) gfx_fillRect(px, py - (lift * h >> 10), 2, 2, GOLD);
                    }
                }
                for (uint8_t c = 0; c < 4; c++) {
                    int ux = c & 1 ? 1 : -1, uy = c & 2 ? 1 : -1, cx = x + ux * (9 + o), cy = y + 12 + uy * (12 + o);
                    gfx_fillRect(ux > 0 ? cx - 4 : cx, cy, 5, 2, lc);
                    gfx_fillRect(ux > 0 ? cx - 1 : cx, uy > 0 ? cy - 3 : cy, 2, 5, lc);
                }
                if (close || y < 23) {   // (y, not ay: no flicker as it breathes)
                    // An inked triangle, 8 by 15, its tip at his shoulder.
                    int s = dx < 0 ? -1 : 1;
                    if (x + s * 24 > 127 || x + s * 24 < 0) s = -s;
                    int tx = x + s * (8 + o), ty = y + 10 < 17 ? 17 : y + 10;
                    for (int i = 0; i < 8; i++) {
                        gfx_vline(tx + s * i, ty - i, 2 * i + 1, INK);
                        if (i && i < 7) gfx_vline(tx + s * i, ty - i + 1, 2 * i - 1, lc);
                    }
                } else pose(x, ay, fr::MARK, lc == WHITE ? solid(WHITE) : nullptr, 0, 512);
            } else { gfx_rect(x - 4, y, 9, 8, CHROME); text35(x - 1, y + 2, KEY[k], CHROME); }   // the others: their D-pad way, in chrome
        }
    }
    // The juke: B in the window of a diver locked on the human's carrier. A gold
    // button over him and a ring closing on it with the window (white, gold, hot).
    if (p.qte && p.carrier >= 0) {
        const Man &c = p.m[p.carrier];
        int x = sx(c.x), y = sy(c.y) - 22 - c.z, q = p.qte;
        for (int k = 0; k < 2; k++) gfx_fillRect(x - 3 - k, y - 4 + k, 7 + 2 * k, 9 - 2 * k, GOLD);
        text35(x - 1, y - 2, "B", INK);
        gfx_rect(x - 4 - q, y - 4 - q, 9 + 2 * q, 9 + 2 * q, q > 4 ? WHITE : q > 3 ? GOLD : HOT);
    }
    // The dive (A within 5 yd): a small gold triangle over the carrier (never
    // over your own man: a return); where a dive is a perfect hit (1 to 2.2 yd,
    // and he is not mid-juke) it strobes white and an "A" stands over it.
    if (p.humanSide == 1 && p.human >= 0 && p.carrier >= 0 && p.carrier != p.human && !offense((uint8_t)p.human) && !(p.m[p.human].st & DIVING)) {
        const Man &c = p.m[p.carrier], &h = p.m[p.human];
        int32_t d = dist(c.x - h.x, c.y - h.y);
        if (d < 5 * YD) {
            bool gold = d >= YD && d <= YD * 11 / 5 && !(c.st & JUKED);
            int x = sx(c.x), y = sy(c.y) - 16 - c.z;
            marker(x, y, gold && (frame & 2) ? WHITE : GOLD);
            if (gold) text35(x - 1, y - 11, "A", GOLD);
        }
    }
    // The human's man wholly off the screen (the deep safety at the snap, the
    // QB under a long pass): an arrow to him. Not for your QB before the snap:
    // he stands under the camera's frame behind his center, and the arrow
    // would sit on the center's helmet every snap. (No tap meter: taps are free.)
    if (p.human >= 0) {
        const Man &h = p.m[p.human];
        int x = sx(h.x), y = sy(h.y);
        if ((p.phase || p.human != QB) && (x < -6 || x > 134 || y < 9 || y - 16 > 127)) edge(x, y - 8, FX_A);
    }
}

}  // namespace field
