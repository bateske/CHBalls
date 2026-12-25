// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls kit: pops, the signature particle (Pop.h).
#pragma GCC optimize("Os")
#include "Pop.h"
#include "BallFeatures.h"
#include <CHGame.h>
#include "Neon.h"

namespace pop {

static_assert(CHBALLS_POP_POOL > 0 && CHBALLS_POP_POOL <= 255, "particle pool size");
static const uint8_t POOL = CHBALLS_POP_POOL;

struct Dot {
    int16_t x, y;           // 1/16 px
    int8_t vx, vy;          // 1/16 px per tick
    uint8_t life, life0;    // ticks left, ticks at birth
    uint8_t colour;         // a palette slot, or RAINBOW | phase
    uint8_t size;           // px across at birth
    uint8_t gravity;
    uint8_t age;
};
static Dot dots[POOL];
static int16_t blastX, blastY;
static uint8_t blastT;

static const uint8_t HUES[5] = {HOT, ORANGE, GOLD, AQUA, VIOLET};
// Row widths of a round dot 1, 2, 3 and 4 px across.
static const uint8_t ROWS[10] = {1, 2, 2, 1, 3, 1, 2, 4, 4, 2};

static int8_t clamp8(int v) { return (int8_t)(v < -127 ? -127 : v > 127 ? 127 : v); }

void spawn(int x, int y, int vx, int vy, uint8_t life, uint8_t colour, uint8_t size, uint8_t gravity) {
    if (!life) return;
    Dot *d = nullptr;
    for (auto &p : dots) if (!p.life) { d = &p; break; }
    if (!d) d = &dots[fx::rnd() % POOL];
    d->x = (int16_t)(x * 16); d->y = (int16_t)(y * 16);
    d->vx = clamp8(vx); d->vy = clamp8(vy);
    d->life = d->life0 = life;
    d->colour = colour == RAINBOW ? (uint8_t)(RAINBOW | (fx::rnd() % 5)) : colour;
    d->size = size < 1 ? 1 : size > 4 ? 4 : size;
    d->gravity = gravity;
    d->age = 0;
}

void burst(int x, int y, uint8_t n, int speed, uint8_t colour) {
    for (uint8_t i = 0; i < n; i++) {
        int a = (int)(i * 256 / n) + fx::rndRange(0, 12);
        int sp = speed / 2 + fx::rndRange(0, speed / 2 + 1);
        spawn(x, y, fx::isin(a + 64) * sp / 256, fx::isin(a) * sp / 256,
              (uint8_t)fx::rndRange(20, 36), colour, (uint8_t)fx::rndRange(3, 5));
    }
}

void rainbow(int x, int y, uint8_t n) {
    burst(x, y, n, 56, RAINBOW);
    // A clean light front gives the impact scale; the dots carry its debris.
    // Replaces twelve extra particles, leaving the pool free for the action.
    blastX = (int16_t)x; blastY = (int16_t)y; blastT = 20;
}

void fountain(int x, int y, uint8_t n) {
    for (uint8_t i = 0; i < n; i++)
        spawn(x + fx::rndRange(-4, 5), y, fx::rndRange(-28, 29), fx::rndRange(-64, -32),
              (uint8_t)fx::rndRange(40, 70), RAINBOW, 4, 3);
}

void trail(int x, int y, uint8_t colour) {
    spawn(x, y, fx::rndRange(-6, 7), fx::rndRange(-6, 7), (uint8_t)fx::rndRange(10, 17), colour, 3);
}

void update() {
    if (blastT) --blastT;
    for (auto &p : dots) {
        if (!p.life) continue;
        p.life--; p.age++;
        p.x = (int16_t)(p.x + p.vx); p.y = (int16_t)(p.y + p.vy);
        if (p.gravity) p.vy = clamp8(p.vy + p.gravity);
        else if (p.age & 1) { p.vx = (int8_t)(p.vx - p.vx / 6); p.vy = (int8_t)(p.vy - p.vy / 6); }
    }
}

void scroll(int dy) {
    for(auto &p:dots)if(p.life)p.y=(int16_t)(p.y+dy*16);
    if(blastT)blastY=(int16_t)(blastY+dy);
}

void scrollX(int dx) {
    for (auto &p : dots) if (p.life) p.x = (int16_t)(p.x + dx * 16);
    if (blastT) blastX = (int16_t)(blastX + dx);
}

bool bounds(int &x0, int &y0, int &x1, int &y1) {
    x0 = y0 = 32767;
    x1 = y1 = -32768;
    if (blastT) {
        int r = 4 + (20 - blastT) * 2 + 8;
        x0 = blastX - r; x1 = blastX + r; y0 = blastY - r; y1 = blastY + r;
    }
    for (auto &p : dots) {
        if (!p.life) continue;
        int x = p.x >> 4, y = p.y >> 4;
        if (x - 2 < x0) x0 = x - 2;
        if (x + 2 > x1) x1 = x + 2;
        if (y - 4 < y0) y0 = y - 4;
        if (y + 2 > y1) y1 = y + 2;
    }
    return x0 <= x1;
}

void draw() {
    if (blastT) {
        int age = 20 - blastT, r = 4 + age * 2;
        uint8_t c = age < 3 ? WHITE : age < 10 ? FX_B : FX_A;
        gfx_circle(blastX, blastY, r, c);
        if (age < 10) {
            gfx_hline(blastX - r - 7, blastY, 5, c);
            gfx_hline(blastX + r + 3, blastY, 5, c);
            gfx_vline(blastX, blastY - r - 4, 3, c);
            gfx_vline(blastX, blastY + r + 2, 3, c);
        }
    }
    for (auto &p : dots) {
        if (!p.life) continue;
        int d = (p.size * p.life + p.life0 - 1) / p.life0;      // shrinks to a speck
        if (d < 1) d = 1;
        uint8_t c = p.colour;
        if (p.age < 2) c = WHITE;                               // the pop
        else if (c & RAINBOW) c = HUES[(p.age / 3 + (c & 7)) % 5];
        int x = p.x >> 4, y = (p.y >> 4) - d / 2;
        const uint8_t *row = ROWS + d * (d - 1) / 2;
        for (int i = 0; i < d; i++) gfx_hline(x - row[i] / 2, y + i, row[i], c);
    }
}

bool alive() {
    if (blastT) return true;
    for (auto &p : dots) if (p.life) return true;
    return false;
}

void clear() {
    blastT = 0;
    for (auto &p : dots) p.life = 0;
}

}  // namespace pop
