// BLGolf: clubs, ball flight, roll and the AI (Golf.h).
#pragma GCC optimize("Os")
#include "Golf.h"

namespace golf {

using namespace course;

// Lofts in 65536ths of a turn (182 per degree). Speeds tuned by the host
// test's `tune` mode so a full, calm, flat shot carries and rolls `yards`.
#ifdef GOLF_TUNE
ClubInfo CLUB[CLUBS] = {
#else
const ClubInfo CLUB[CLUBS] = {
#endif
    {"DR", 2900, 1236121, 225, 100, 245},
    {"3W", 3280, 1139627, 215, 90, 225},
    {"3I", 3830, 1030023, 190, 80, 200},
    {"5I", 4370, 942743, 175, 70, 180},
    {"7I", 5280, 855934, 160, 60, 160},
    {"9I", 6370, 763875, 135, 50, 135},
    {"PW", 7460, 700886, 110, 45, 115},
    {"SW", 8920, 604313, 80, 40, 85},
    {"PT", 0, 147000, 255, 0, 42},
};

static const int32_t G = 3300;              // gravity, Q16 dm/tick^2
static const int32_t DRAG = 170;            // speed /= 1 + 1/DRAG each tick in the air
static const int32_t WIND_K = 55;           // per mph
static const int32_t CUP_Q = 50000;         // capture radius (Q16 dm): the cup plus the ball
static const int32_t CAPTURE = 56000;       // faster than this over the cup: it lips out
static const int32_t TREE_TOP = 200 * Q;

//                                    TEE    FAIRWAY ROUGH  SAND   WATER WOODS GREEN OUTSIDE
static const int16_t FRICTION[TERRAINS] = {1700, 1700, 5200, 16000, 0, 9500, 430, 0};
static const uint8_t BOUNCE_E[TERRAINS] = {90, 90, 40, 0, 0, 25, 70, 0};
static const uint8_t KEEP[TERRAINS]     = {200, 200, 115, 25, 0, 55, 170, 0};

Wind wind(const Hole &h) {
    Wind w;
    w.ax = (fix::cos16(h.windDir) * h.windMph * WIND_K) >> 14;
    w.ay = (fix::sin16(h.windDir) * h.windMph * WIND_K) >> 14;
    return w;
}

uint8_t lieMult(uint8_t t, uint8_t club) {
    switch (t) {
    case ROUGH: return club == PT ? 200 : club >= PW ? 232 : 212;
    case SAND: return club == SW ? 220 : club == PT ? 110 : 150;
    case WOODS: return 140;
    default: return 255;
    }
}

bool clubAllowed(uint8_t club, uint8_t t) {
    if (club == DR) return t == TEE;
    if (club == PT) return t != WOODS;
    return true;
}

int32_t clubReach(uint8_t club, uint8_t lie) {
    int32_t dm = (int32_t)CLUB[club].yards * 9144 / 1000;
    if (club == PT && lie != GREEN) dm = dm * FRICTION[GREEN] / FRICTION[lie == SAND || lie == WOODS ? ROUGH : lie];
    return dm * lieMult(lie, club) / 255;
}

void place(Ball &b, int32_t xdm, int32_t ydm) {
    b.x = xdm * Q; b.y = ydm * Q; b.z = 0;
    b.vx = b.vy = b.vz = 0;
    b.curl = 0;
    b.mode = REST; b.club = 0; b.bounces = 0; b.lipped = 0; b.ticks = 0;
}

void launch(Ball &b, uint8_t club, uint16_t aim, int16_t power, int16_t err, uint8_t lie) {
    const ClubInfo &c = CLUB[club];
    int32_t p = fix::clamp(power, 0, POWER_MAX) * lieMult(lie, club) / 255;
    int32_t s = (c.speed / 1000) * (int32_t)fix::isqrt((uint32_t)(p * 1000));
    int32_t e = fix::clamp(err, -ERR_MAX, ERR_MAX);
    if (power > POWER_FULL) e = e * (256 + (power - POWER_FULL) * 3) / 256;     // overswing: the errors grow
    if (club != PT) {
        if (lie == ROUGH) e = e * 5 / 4;
        else if (lie == SAND || lie == WOODS) e = e * 3 / 2;
    }
    uint16_t dir = (uint16_t)(aim - e * (club == PT ? 3 : 5));
    int32_t hs = ((s >> 4) * fix::cos16(c.loft)) >> 10;
    b.vx = ((hs >> 4) * fix::cos16(dir)) >> 10;
    b.vy = ((hs >> 4) * fix::sin16(dir)) >> 10;
    b.vz = ((s >> 4) * fix::sin16(c.loft)) >> 10;
    b.curl = club == PT ? 0 : e * c.curve / 100;
    b.club = club;
    b.mode = club == PT ? ROLL : FLY;
    b.bounces = 0; b.lipped = 0; b.ticks = 0;
    b.z = 0;
}

int32_t cupDist(const Hole &h, int32_t x, int32_t y) { return hyp(x - h.cupX, y - h.cupY); }

int16_t puttTarget(int32_t d) { return (int16_t)(160 + d * 750 / (d + 120)); }
int16_t puttWindow(int32_t d, uint8_t level) { return (int16_t)(18 + 900 / (d + 30) - level * 3); }
uint8_t puttChance(int32_t d, int16_t power, uint8_t level) {
    int e = fix::iabs(power - puttTarget(d)), w = puttWindow(d, level);
    if (e <= w) return 255;
    return (uint8_t)fix::clamp(230 - (e - w) * 5, 0, 230);
}
void putt(Ball &b, const Hole &h, int16_t power, uint8_t level, uint32_t seed) {
    int32_t x=dmX(b), y=dmY(b), d=cupDist(h,x,y);
    uint8_t chance=puttChance(d,power,level);
    bool sunk=chance==255 || ((seed*1664525u+1013904223u)>>24)<chance;
    int32_t tx=h.cupX, ty=h.cupY;
    if (!sunk) {
        int e=power-puttTarget(d);
        int32_t left=fix::clamp(fix::iabs(e)*(d+30)/600,2,d+40);
        int32_t dx=x-h.cupX, dy=y-h.cupY;
        if (!d) { dx=1; d=1; }
        // Overhit rolls beyond the cup, underhit stops short. Keep the
        // minigame's miss on the playable green, independent of slopes.
        do {
            tx=h.cupX+dx*left/d*(e<0?1:-1);
            ty=h.cupY+dy*left/d*(e<0?1:-1);
            left/=2;
        } while(left && terrain(h,tx,ty)!=GREEN);
        if(terrain(h,tx,ty)!=GREEN || (tx==h.cupX && ty==h.cupY)) { tx=x; ty=y; }
    }
    b.vx=tx*Q; b.vy=ty*Q; b.vz=sunk; b.z=0;
    b.mode=PUTTING; b.club=PT; b.ticks=0;
}
int32_t aimSpread(int32_t d, uint8_t club, uint8_t lie, uint8_t mph, uint8_t level) {
    int k=18+level*7+CLUB[club].curve/4;
    if(lie==ROUGH) k=k*5/4;
    if(lie==SAND || lie==WOODS) k=k*3/2;
    return 8+d*(k+mph*2)/1000;
}

static bool nearCup(const Hole &h, const Ball &b, int32_t r, int32_t *d) {
    int32_t dx = b.x - h.cupX * Q, dy = b.y - h.cupY * Q;
    if (fix::iabs(dx) >= r || fix::iabs(dy) >= r) return false;
    *d = hyp(dx, dy);
    return *d < r;
}

static uint16_t sink(Ball &b, const Hole &h) {
    b.mode = HOLED;
    b.x = h.cupX * Q; b.y = h.cupY * Q; b.z = 0;
    b.vx = b.vy = b.vz = 0;
    return EV_HOLED;
}

uint16_t step(Ball &b, const Hole &h, const Wind &w) {
    uint16_t ev = 0;
    if (b.mode == PUTTING) {
        // Ease toward the already chosen result. No wind, collision or
        // cup-capture physics can overturn a perfect meter press.
        int left=61-++b.ticks;
        if(left<=1) {
            b.x=b.vx; b.y=b.vy;
            if(b.vz) return sink(b,h);
            b.vx=b.vy=b.vz=0; b.mode=REST; return EV_STOP;
        }
        b.x+=(b.vx-b.x)*2/left; b.y+=(b.vy-b.y)*2/left;
        return 0;
    }
    if (++b.ticks > 3000 && moving(b)) { b.mode = REST; b.vx = b.vy = b.vz = 0; return EV_STOP; }
    if (b.mode == FLY) {
        b.vz -= G;
        b.vx -= b.vx / DRAG; b.vy -= b.vy / DRAG; b.vz -= b.vz / DRAG;
        b.vx += w.ax; b.vy += w.ay;
        if (b.curl) {
            int32_t cx = ((b.vy >> 6) * b.curl) >> 10, cy = ((b.vx >> 6) * b.curl) >> 10;
            b.vx += cx; b.vy -= cy;
        }
        int32_t oldGround=height(h,b.x>>16,b.y>>16);
        b.x += b.vx; b.y += b.vy;
        // z is above local ground; preserve absolute flight height as the
        // sampled course rises and falls underneath the ball.
        b.z += b.vz + (oldGround-height(h,b.x>>16,b.y>>16))*Q;
        if (b.z < TREE_TOP) {
            int32_t xd = b.x >> 16, yd = b.y >> 16, zd = b.z >> 16;
            int32_t ox = (b.x - b.vx) >> 16, oy = (b.y - b.vy) >> 16;
            for (uint8_t i = 0; i < h.nt; i++) {
                const Tree &t = h.trees[i];
                if (zd >= t.h) continue;
                // a cone of branches over a trunk; only a ball coming in from outside is caught
                int32_t r = zd < t.h / 5 ? 4 : t.r * (t.h - zd) / t.h;
                int32_t dx = xd - t.x, dy = yd - t.y;
                if (fix::iabs(dx) >= r || fix::iabs(dy) >= r || dx * dx + dy * dy >= r * r) continue;
                int32_t px = ox - t.x, py = oy - t.y;
                if (px * px + py * py < r * r) continue;
                // through the branches: it loses its way and drops
                int32_t vx = b.vx, vy = b.vy;
                if (i & 1) { b.vx = vy / 5; b.vy = -vx / 5; }
                else { b.vx = -vx / 5; b.vy = -vy / 5; }
                if (b.vz > 0) b.vz = 0;
                b.curl = 0;
                ev |= EV_TREE;
                break;
            }
        }
        if (b.z <= 0) {
            int32_t d;
            if (!b.bounces && nearCup(h, b, CUP_Q * 3 / 2, &d)) return ev | EV_LAND | sink(b, h);
            uint8_t t = terrain(h, b.x >> 16, b.y >> 16);
            if (!b.bounces) ev |= EV_LAND;
            if (b.bounces < 255) b.bounces++;
            b.z = 0;
            if (t == WATER || t == OUTSIDE) {
                b.vx = b.vy = b.vz = 0;
                b.mode = t == WATER ? SPLASH : OUT;
                return ev | (t == WATER ? EV_SPLASH : EV_OUT);
            }
            if (t == SAND && b.bounces == 1) ev |= EV_SAND;
            int32_t keep = KEEP[t] * (b.bounces == 1 ? CLUB[b.club].keep : 235) / 256;
            b.vx = b.vx * keep / 256;
            b.vy = b.vy * keep / 256;
            b.vz = -b.vz * BOUNCE_E[t] / 256;
            b.curl = b.curl / 2;
            ev |= EV_BOUNCE;
            if (b.vz < G * 4) { b.vz = 0; b.mode = ROLL; b.lipped = 0; }
        }
        return ev;
    }
    if (b.mode != ROLL) return 0;
    uint8_t t = terrain(h, b.x >> 16, b.y >> 16);
    if (t == WATER || t == OUTSIDE) {
        b.vx = b.vy = 0;
        b.mode = t == WATER ? SPLASH : OUT;
        return t == WATER ? EV_SPLASH : EV_OUT;
    }
    if (t == GREEN) { b.vx += h.slopeX * 4; b.vy += h.slopeY * 4; }
    else {
        int32_t x=b.x>>16,y=b.y>>16;
        b.vx+=fix::clamp((height(h,x-64,y)-height(h,x+64,y))*G/128,-1200,1200);
        b.vy+=fix::clamp((height(h,x,y-64)-height(h,x,y+64))*G/128,-1200,1200);
    }
    int32_t sp = hyp(b.vx, b.vy), f = FRICTION[t];
    int32_t d;
    if (sp <= f) {
        b.vx = b.vy = 0;
        if (nearCup(h, b, CUP_Q * 6 / 5, &d)) return sink(b, h);     // hangs on the lip, then drops
        b.mode = REST;
        return EV_STOP;
    }
    int32_t k = f * 4096 / sp;                                       // Q12
    b.vx -= ((b.vx >> 4) * k) >> 8;
    b.vy -= ((b.vy >> 4) * k) >> 8;
    if (nearCup(h, b, CUP_Q, &d)) {
        if (sp < CAPTURE || (sp < CAPTURE * 5 / 4 && d < CUP_Q / 3)) return sink(b, h);
        if (!b.lipped) {
            // round the rim and away, slower
            b.lipped = 1;
            int32_t vx = b.vx, vy = b.vy;
            bool left = ((b.x - h.cupX * Q) >> 8) * (vy >> 8) - ((b.y - h.cupY * Q) >> 8) * (vx >> 8) > 0;
            b.vx = (vx * 3 + (left ? -vy : vy) * 2) / 6;
            b.vy = (vy * 3 + (left ? vx : -vx) * 2) / 6;
            ev |= EV_LIP;
        }
    } else {
        b.lipped = 0;
    }
    b.x += b.vx; b.y += b.vy;
    return ev;
}

Outcome simulate(const Hole &h, int32_t x, int32_t y, uint8_t club, uint16_t aim, int16_t power, int16_t err, uint8_t lie,
                 const Wind &w) {
    Ball b;
    place(b, x, y);
    launch(b, club, aim, power, err, lie);
    Outcome o;
    o.cx = x; o.cy = y; o.trees = 0;
    while (moving(b)) {
        uint16_t ev = step(b, h, w);
        if (ev & EV_LAND) { o.cx = dmX(b); o.cy = dmY(b); }
        if (ev & EV_TREE) o.trees++;
    }
    o.x = dmX(b); o.y = dmY(b);
    o.mode = b.mode;
    o.terrain = b.mode == HOLED ? (uint8_t)GREEN : terrain(h, o.x, o.y);
    return o;
}

void dropPoint(const Hole &h, int32_t x, int32_t y, int32_t fx, int32_t fy, int32_t &ox, int32_t &oy) {
    int32_t dx = fx - x, dy = fy - y, l = hyp(dx, dy);
    ox = fx; oy = fy;
    if (l < 1) return;
    for (int32_t s = 0; s < l; s += 15) {
        uint8_t t = terrain(h, x + dx * s / l, y + dy * s / l);
        if (t == WATER || t == OUTSIDE) continue;
        s += 25;
        if (s > l) s = l;
        int32_t px = x + dx * s / l, py = y + dy * s / l;
        t = terrain(h, px, py);
        if (t != WATER && t != OUTSIDE) { ox = px; oy = py; }
        return;
    }
}

uint8_t autoClub(const Hole &h, int32_t x, int32_t y, uint8_t lie) {
    int32_t d = cupDist(h, x, y);
    if (lie == GREEN) return PT;
    if ((lie == FAIRWAY || lie == TEE) && d < clubReach(PT, lie) * 3 / 4) return PT;
    for (int8_t c = SW; c >= DR; c--) {
        if (!clubAllowed((uint8_t)c, lie)) continue;
        if (clubReach((uint8_t)c, lie) >= d) return (uint8_t)c;
    }
    return lie == TEE ? (uint8_t)DR : (uint8_t)W3;
}

// Where along the fairway a club would get to (or the cup, if it reaches).
static void target(const Hole &h, int32_t x, int32_t y, int32_t reach, int32_t &tx, int32_t &ty) {
    int32_t d = cupDist(h, x, y);
    tx = h.cupX; ty = h.cupY;
    if (reach >= d * 19 / 20) return;
    int32_t s;
    pathDist(h, x, y, &s);
    // Real routes may turn more than once, so radial distance is not
    // monotonic. Walk the route, retaining the furthest safe landing lie.
    int32_t best=-1;
    for(int32_t q=s+30;q<h.len;q+=30) {
        int32_t px,py; pathPoint(h,q,0,px,py);
        uint8_t lie=terrain(h,px,py);
        if(hyp(px-x,py-y)<=reach && (lie==FAIRWAY || lie==GREEN || lie==TEE)) best=q;
    }
    if(best<0) best=s+(reach<h.len-s?reach:h.len-s);
    pathPoint(h,best,0,tx,ty);
}

uint16_t autoAim(const Hole &h, int32_t x, int32_t y, uint8_t club, uint8_t lie) {
    int32_t tx, ty;
    target(h, x, y, club == PT ? 0x7FFFFFF : clubReach(club, lie), tx, ty);
    return ang(ty - y, tx - x);
}

int32_t expect(const Hole &h, const Outcome &o) {
    if (o.mode == HOLED) return 0;
    int32_t d = cupDist(h, o.x, o.y);
    if (o.mode == SPLASH || o.mode == OUT) return 330 + d * 100 / 1900;
    if (o.terrain == GREEN) return 100 + (d < 40 ? d : 40 + (d - 40) * 100 / 700);
    static const uint8_t PEN[TERRAINS] = {0, 0, 30, 45, 0, 80, 0, 0};
    int32_t base = d < 400 ? 185 + d * 100 / 1300 : 200 + d * 100 / 1900;
    return base + PEN[o.terrain];
}

// ---------------------------------------------------------------- the AI

static Outcome sim(const Planner &p, uint8_t club, uint16_t aim, int16_t power, int16_t err) {
    return simulate(*p.h, p.x, p.y, club, aim, power, err, p.lie, p.w);
}

// How far along `aim` the outcome came to rest.
static int32_t along(const Planner &p, const Outcome &o, uint16_t aim) {
    return ((o.x - p.x) * fix::cos16(aim) + (o.y - p.y) * fix::sin16(aim)) >> 14;
}

static void consider(Planner &p, uint8_t club, uint16_t aim, int16_t power, int32_t score) {
    if (score < p.best.score) { p.best.club = club; p.best.aim = aim; p.best.power = power; p.best.score = score; }
}

// One club at a target: solve the aim and power, look round trees, weigh the misses.
static void evalFull(Planner &p, uint8_t club) {
    const Hole &h = *p.h;
    int32_t reach = clubReach(club, p.lie), tx, ty;
    target(h, p.x, p.y, reach, tx, ty);
    int32_t dist = hyp(tx - p.x, ty - p.y);
    if (dist < 1) dist = 1;
    uint16_t aim = ang(ty - p.y, tx - p.x);
    int32_t power = reach > dist ? POWER_FULL * dist / reach : POWER_FULL;
    power = fix::clamp(power, 120, POWER_FULL);
    Outcome o = sim(p, club, aim, (int16_t)power, 0);
    for (uint8_t it = 0; it < 2; it++) {
        if (o.mode == HOLED || o.trees) break;
        // steer the rest point onto the target line, and (when not full out) onto its distance
        int32_t a = along(p, o, aim);
        if (a < dist / 2) break;
        uint16_t got = ang(o.y - p.y, o.x - p.x);
        aim = (uint16_t)(aim + fix::clamp((int16_t)(uint16_t)(aim - got), -3000, 3000) * 9 / 10);
        if (reach > dist && a > 30) power = fix::clamp(power * dist / a, 100, POWER_FULL);
        o = sim(p, club, aim, (int16_t)power, 0);
    }
    int32_t sc = expect(h, o);
    if (o.trees) {
        // blocked: try round the trees either side
        static const int16_t OFF[4] = {2400, -2400, 5000, -5000};
        uint16_t base = aim;
        for (uint8_t k = 0; k < 4; k++) {
            uint16_t a2 = (uint16_t)(base + OFF[k]);
            Outcome o2 = sim(p, club, a2, (int16_t)power, 0);
            int32_t s2 = expect(h, o2) + o2.trees * 40;
            if (s2 < sc) { sc = s2; aim = a2; o = o2; }
        }
    }
    // guard against its own misses: a careful player weighs the hook and the slice
    int32_t e = (300 - p.skill) / 3;
    if (p.nerve > 150) e = e * 2 / 3;
    if (e < 6) e = 6;
    Outcome l = sim(p, club, aim, (int16_t)power, (int16_t)-e), r = sim(p, club, aim, (int16_t)power, (int16_t)e);
    sc = (sc * 2 + expect(h, l) + expect(h, r)) / 4;
    consider(p, club, aim, (int16_t)power, sc);
}

void planBegin(Planner &p, const Hole &h, int32_t x, int32_t y, uint8_t lie, uint8_t skill, uint8_t nerve) {
    p.h = &h; p.w = wind(h);
    p.x = x; p.y = y; p.lie = lie; p.skill = skill; p.nerve = nerve;
    p.best.club = autoClub(h, x, y, lie);
    p.best.aim = autoAim(h, x, y, p.best.club, lie);
    p.best.power = POWER_FULL;
    p.best.score = 0x7FFFFFF;
    p.stage = 0; p.n = 0; p.i = 0;
    int32_t d = cupDist(h, x, y);
    if(lie==GREEN) { p.best.power=puttTarget(d); p.best.score=100; return; }
    if (lie != GREEN) {
        int8_t c0 = -1;
        for (int8_t c = SW; c >= DR; c--)
            if (clubAllowed((uint8_t)c, lie) && clubReach((uint8_t)c, lie) >= d) { c0 = c; break; }
        if (c0 < 0) {
            for (uint8_t c = DR; c <= I3 && p.n < 4; c++) if (clubAllowed(c, lie)) p.clubs[p.n++] = c;
        } else {
            p.clubs[p.n++] = (uint8_t)c0;
            if (c0 > DR && clubAllowed((uint8_t)(c0 - 1), lie)) p.clubs[p.n++] = (uint8_t)(c0 - 1);
            if (c0 < SW) p.clubs[p.n++] = (uint8_t)(c0 + 1);
        }
    }
}

// Green putts are solved at planBegin; each full-shot club takes one step.
bool planStep(Planner &p) {
    if (p.i >= p.n) return true;
    evalFull(p, p.clubs[p.i++]);
    return p.i >= p.n;
}

Plan plan(const Hole &h, int32_t x, int32_t y, uint8_t lie, uint8_t skill, uint8_t nerve) {
    Planner p;
    planBegin(p, h, x, y, lie, skill, nerve);
    while (!planStep(p)) {}
    return p.best;
}

void scatter(const Plan &p, uint8_t skill, uint32_t seed, int32_t distDm, int16_t &power, int16_t &err) {
    uint32_t r = seed * 2654435761u + 0x6F4F2A1u;
    auto u = [&]() { r = r * 1103515245u + 12345u; return (int32_t)((r >> 16) & 255) - 128; };
    int32_t g1 = u() + u(), g2 = u() + u();         // -256..254, peaked at 0
    int32_t miss = 280 - skill;
    if (p.club == PT) {
        int32_t pw = p.power + p.power * g1 * miss / 140000;
        if (distDm < 25) pw = p.power + (pw - p.power) / 3;   // tap-ins
        power = (int16_t)fix::clamp(pw, 10, POWER_MAX);
        err = (int16_t)(g2 * miss / 260);
    } else {
        power = (int16_t)fix::clamp(p.power + g1 * miss / 140, 60, POWER_MAX);
        err = (int16_t)fix::clamp(g2 * miss / 220, -ERR_MAX, ERR_MAX);
    }
}

const char *scoreName(int8_t toPar, uint8_t strokes) {
    if (strokes == 1) return "HOLE IN ONE!";
    static const char *const N[] = {"ALBATROSS!", "EAGLE!", "BIRDIE!", "PAR", "BOGEY", "DOUBLE BOGEY", "TRIPLE BOGEY"};
    int i = toPar + 3;
    if (i < 0) i = 0;
    if (i > 6) i = 6;
    return N[i];
}

}  // namespace golf
