// BLPinball: the table, its physics and the rules (Pin.h).
#pragma GCC optimize("Os")
#include "Pin.h"
#include <string.h>

namespace pin {

using fix::iabs;
#ifdef CHTEST
uint32_t segmentContacts[MAX_SEGS];
#endif

// ------------------------------------------------------------------ the table

Table table;
Machine &machine=table.machine;
DeviceSet &devices=table.devices;
RuleProgram &ruleProgram=table.program;
const char *const MODE_NAME[NMODES] = {"LOOPS", "BUMPERS", "RAMPS", "TARGETS", "LANES", "SLINGS"};

// Segments by band of 128 mm up the table (built once), so a ball tests only its neighbours.
static const uint8_t NBANDS = 11;
static uint32_t bandBits[NBANDS][2];
static bool layoutReady;
static uint16_t rampSegLen[MAX_ROUTES][MAX_ROUTE_POINTS - 1];
static int32_t rampCrest[MAX_ROUTES];     // Q8 mm along the wire to its highest point: past it, the shot is made
// A wire's climb (z) against the table's own slope (y): the playfield tilts
// about 6.5 degrees, so a millimetre up is ~9 millimetres up the table.
static const int32_t RAMP_LIFT = 9;
static P3 refinedRoutes[MAX_ROUTES][MAX_ROUTE_POINTS];
static uint8_t refinedCount[MAX_ROUTES];

const P3 *routePath(uint8_t route) {
    return refinedCount[route] ? refinedRoutes[route] : route ? devices.routes[route-1].path : machine.ramp;
}
uint8_t routePointCount(uint8_t route) { return refinedCount[route] ? refinedCount[route] : NRAMP; }
bool loadRefinedRoutes(const uint8_t *sector) {
    memset(refinedCount,0,sizeof refinedCount);layoutReady=false;
    if(!sector)return true;
    uint32_t h=2166136261u,wanted;
    for(uint16_t i=0;i<508;i++)h=(h^sector[i])*16777619u;
    memcpy(&wanted,sector+508,4);
    if(h!=wanted || memcmp(sector,"RTE1",4) || sector[7])return false;
    // Validate the entire sidecar before publishing any counts. A corrupt
    // partial route cannot remain active after table selection fails.
    for(uint8_t r=0;r<MAX_ROUTES;r++) {
        uint8_t count=sector[4+r];
        if(count && (r>=devices.nRoutes || count<2 || count>MAX_ROUTE_POINTS))return false;
        memcpy(refinedRoutes[r],sector+8+r*MAX_ROUTE_POINTS*sizeof(P3),MAX_ROUTE_POINTS*sizeof(P3));
        const P3 *p=refinedRoutes[r],*old=r?devices.routes[r-1].path:machine.ramp;
        if(count && (memcmp(p,old,sizeof(P3)) || memcmp(p+count-1,old+NRAMP-1,sizeof(P3))))return false;
        for(uint8_t i=0;i<MAX_ROUTE_POINTS;i++) {
            if(i>=count) { if(p[i].x || p[i].y || p[i].z)return false; }
            else if((uint16_t)p[i].x>W || (uint16_t)p[i].y>H || (uint16_t)p[i].z>200 ||
                (i && !memcmp(p+i,p+i-1,sizeof(P3))))return false;
        }
    }
    for(uint16_t i=440;i<508;i++)if(sector[i])return false;
    memcpy(refinedCount,sector+4,sizeof refinedCount);return true;
}

static int band(int32_t ymm) {
    int b = (int)((ymm + 64) >> 7);
    return b < 0 ? 0 : b >= NBANDS ? NBANDS - 1 : b;
}

void resetLayout() { layoutReady = false; }

static void buildBands() {
    if (layoutReady) return;
    for (uint8_t b = 0; b < NBANDS; b++) {
        bandBits[b][0]=bandBits[b][1]=0;
        int32_t lo = b * 128 - 64 - R - 12, hi = lo + 128 + 2 * (R + 12);
        for (uint8_t s = 0; s < machine.nsegs; s++) {
            int32_t y0 = machine.segs[s].y0 < machine.segs[s].y1 ? machine.segs[s].y0 : machine.segs[s].y1;
            int32_t y1 = machine.segs[s].y0 < machine.segs[s].y1 ? machine.segs[s].y1 : machine.segs[s].y0;
            if (y1 >= lo && y0 <= hi) bandBits[b][s/32] |= 1ul<<(s%32);
        }
    }
    for(uint8_t r=0;r<devices.nRoutes;r++) {
        const P3 *path=routePath(r);
        int32_t along=0, top=-32768;
        for (uint8_t i = 0; i + 1 < routePointCount(r); i++) {
            int32_t dx=path[i+1].x-path[i].x, dy=path[i+1].y-path[i].y, dz=path[i+1].z-path[i].z;
            rampSegLen[r][i] = fix::hypot(fix::hypot(dx,dy),dz);
            along += rampSegLen[r][i];
            int32_t h = path[i+1].y + RAMP_LIFT*path[i+1].z;
            if (h > top) { top = h; rampCrest[r] = along*256; }
        }
    }
    layoutReady=true;
}

int32_t rampLength(uint8_t route) {
    buildBands();
    if(route>=devices.nRoutes) return 0;
    int32_t length=0;
    for(uint8_t i=0;i+1<routePointCount(route);i++) length+=rampSegLen[route][i];
    return length*256;
}

// Integer path coordinates sometimes round a crest into a level shelf.
// Grade only repeated heights by half a unit per sample. Keep the original
// peak, endpoints and visible wire. Use the same potential in both directions.
static int32_t heightAt(const P3 *path, uint8_t i, uint8_t count) {
    const int32_t h=path[i].y+RAMP_LIFT*path[i].z;
    int32_t height=h*16;
    if(i+1<count) {
        while(i && path[i-1].y+RAMP_LIFT*path[i-1].z==h) {
            height-=8;
            --i;
        }
    }
    return height;
}

bool rampPoint(int32_t s, int32_t &x, int32_t &y, int32_t &z, uint8_t route, int32_t *height16) {
    buildBands();
    if(route>=devices.nRoutes) { x=y=z=0; if(height16)*height16=0; return false; }
    const P3 *path=routePath(route);
    if (s < 0) s = 0;
    uint8_t count=routePointCount(route);
    for (uint8_t i = 0; i + 1 < count; i++) {
        int32_t length=rampSegLen[route][i]*256;
        if (s <= length) {
            int32_t t = (s * 16) / rampSegLen[route][i];
            x = path[i].x + (((path[i + 1].x - path[i].x) * t) >> 12);
            y = path[i].y + (((path[i + 1].y - path[i].y) * t) >> 12);
            z = path[i].z + (((path[i + 1].z - path[i].z) * t) >> 12);
            // Energy uses the interpolated height, not separately rounded y/z.
            if(height16) {
                const int32_t a=heightAt(path,i,count), b=heightAt(path,i+1,count);
                *height16=a+(((b-a)*t)>>12);
            }
            return true;
        }
        s -= length;
    }
    x = path[count - 1].x; y = path[count - 1].y; z = 0;
    if(height16) *height16=y*16;
    return false;
}

// ------------------------------------------------------------------ helpers

static uint32_t rnd(uint32_t &s) {
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

// Preserve fractions and mirror symmetry: an arithmetic right shift rounds
// negative drag away from zero, but leaves positive speeds below 512 forever.
static int32_t dragVelocity(int32_t v, int16_t &fraction) {
    const int32_t sum=v+fraction, loss=sum/512;
    fraction=(int16_t)(sum-loss*512);
    return v-loss;
}

static void event(Game &g, uint8_t type, uint8_t arg, int32_t x8, int32_t y8, int32_t pts) {
    // Rule delivery is independent of the small audiovisual event queue.
    pts += (int32_t)ruleEvent(g,type,arg);
    if (g.nev >= MAXEV) return;
    Ev &e = g.ev[g.nev++];
    e.type = type; e.arg = arg; e.x = (int16_t)(x8 >> 8); e.y = (int16_t)(y8 >> 8); e.pts = pts;
}

// Score (nothing after a tilt) and tell the show.
static void award(Game &g, uint8_t type, uint8_t arg, const Ball &b) {
    // This pack uses scripted scoring exclusively.
    event(g, type, arg, b.x, b.y, 0);
}

bool inLane(const Ball &b) {
    return b.state == PLAY && b.x > 560 * 256 && b.y < (PLUNGER_Y + R + 8) * 256;
}

uint8_t ballsInPlay(const Game &g) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < MAXB; i++) if (g.balls[i].state != OFF) n++;
    return n;
}

static void startMultiball(Game &g, uint8_t extra) {
    if (g.multiball) return; // a script and the built-in rule may share an event
    g.multiball = true;
    g.serve += 1; g.serveAuto = true;
    if (extra > 1) { g.ejects += (uint8_t)(extra - 1); g.ejectT = 90; }
    if (g.ballSave < 600) g.ballSave = 600;
    g.saveArmed = true;
}

void multiball(Game &g) {
    // The scoop raises the isolated drops. Partial banks stay as earned.
    uint8_t banked=0;
    for(uint8_t i=0;i<devices.nBanks;i++) banked|=devices.bankMask[i];
    g.p.targets&=banked;
    startMultiball(g, 2);
}

// ------------------------------------------------------------------ flippers

void flipperEnds(const Game &g, uint8_t side, int32_t &px, int32_t &py, int32_t &tx, int32_t &ty) {
    const FlipperDef &d=devices.flippers[side];
    uint16_t a = d.mirror ? (uint16_t)(32768 - g.fl[side].a) : (uint16_t)g.fl[side].a;
    px = d.x; py = d.y;
    tx = px + ((fix::cos16(a) * d.length) >> 14);
    ty = py + ((fix::sin16(a) * d.length) >> 14);
}

// Push a ball out of contact with a point (qx, qy) at distance rad8 (all Q8).
// Returns false if not touching; else the unit normal (Q14) from q to the ball.
static bool contact(Ball &b, int32_t qx, int32_t qy, int32_t rad8, int32_t &nx, int32_t &ny) {
    int32_t dx = b.x - qx, dy = b.y - qy;
    if (iabs(dx) >= rad8 || iabs(dy) >= rad8) return false;
    int32_t dx4 = dx >> 4, dy4 = dy >> 4, r4 = rad8 >> 4;
    int32_t d2 = dx4 * dx4 + dy4 * dy4;
    if (d2 >= r4 * r4) return false;
    int32_t dist = (int32_t)fix::isqrt((uint32_t)d2) * 16;
    if (dist < 16) { nx = 0; ny = 16384; dist = 0; }
    else { nx = (dx * 16384) / dist; ny = (dy * 16384) / dist; }
    int32_t over = rad8 - dist;
    b.x += (over * nx) >> 14;
    b.y += (over * ny) >> 14;
    return true;
}

// A surface's feel, after VPX's materials: restitution /256; the closing
// speed (Q8 mm/tick) at which its falloff has halved that (0: none); impact
// friction /256; and the closing speed under which a touch is a resting or
// carried contact, with no bounce. Guides get no friction: without spin,
// every corner of a polygonal arch would brake an orbit as a separate impact
// where VPX's ball rolls smoothly round.
struct Material { int16_t e, fall, mu, carry; };
//                                    e    fall    mu  carry
static const Material WALL_MAT   = {  77,     0,   0,  400 };   // metal and plastic guides: 0.3
static const Material RUBBER_MAT = { 218, 15800, 154,  400 };   // posts, bands, slings: 0.85, falloff 0.3, 0.6
static const Material FLIP_MAT   = { 205, 11000, 205, FLIP_CARRY }; // flipper rubber: 0.8, falloff 0.43, 0.8

// Bounce off a surface moving at (svx, svy). Returns the closing speed
// (Q8 mm/tick, > 0) or 0 when it was separating.
static int32_t bounce(Ball &b, int32_t nx, int32_t ny, int32_t svx, int32_t svy, const Material &m, bool dead = false) {
    int32_t rvx = b.vx - svx, rvy = b.vy - svy;
    int32_t vn = ((rvx * nx) >> 14) + ((rvy * ny) >> 14);
    if (vn >= 0) return 0;
    int32_t e = m.e, mu = m.mu;
    // A resting touch: no jitter, and it rolls on. A bat accelerating under
    // the ball carries it (a dozen small pushes in VPX), so the shot leaves
    // smoothly from where the ball sat, not after a lottery of hops.
    if (-vn < m.carry) e = 0;
    else if (m.fall) e = e * m.fall / (m.fall - vn);
    if (-vn < 400) mu = 0;
    if (dead) e = 0;
    int32_t dv = (-vn * (256 + e)) >> 8;
    // An impact's friction turns sliding into rolling: at most 2/7 of the
    // slip (the rest becomes spin), bounded by mu times the impulse.
    int32_t vt = ((rvy * nx) >> 14) - ((rvx * ny) >> 14), lim = (dv * mu) >> 8;
    int32_t ft = fix::clamp((vt * 73) >> 8, -lim, lim);
    b.vx += ((dv * nx) >> 14) + ((ft * ny) >> 14);
    b.vy += ((dv * ny) >> 14) - ((ft * nx) >> 14);
    return -vn;
}

static void hitFlipper(Game &g, Ball &b, uint8_t side) {
    const Flipper &f = g.fl[side];
    const FlipperDef &d=devices.flippers[side];
    int32_t px=d.x*256, py=d.y*256, rx=b.x-px, ry=b.y-py;
    if (iabs(rx) > (d.length+R+FLIP_R0+4)*256 || iabs(ry) > (d.length+R+FLIP_R0+4)*256) return;
    uint16_t a = d.mirror ? (uint16_t)(32768 - f.a) : (uint16_t)f.a;
    int32_t w = d.mirror ? -f.w : f.w;                      // world angular speed, 65536/turn per tick
    int32_t c = fix::cos16(a), s = fix::sin16(a);
    int32_t u = ((rx >> 2) * c + (ry >> 2) * s) >> 12;     // Q8 along the flipper
    u = fix::clamp(u, 0, d.length * 256);
    int32_t qx = px + ((u >> 2) * c >> 12), qy = py + ((u >> 2) * s >> 12);
    int32_t rf = FLIP_R0 * 256 - (u * (FLIP_R0 - FLIP_R1)) / d.length;
    int32_t nx, ny;
    if (!contact(b, qx, qy, R * 256 + rf, nx, ny)) return;
    b.plunged = 0;
    // the surface's velocity at the contact: w x r
    int32_t wq = (w * 1608) >> 10;                          // Q14 radians per tick
    int32_t sp = (wq * (u >> 2)) >> 12;                     // Q8 mm/tick
    int32_t svx = (-s * sp) >> 14, svy = (c * sp) >> 14;
    // A live catch: a ball meeting the bat as it reaches the top goes dead.
    int32_t hit = bounce(b, nx, ny, svx, svy, FLIP_MAT, f.eos && !f.w);
    if (hit > 1500 && f.w) event(g, E_FLIP, side, b.x, b.y, hit);
}

// ------------------------------------------------------------------ segments and bumpers

static bool nearSegment(const Ball &b,const Seg &sg) {
    int32_t bx = b.x >> 8, by = b.y >> 8;
    int32_t lox = (sg.x0 < sg.x1 ? sg.x0 : sg.x1) - R - 1, hix = (sg.x0 > sg.x1 ? sg.x0 : sg.x1) + R + 1;
    int32_t loy = (sg.y0 < sg.y1 ? sg.y0 : sg.y1) - R - 1, hiy = (sg.y0 > sg.y1 ? sg.y0 : sg.y1) + R + 1;
    return bx>=lox && bx<=hix && by>=loy && by<=hiy;
}

// ends: false resolves faces only, true round ends only. Faces go first, so a
// ball resting on a face beside a convex corner is never pushed back by the
// next segment's end cap (a phantom notch on a nearly flat ledge).
static void hitSeg(Game &g, Ball &b, uint8_t si, bool ends, uint8_t slot=0) {
    const Seg &sg = machine.segs[si];
    uint8_t kind = sg.kind;
    uint8_t target=targetIndex(kind);
    if (target<MAX_TARGETS && ((g.p.targets|b.releasingTargets) >> target & 1)) return;
    if (!nearSegment(b,sg)) return;
    int32_t ax = sg.x0 * 256, ay = sg.y0 * 256, ex = (sg.x1 - sg.x0) * 256, ey = (sg.y1 - sg.y0) * 256;
    // where along the segment, in Q4 mm so the products fit 32 bits
    int32_t ex4 = ex >> 4, ey4 = ey >> 4, rx = b.x - ax, ry = b.y - ay;
    int32_t len2 = ex4 * ex4 + ey4 * ey4;
    int32_t t = (rx >> 4) * ex4 + (ry >> 4) * ey4;
    // the left-hand normal and the signed distance from the line (Q8)
    int32_t l = fix::hypot(ex4, ey4) + 1;
    int32_t nx = -ey4 * 16384 / l, ny = ex4 * 16384 / l;
    int32_t d = ((rx >> 2) * nx >> 12) + ((ry >> 2) * ny >> 12);
    if (kind == GATE && d <= 0) return;             // one-way: solid only from its left-hand side
    if ((t <= 0 || t >= len2) != ends) return;
    if (ends) {
        // an end: round
        if (!contact(b, t <= 0 ? ax : ax + ex, t <= 0 ? ay : ay + ey, R * 256, nx, ny)) return;
    } else {
        // the face: the exact normal, on the side the ball is (or came from, if it is on the line)
        if (iabs(d) >= R * 256) return;
        bool flip = kind == GATE ? false : d < -32 || (d <= 32 && (b.vx >> 4) * nx + (b.vy >> 4) * ny > 0);
        if (flip) { nx = -nx; ny = -ny; d = -d; }
        int32_t over = R * 256 - d;
        b.x += (over * nx) >> 14;
        b.y += (over * ny) >> 14;
    }
    int32_t hit = bounce(b, nx, ny, 0, 0, kind == RUBBER || kind == SLING_L || kind == SLING_R ? RUBBER_MAT : WALL_MAT, kind == PLUNGER);
    if (!hit) return;
#ifdef CHTEST
    ++segmentContacts[si];
#endif
    if ((kind == SLING_L || kind == SLING_R) && hit > 300) {
        uint8_t side = (uint8_t)(kind - SLING_L);
        if(g.tilted || g.slingFlash[side]) return;
        // the slingshot kicks (VPX's blank-table sling sends ~20 mm/tick)
        b.vx += (3800 * nx) >> 14;
        b.vy += (3800 * ny) >> 14;
        g.slingFlash[side] = 8;
        award(g, E_SLING, side, b);
        return;
    }
    // A gentle landing can leave the ball resting on the back of a drop.
    // After 18 slow ticks allow its weight to trip the supporting switch.
    // The ball falls through even if that event instantly resets the bank.
    if (target<devices.nTargets && hit<=250 && ny>0 && g.still[slot]>=18) {
        b.releasingTargets|=1u<<target;
        g.still[slot]=0;
    } else if(target>=devices.nTargets || hit<=250) return;
    if (!g.tilted) {
        uint8_t i = target;
        Player &p = g.p;
        uint8_t before=p.targets;
        p.targets |= (uint8_t)(1u << i);
        uint8_t after=p.targets; // scripts may reset targets while events are delivered
        g.targetFlash = 10;
        award(g, E_TARGET, i, b);
        for(uint8_t bank=0;bank<devices.nBanks;bank++) {
            uint8_t mask=devices.bankMask[bank];
            if((after&mask)!=mask || (before&mask)==mask) continue;
            award(g, E_BANK, bank, b);
        }
        return;
    }
}

static void hitBumper(Game &g, Ball &b, uint8_t i) {
    int32_t nx, ny;
    if (!contact(b, bumperX(i) * 256, bumperY(i) * 256, (R + machine.bumpR) * 256, nx, ny)) return;
    const int32_t hit=bounce(b, nx, ny, 0, 0, WALL_MAT);
    // A separating overlap is position correction, not a fresh switch hit.
    // The existing flash interval also debounces the coil, not just its award.
    if(!hit || g.tilted || g.bumpFlash[i]>=4) return;
    // the coil fires: at least this fast outward
    int32_t vn = ((b.vx * nx) >> 14) + ((b.vy * ny) >> 14);
    const int32_t KICK = 3800;              // VPX: the bounce plus force 15 (~15 mm/tick here)
    if (vn < KICK) { b.vx += ((KICK - vn) * nx) >> 14; b.vy += ((KICK - vn) * ny) >> 14; }
    if (g.bumpFlash[i] < 4) {
        g.bumpFlash[i] = 10;
        award(g, E_BUMPER, i, b);
    }
}

static void hitBalls(Ball &a, Ball &b) {
    int32_t nx, ny;
    int32_t ax = a.x, ay = a.y;
    // push both apart half way each
    Ball tmp = a;
    if (!contact(tmp, b.x, b.y, 2 * R * 256, nx, ny)) return;
    int32_t mx = (tmp.x - ax) / 2, my = (tmp.y - ay) / 2;
    a.x = ax + mx; a.y = ay + my;
    b.x -= mx; b.y -= my;
    int32_t vn = (((a.vx - b.vx) * nx) >> 14) + (((a.vy - b.vy) * ny) >> 14);
    if (vn >= 0) return;
    int32_t imp = (-vn * 230) >> 8;          // equal masses, e ~0.8: (1+e)/2
    a.vx += (imp * nx) >> 14; a.vy += (imp * ny) >> 14;
    b.vx -= (imp * nx) >> 14; b.vy -= (imp * ny) >> 14;
}

// ------------------------------------------------------------------ the game

void newGame(Game &g, uint8_t level, uint32_t seed) {
    buildBands();
    memset(&g,0,sizeof g);
    g.level = level > 2 ? 2 : level;
    g.rng = seed ? seed : 1;
    g.p.bonusX = 1;
    g.p.ball = 1;
    g.p.jackpot = 250000;
    g.p.routeOverride = 255;
    g.mode = NO_MODE;
    for(uint8_t i=0;i<devices.nFlippers;i++) g.fl[i].a=devices.flippers[i].rest;
}

void startBall(Game &g) {
    for (uint8_t i = 0; i < MAXB; i++) g.balls[i].state = OFF;
    for(uint8_t i=0;i<devices.nFlippers;i++) { g.fl[i].a=devices.flippers[i].rest; g.fl[i].w=0; }
    g.tilted = false; g.warnings = 0;
    g.bob[0] = g.bob[1] = g.bobV[0] = g.bobV[1] = 0; g.bumpT = g.ringT = 0;
    g.mode = NO_MODE; g.multiball = false;
    g.ballSave = machine.saveTicks[g.level]; g.saveArmed = false;
    g.serve = 1; g.serveAuto = false; g.autoLaunch = 0;
    g.ejects = 0; g.ejectT = 0;
    g.plunger = 0;
    g.drains = 0;
    g.keys = g.prevKeys = 0;
    g.nev = 0;
    for (uint8_t i = 0; i < MAXB; i++) g.still[i] = 0;
}

static void placeInLane(Game &g, Ball &b) {
    b.state = PLAY; b.insertInside=0;
    b.x = LANE_X * 256; b.y = (PLUNGER_Y + R) * 256;
    b.vx = b.vy = 0; b.z = 0; b.drag[0]=b.drag[1]=0;
}

static void launch(Game &g, Ball &b, uint8_t power) {
    // A tap clears the gate. Ease off near full compression so a full
    // pull follows the arch down the left guide on all fifteen tables.
    b.vy = 7400 + 4 * (power + (power<185 ? power : 185));
    // The plunger contacts the ball at a fixed point. Drop subpixel
    // corrections accrued while waiting against the rubber stop.
    b.x=LANE_X*256; b.y=(PLUNGER_Y+R)*256+4; // 1/64 unit clear of the face
    b.drag[0]=b.drag[1]=0;
    b.vx = 0;
    b.plunged = 1;
    event(g, E_LAUNCH, power, b.x, b.y, 0);
}

static void eject(Game &g, Ball &b) {
    b.state = PLAY; b.insertInside=0;
    b.z = 0; b.plunged = 0; // a reused slot is a fresh scoop feed, not its old plunge
    if (b.route) {
        // a kicker: out along its own kick, starting clear of its catch, never quite the same twice
        const KickerDef &k = table.kickers.k[b.route - 1];
        int32_t l = fix::hypot(k.vx, k.vy) + 1;
        b.route = 0;
        b.x = k.x * 256 + k.vx * 22 * 256 / l; b.y = k.y * 256 + k.vy * 22 * 256 / l;
        b.vx = k.vx + (int32_t)(rnd(g.rng) % 161) - 80; b.vy = k.vy;
        event(g, E_KICKOUT, 3, b.x, b.y, 0);
        return;
    }
    // Side-mounted scoops feed toward the playfield, never through a rail.
    int32_t direction=machine.scoopX<W/2 ? 1 : -1;
    b.x = (machine.scoopX + direction*28) * 256; b.y = machine.scoopY * 256;
    b.drag[0]=b.drag[1]=0;
    b.vx = direction*2110; b.vy = -650;
    event(g, E_KICKOUT, 0, b.x, b.y, 0);
}

uint8_t nextMode(const Player &p, uint8_t *advance) {
    uint8_t k = p.modeNext % NMODES, m = machine.modeOrder[k];
    for (uint8_t n = 0; n < NMODES && (p.modesDone >> m & 1); n++) k = (uint8_t)((k + 1) % NMODES), m = machine.modeOrder[k];
    if (advance) *advance = (uint8_t)(k + 1);
    return m;
}

static void capture(Game &g, Ball &b) {
    b.state = HELD; b.route = 0;
    b.x = machine.scoopX * 256; b.y = machine.scoopY * 256; b.vx = b.vy = 0;
    b.t = 45;
    award(g, E_SCOOP, 0, b);
}

static void drain(Game &g, Ball &b) {
    b.state = OFF;
    g.drains++;
    if (g.ballSave && g.saveArmed && !g.tilted) {
        g.serve++; g.serveAuto = true;
        event(g, E_SAVE, 0, b.x, 0, 0);
        return;
    }
    uint8_t left = ballsInPlay(g) + g.serve + g.ejects;
    if (g.multiball && left <= 1) g.multiball = false;
    event(g, E_DRAIN, left, b.x, 0, 0);
    if (!left) { g.mode = NO_MODE; }
}

static void rules(Game &g, Ball &b, uint8_t idx, int32_t px, int32_t py) {
    Player &p = g.p;
    int32_t x = b.x >> 8, y = b.y >> 8, oy = py >> 8;
    (void)px;
    if (!g.saveArmed && (x < 556 || y > 840)) g.saveArmed = true;
    // A fast crossing can skip a lane or overlap two switch radii.
    // Resolve exactly one lane, nearest the interpolated crossing.
    if ((oy >= machine.lanesY) != (y >= machine.lanesY)) {
        const int ix=(px>>8)+(x-(px>>8))*(machine.lanesY-oy)/(y-oy);
        uint8_t selected=255;
        int best=35;
        for (uint8_t i = 0; i < devices.nLanes; i++) {
            int delta=iabs(ix-laneX(i));
            if(delta<best) {best=delta;selected=i;}
        }
        if(selected!=255) {
            uint8_t i=selected;
            p.lanes |= (uint8_t)(1u << i);
            award(g, E_LANE, i, b);
            if (p.lanes == (1u<<devices.nLanes)-1) {
                p.lanes = 0;
                award(g, E_LANES, p.bonusX, b);
            }
        }
    }
    // SD rollovers are non-solid switches. Swept crossing catches fast balls;
    // per-ball occupancy prevents repeat awards while sitting on the insert.
    for(uint8_t i=0;i<table.features.count;i++) {
        const InsertDef &d=table.features.inserts[i];if(d.control!=I_ROLLOVER)continue;
        uint16_t bit=1u<<i;
        bool inside=iabs(x-d.x)<=18 && iabs(y-d.y)<=18;
        bool crossed=false;
        if((oy>=d.y)!=(y>=d.y)) {
            int32_t ix=(px>>8)+(x-(px>>8))*(d.y-oy)/(y-oy);
            crossed=iabs(ix-d.x)<=18;
        }
        if(!(b.insertInside&bit) && (inside || crossed) && !g.tilted) {
            p.inserts|=bit;award(g,E_LANE,4+i,b);
        }
        if(inside)b.insertInside|=bit;else b.insertInside&=~bit;
    }
    // A missing spinner has neither artwork nor an invisible scoring zone.
    if(spinnerX()>=0 && iabs(x-spinnerX())<=machine.loopX/2 &&
       (oy>=machine.spinY)!=(y>=machine.spinY)) {
        int32_t spins=fix::clamp(iabs(b.vy)/400,1,24);
        g.spinSpeed=(int16_t)fix::clamp(iabs(b.vy)/2,300,3000);
        award(g,E_SPIN,(uint8_t)spins,b);
    }
    // the ramp: in through the mouth going up, fast enough
    for(uint8_t route=0;route<devices.nRoutes;route++) {
      int16_t x0=machine.rampX0,x1=machine.rampX1,y0=machine.rampY0;
      if(route) { const RouteDef &r=devices.routes[route-1]; x0=r.x0; x1=r.x1; y0=r.y0; }
      // Cross the visible lip from below. Sample the crossing, not the
      // end of the frame, so a fast shot cannot skip a narrow entrance.
      int lip=y0+25;
      if (oy>=lip || y<lip || b.vy<=0 || g.tilted) continue;
      int ix=(px>>8)+(x-(px>>8))*(lip-oy)/(y-oy);
      if(ix<=x0 || ix>=x1 || iabs(b.vx)>b.vy) continue;
      if (b.vy > 1700) {
        b.state = ON_RAMP; b.insertInside=0;
        b.route = p.routeOverride<devices.nRoutes ? p.routeOverride : route;
        b.entryOffset=ix-routePath(b.route)[0].x;
        b.x=ix*256; b.y=lip*256;
        b.s = 0; b.t = 0; g.still[idx]=0;          // t: the crest not yet passed
        // A speed ceiling keeps the ride readable on the small screen.
        b.vx = fix::clamp(fix::hypot(b.vx, b.vy), 0, 9600);
        b.vy = 0;
        return;
      }
    // ... or not fast enough: a near miss (for the show only)
      if (b.vy > 500)
        event(g, E_RAMP_FAIL, route, b.x, b.y, 0);
    }
    // the scoop
    {
        int32_t dx = x - machine.scoopX, dy = y - machine.scoopY;
        // A saucer also accepts a clean shot through its open bottom.
        // The previous speed gate rejected nearly every direct shot.
        if (oy<machine.scoopY && dy>=0 && b.vy>0) {
            int ix=x-((x-(px>>8))*dy)/(y-oy);
            if (iabs(ix-machine.scoopX)<=23) { capture(g,b);return; }
        }
        if (dx*dx+dy*dy < 19*19 && iabs(b.vx)+iabs(b.vy)<7000) { capture(g,b);return; }
    }
    // the kickers: a slow ball drops in and is held
    for (uint8_t i = 0; i < table.kickers.count; i++) {
        const KickerDef &k = table.kickers.k[i];
        int32_t dx = x - k.x, dy = y - k.y;
        if (dx * dx + dy * dy < 18 * 18 && iabs(b.vx) + iabs(b.vy) < 7000) {
            b.state = HELD; b.route = (uint8_t)(1 + i); b.t = k.hold;
            b.x = k.x * 256; b.y = k.y * 256; b.vx = b.vy = 0;
            award(g, E_KICKER, i, b);
            return;
        }
    }
    for(uint8_t side=0;side<2;side++) {
        const KickbackDef &k=devices.kickbacks[side];
        if(!g.tilted && (p.kickbackMask>>side&1) && oy>=k.y && y<k.y && b.vy<0 && iabs(x-k.x)<25) {
            p.kickbackMask &= (uint8_t)~(1u<<side);
            b.vx=k.vx; b.vy=k.vy;
            event(g,E_KICKOUT,side+1,b.x,b.y,0); // scoop0, left1, right2
        }
    }
    if (b.y < -40 * 256) { drain(g, b); return; }
    (void)idx;
}

// Over the crest of the wire: the shot counts.
static void rampMade(Game &g, Ball &b) {
    award(g, E_RAMP, b.route, b);
}

// A step may pass a sharp crest and finish lower. Its net height change is
// insufficient to decide whether it could reach that intermediate height.
static int32_t crossedPeak(uint8_t route, int32_t s0, int32_t s1, int32_t peak) {
    if(s0>s1) { const int32_t swap=s0;s0=s1;s1=swap; }
    const P3 *path=routePath(route);
    int32_t at=0;
    for(uint8_t i=1;i<routePointCount(route);i++) {
        at+=rampSegLen[route][i-1]*256;
        if(at>s1) break;
        if(at>=s0) {
            const int32_t h=heightAt(path,i,routePointCount(route));
            if(h>peak) peak=h;
        }
    }
    return peak;
}

static void stepRamp(Game &g, Ball &b) {
    int32_t x, y, z, x0, y0, z0, h0, h;
    const int32_t s0=b.s;
    rampPoint(b.s, x0, y0, z0, b.route, &h0);
    b.s += b.vx;
    const bool riding=rampPoint(b.s, x, y, z, b.route, &h);
    // Pay for every crossed peak, including a backwards step to the mouth.
    const int32_t peak=crossedPeak(b.route,s0,b.s,h>h0?h:h0);
    if(b.vx*b.vx <= 2*(int32_t)machine.gravity*(peak-h0)*16) {
        b.s=s0;b.vx=-b.vx;return;
    }
    if (b.s <= 0) {
        // too weak to make it: back down the wire and out of the mouth
        const P3 *p = routePath(b.route);
        int32_t dx = p[0].x - p[1].x, dy = p[0].y - p[1].y, l = fix::hypot(dx, dy) + 1;
        b.state = PLAY; b.z = 0;
        b.x = (p[0].x+b.entryOffset) * 256; b.y = p[0].y * 256;
        // Give back the final descent to the mouth, still in the same units.
        const int32_t e=b.vx*b.vx + 2*(int32_t)machine.gravity*(h0-p[0].y*16)*16;
        int32_t sp=e>0?(int32_t)fix::isqrt((uint32_t)e):0;
        b.vx = dx * sp / l; b.vy = dy * sp / l;
        event(g, E_RAMP_FAIL, b.route, b.x, b.y, 0);
        return;
    }
    // Pay for the attempted climb before publishing a new position or award.
    int32_t e=b.vx*b.vx - 2*(int32_t)machine.gravity*(h-h0)*16;
    e-=e>>8;
    if(e<=0) { b.s=s0; b.vx=-b.vx; return; }
    if(e>16000*16000) e=16000*16000;
    const int32_t v=(int32_t)fix::isqrt((uint32_t)e);
    b.vx=b.vx>0?v:-v;
    if (!b.t && b.vx>0 && b.s >= rampCrest[b.route]) { b.t = 1; rampMade(g, b); }
    if (!riding) {
        // off the end, onto its inlane
        if (!b.t) rampMade(g, b);
        b.state = PLAY;
        b.x = x * 256; b.y = y * 256;
        b.drag[0]=b.drag[1]=0;
        if(b.route) {
            b.vx=devices.routes[b.route-1].exitVx; b.vy=devices.routes[b.route-1].exitVy;
        } else {
            // Follow the last stretch onto the rubber at repeatable speed.
            const P3 *p=machine.ramp+NRAMP-2;
            int32_t dx=p[1].x-p[0].x, dy=p[1].y-p[0].y, l=fix::hypot(dx,dy)+1;
            int32_t sp=1000;
            b.vx=dx*sp/l; b.vy=dy*sp/l;
        }
        b.z = 0;
        return;
    }
    b.x = x * 256; b.y = y * 256; b.z = (int16_t)z;
    // Close the measured entry offset over the painted 60 mm flare.
    // Rollbacks follow that same path back through the lip.
    if (b.s < 60*256) b.x+=b.entryOffset*(60*256-b.s)/60;

}

// Several balls can rest together in the V against the return guide.
// The outermost one may touch only the other balls and the guide.
static int heelSide(const Game &g,const Ball &b) {
    for(uint8_t i=0;i<2;i++) {
        const auto &d=devices.flippers[i];
        int h=(b.y>>8)-d.y;
        if(g.fl[i].a==d.up && h>=R && h<5*R && iabs((b.x>>8)-d.x)<4*R) return i;
    }
    return -1;
}

#if defined(CHTEST) && defined(FLOW_RELEASE)
static bool heldAtHeel(const Game &g,const Ball &b) {return heelSide(g,b)>=0;}
#endif

// At rest, contact impulses between the raised bat and the guide leave
// a subpixel oscillation. Sleep only an isolated ball already inside that
// pocket, after a sustained low-speed hold. Nominal Q8 position measured
// on the common return guide of all 19 layouts. A flip or nudge wakes it.
static void restBall(Game &g,Ball &b,uint8_t slot,int side) {
    const auto &d=devices.flippers[side];
    int32_t x=d.x*256+(side?-608:608), y=d.y*256+7120;
    if(!g.multiball && iabs(b.x-x)<192 && iabs(b.y-y)<192) {
        if(g.still[slot]<48) ++g.still[slot];
        else {
            b.x=x;b.y=y;b.vx=b.vy=0;
            b.drag[0]=b.drag[1]=0;
        }
    } else g.still[slot]=0;
}

void tick(Game &g, uint8_t keys) {
    g.nev = 0;
    g.ticks++;
    g.prevKeys = g.keys;
    g.keys = keys;
    Player &p = g.p;
    uint8_t pressed = (uint8_t)(keys & ~g.prevKeys);

    // timers and the table's bits
    for (uint8_t i = 0; i < bumperCount(); i++) if (g.bumpFlash[i]) g.bumpFlash[i]--;
    for (uint8_t i = 0; i < 2; i++) if (g.slingFlash[i]) g.slingFlash[i]--;
    if (g.targetFlash) g.targetFlash--;
    g.spinAngle = (uint16_t)(g.spinAngle + g.spinSpeed * 4);
    g.spinSpeed = (int16_t)(g.spinSpeed * 15 / 16);
    if (g.bumpT) g.bumpT--;
    if (g.ringT) g.ringT--;
    // The bob swings with a ~0.6 s period and settles in a second or two.
    // One bump stays clear of the ring; two in time with its swing, a double
    // tap or a flurry reach it; a bump against the swing calms it.
    for (uint8_t a = 0; a < 2; a++) {
        int32_t v = g.bobV[a] - ((g.bob[a] * 7) >> 8);
        v -= (v * 4) >> 8;
        int32_t x = g.bob[a] + v;
        if (iabs(x) > TILT_RING) {
            x = x > 0 ? TILT_RING : -TILT_RING;
            v = -(v >> 1);                    // the ring takes half its swing
            if (!g.tilted && !g.ringT) {
                g.ringT = 60;                     // one shove's rattle is one warning
                if (++g.warnings >= 3) {
                    g.tilted = true;
                    g.ballSave = 0;
                    g.mode = NO_MODE;
                    event(g, E_TILT, 0, 300 * 256, 600 * 256, 0);
                } else {
                    event(g, E_WARN, g.warnings, 300 * 256, 600 * 256, 0);
                }
            }
        }
        g.bob[a] = (int16_t)x; g.bobV[a] = (int16_t)v;
    }
    if (p.targetResetT && !--p.targetResetT) p.targets = 0;
    if (g.ballSave && g.saveArmed) g.ballSave--;
    if (g.mode != NO_MODE && g.modeT && !--g.modeT) {
        event(g, E_MODE_FAIL, g.mode, 300 * 256, 600 * 256, 0);
        g.mode = NO_MODE;
    }
    // flipper buttons: lane change on a press, the coils
    if (g.tilted) keys &= (uint8_t)~(K_LEFT | K_RIGHT);
    uint8_t laneMask=(1u<<devices.nLanes)-1;
    if ((pressed & (K_LEFT | K_RIGHT)) && !g.tilted && p.lanes != laneMask && p.lanes) {
        if (pressed & K_LEFT) p.lanes = (uint8_t)(((p.lanes >> 1) | (p.lanes << (devices.nLanes-1))) & laneMask);
        else p.lanes = (uint8_t)(((p.lanes << 1) | (p.lanes >> (devices.nLanes-1))) & laneMask);
    }
    bool flipMoving = false;
    for (uint8_t s = 0; s < devices.nFlippers; s++) {
        const FlipperDef &d=devices.flippers[s];
        bool up = keys & d.key;
        Flipper &f = g.fl[s];
        if (f.eos) f.eos--;
        if (up && f.a < d.up) { if (f.w <= 0) f.w = 1; }  // the sub-steps accelerate it
        else if (!up && f.a > d.rest) f.w = -1700;
        else f.w = 0;
        // A distant button press should never change the rounding of a
        // plunge or orbit. Resolve a stroke finely only within reach, with
        // room for a full tick at the speed cap before the next check.
        if (f.w && !flipMoving) for(const auto &ball:g.balls) {
            int reach=d.length+FLIP_R0+R+65;
            if(ball.state==PLAY && iabs((ball.x>>8)-d.x)<=reach &&
                    iabs((ball.y>>8)-d.y)<=reach) flipMoving=true;
        }
    }

    // the bump: straight up the table (pulling balls off the side walls), or
    // from a side; the cabinet's jolt sets the bob swinging the other way
    if ((pressed & K_NUDGE) && !g.tilted) {
        int32_t side = keys & K_SIDE_L ? -1 : keys & K_SIDE_R ? 1 : 0;
        for (uint8_t i = 0; i < MAXB; i++) {
            Ball &b = g.balls[i];
            if (b.state != PLAY || inLane(b)) continue;
            if (side) { b.vx += side * 1000; b.vy += 320; }
            else { b.vy += 640; b.vx += b.x < 280 * 256 ? 600 : -600; }
        }
        int32_t kick = g.bumpT ? 2 * TILT_KICK : TILT_KICK;
        g.bobV[side ? 0 : 1] -= (int16_t)(side ? side * kick : kick);
        g.bumpT = 14;
    }

    // serve balls into the plunger lane, eject extra balls from the scoop
    if (g.serve) {
        bool laneBusy = false;
        for (uint8_t i = 0; i < MAXB; i++) {
            const Ball &b = g.balls[i];
            if (b.state == PLAY && b.x > 556 * 256 && b.y < 300 * 256) laneBusy = true;
        }
        if (!laneBusy) {
            for (uint8_t i = 0; i < MAXB; i++) {
                if (g.balls[i].state != OFF) continue;
                placeInLane(g, g.balls[i]);
                g.serve--;
                if (g.serveAuto) g.autoLaunch = 40;
                break;
            }
        }
    }
    if (g.ejects && g.ejectT && !--g.ejectT) {
        for (uint8_t i = 0; i < MAXB; i++) {
            if (g.balls[i].state != OFF) continue;
            g.balls[i].route = 0;      // a scoop ball, whatever this slot last rode
            eject(g, g.balls[i]);
            g.ejects--;
            if (g.ejects) g.ejectT = 60;
            break;
        }
        if (g.ejects && !g.ejectT) g.ejectT = 30;   // no free ball yet: try again
    }

    // the plunger
    {
        Ball *lb = nullptr;
        for (uint8_t i = 0; i < MAXB; i++) if (inLane(g.balls[i]) && iabs(g.balls[i].vy) < 300) lb = &g.balls[i];
        if (lb && g.autoLaunch) {
            const uint8_t power=table.layout.autoLaunchPower?table.layout.autoLaunchPower:255;
            g.plunger = (uint8_t)(g.plunger + 6 > power ? power : g.plunger + 6);
            if (!--g.autoLaunch) {
                launch(g,*lb,power);
                g.plunger=0;
            }
        } else if (lb && (keys & K_PLUNGE)) {
            g.plunger = (uint8_t)(g.plunger + 4 > 255 ? 255 : g.plunger + 4);
        } else if (lb && (g.prevKeys & K_PLUNGE) && g.plunger > 3) {
            launch(g, *lb, g.plunger);
            g.plunger = 0;
        } else if (g.plunger) {
            g.plunger = (uint8_t)(g.plunger > 24 ? g.plunger - 24 : 0);
        }
    }

    // physics: gravity, then sub-steps sized to the fastest thing moving
    int32_t px[MAXB], py[MAXB];
    int32_t maxv = 0;
    for (uint8_t i = 0; i < MAXB; i++) {
        Ball &b = g.balls[i];
        px[i] = b.x; py[i] = b.y;
        if(b.releasingTargets) {
            uint8_t touching=0;
            if(b.state==PLAY) for(uint8_t k=0;k<machine.nsegs;k++) {
                const auto &sg=machine.segs[k];
                uint8_t target=targetIndex(sg.kind);
                if(target<devices.nTargets && nearSegment(b,sg)) touching|=1u<<target;
            }
            b.releasingTargets&=touching;
        }
        if (b.state != PLAY) continue;
        b.vy -= machine.gravity;
        b.vx=dragVelocity(b.vx,b.drag[0]); b.vy=dragVelocity(b.vy,b.drag[1]);
        // a speed limit (no flipper or bumper should ever send it faster)
        b.vx = fix::clamp(b.vx, -16000, 16000); b.vy = fix::clamp(b.vy, -16000, 16000);
        int32_t v = iabs(b.vx) > iabs(b.vy) ? iabs(b.vx) : iabs(b.vy);
        if (v > maxv) maxv = v;
    }
    int32_t n = 1 + maxv / (5 * 256);
    if (flipMoving && n < 8) n = 8;
    if (n > 14) n = 14;
    for (int32_t sub = 0; sub < n; sub++) {
        for (uint8_t s = 0; s < devices.nFlippers; s++) {
            Flipper &f = g.fl[s];
            const FlipperDef &d=devices.flippers[s];
            if (!f.w) continue;
            // The coil accelerates the bat smoothly, so a ball resting on it is
            // carried through the stroke and leaves where the flip timing says.
            if (f.w > 0) f.w = (int16_t)(f.w + FLIP_ACC / n > FLIP_WMAX ? FLIP_WMAX : f.w + FLIP_ACC / n);
            int32_t a = f.a + f.w / n;
            if (a >= d.up) { a = d.up; f.w = 0; f.eos = 2; }   // this tick and the next: the catch window
            if (a <= d.rest) { a = d.rest; f.w = 0; }
            f.a = (int16_t)a;
        }
        for (uint8_t i = 0; i < MAXB; i++) {
            Ball &b = g.balls[i];
            if (b.state != PLAY) continue;
            b.x += b.vx / n;
            b.y += b.vy / n;
        }
        // balls on balls first, so the walls have the last word
        for (uint8_t i = 0; i < MAXB; i++)
            for (uint8_t j = (uint8_t)(i + 1); j < MAXB; j++)
                if (g.balls[i].state == PLAY && g.balls[j].state == PLAY) hitBalls(g.balls[i], g.balls[j]);
        for (uint8_t i = 0; i < MAXB; i++) {
            Ball &b = g.balls[i];
            if (b.state != PLAY) continue;
            int bd = band(b.y >> 8);
            for(uint8_t pass=0;pass<4;pass++) {
                uint32_t bits=bandBits[bd][pass&1];
                while(bits) {
                    uint8_t k=__builtin_ctz(bits);
                    bits &= bits-1;
                    hitSeg(g,b,(pass&1)*32+k,pass>>1,i);
                }
            }
            for (uint8_t k = 0; k < bumperCount(); k++) hitBumper(g, b, k);
            for(uint8_t s=0;s<devices.nFlippers;s++) hitFlipper(g,b,s);
        }
    }

    // the rules, ball by ball
    for (uint8_t i = 0; i < MAXB; i++) {
        Ball &b = g.balls[i];
        if (b.state == ON_RAMP) {
            const int32_t before=b.s;
            stepRamp(g,b);
            // Extend the existing slow-ball search to virtual routes. A local
            // valley can reject both steps forever; a flat wire can crawl at
            // one Q8 unit. This is recovery, not added coil or gravity energy.
            if(b.state==ON_RAMP && iabs(b.s-before)<120) {
                if(++g.still[i]>300) {
                    g.still[i]=0;
                    if(b.t) {
                        // Already credited: use its authored exit, no new award.
                        b.s=rampLength(b.route)+1;b.vx=1;stepRamp(g,b);
                    } else {
                        const P3 &mouth=routePath(b.route)[0];
                        b.state=PLAY;b.x=mouth.x*256;b.y=mouth.y*256;
                        b.z=0;b.vx=b.vy=0;b.s=0;
                        event(g,E_RAMP_FAIL,b.route,b.x,b.y,0);
                    }
                }
            } else g.still[i]=0;
            continue;
        }
        if (b.state == HELD) {
            if (b.t && !--b.t) eject(g, b);
            continue;
        }
        if (b.state != PLAY) continue;
        rules(g, b, i, px[i], py[i]);
        // ball search: stuck somewhere, kick it loose
        if (b.state == PLAY && !inLane(b) && iabs(b.vx) + iabs(b.vy) < 120) {
            int side=heelSide(g,b);
            if(side>=0) {restBall(g,b,i,side);continue;}
            if (++g.still[i] > 300) {
                g.still[i] = 0;
                b.vy += 1500;
                b.vx += (int32_t)(rnd(g.rng) % 1601) - 800;
            }
        } else {
            g.still[i] = 0;
        }
    }
}

bool ballOver(const Game &g) {
    return ballsInPlay(g) == 0 && g.serve == 0 && g.ejects == 0;
}

uint32_t endBall(Game &g) {
    Player &p = g.p;
    uint32_t b = g.tilted ? 0 : p.bonus * p.bonusX;
    p.score += b;
    p.bonus = 0;
    p.bonusX = 1;
    g.mode = NO_MODE;
    g.multiball = false;
    return b;
}

bool nextBall(Game &g) {
    return ++g.p.ball <= 3;
}

int8_t draining(const Game &g) {
    for (uint8_t i = 0; i < MAXB; i++) {
        const Ball &b = g.balls[i];
        if (b.state != PLAY || b.vy >= 0) continue;
        int32_t x = b.x >> 8, y = b.y >> 8;
        bool middle = y < 105 && iabs(x - 280) < 34;
        bool outlane = y < 260 && (x < 40 || (x > 520 && x < 560));
        if (middle || outlane) return (int8_t)i;
    }
    return -1;
}

// ------------------------------------------------------------------ the AI's hands

void aiReset(Ai &ai, uint32_t seed) {
    Ai z = {};
    ai = z;
    ai.rng = seed ? seed : 7;
    ai.wait = 30;
    ai.pull = 220;
}

uint8_t aiKeys(const Game &g, Ai &ai, uint8_t skill, uint8_t nerve) {
    uint8_t k = 0;
    // the plunger: wait a beat, pull to the chosen power, let go
    bool laneBall = false;
    for (uint8_t i = 0; i < MAXB; i++) if (inLane(g.balls[i]) && !g.autoLaunch) laneBall = true;
    if (laneBall) {
        if (ai.wait) ai.wait--;
        else if (g.plunger < ai.pull) k |= K_PLUNGE;
    } else {
        ai.wait = (uint8_t)(25 + rnd(ai.rng) % 30);
        ai.pull = (uint8_t)(150 + rnd(ai.rng) % 106);
    }
    // the longer a ball lasts, the shakier the hands (+1 skill point lost every 4 s)
    if (ai.tired < 0xFFFF) ai.tired++;
    int32_t miss = 255 - skill + ai.tired / 240;
    if (miss > 255) miss = 255;
    skill = (uint8_t)(255 - miss);
    // A good player traps the ball, then lets it roll down the flipper and
    // flips when it reaches the spot for the shot it wants.
    const Ball *one = nullptr;
    uint8_t live = 0;
    for (uint8_t i = 0; i < MAXB; i++)
        if (g.balls[i].state != OFF && !inLane(g.balls[i])) { live++; one = &g.balls[i]; }
    if (live == 1 && one->state == PLAY && skill > 210) {
        const Ball &b = *one;
        int32_t x = b.x >> 8, y = b.y >> 8, sp = iabs(b.vx) + iabs(b.vy);
        if (ai.aimAt) {
            uint8_t s = ai.aimSide, key = s ? K_RIGHT : K_LEFT;
            const FlipperDef &d=devices.flippers[s];
            int32_t dx = (x - d.x) * (s ? -1 : 1);
            if (y > d.y+70 || b.vy > 400) ai.aimAt = 0;
            else if (dx >= ai.aimAt) {
                ai.aimAt = 0;
                ai.hold[s] = 14; ai.rest[s] = 10;
                return (uint8_t)(k | key);
            } else return k;
        }
        for (uint8_t s = 0; s < 2; s++) {
            uint8_t key = s ? K_RIGHT : K_LEFT;
            const FlipperDef &d=devices.flippers[s];
            int32_t dx = (x - d.x) * (s ? -1 : 1), dy=y-d.y;
            if (dx < -20 || dx > d.length || dy > 90 || b.vy > 300) continue;
            if (dx < 14 && dy < 44 && sp < 200 && g.fl[s].a > d.up - 300) {
                // cradled: settle, then pick the shot the table wants
                if (++ai.settle < 20) return (uint8_t)(k | key);
                ai.settle = 0;
                // the right flipper has the ramp; the left the loop, the scoop and the bumpers
                const Player &p = g.p;
                uint8_t at = s ? machine.aiAim[0] : machine.aiAim[1];
                if (g.mode == 3) at = machine.aiAim[2];                                   // PIXEL: the targets
                else if (!s && g.mode == 1) at = machine.aiAim[3];                        // BLAZE: the bumpers
                else if (!s && g.mode != 0 && !g.multiball && (p.locks || (p.modeLit && g.mode == NO_MODE))) at = machine.aiAim[4];
                int32_t err = 2 + miss / 4;
                ai.aimSide = s;
                ai.aimAt = (uint8_t)fix::clamp(at + (int32_t)(rnd(ai.rng) % (uint32_t)(2 * err + 1)) - err,1,d.length-1);
                ai.hold[0] = ai.hold[1] = 0;
                return k;
            }
            // a slow ball on the flipper: trap it
            if (sp < 1600 && dx > 0 && !ai.hold[s] && (int32_t)(rnd(ai.rng) % 128) < (skill - 210) * (300 - nerve) / 64) { ai.hold[s] = 40; ai.settle = 0; }
        }
    }
    // the flippers: up as a ball comes down on that side, held while it falls;
    // a weaker hand reacts later and now and then misses one
    for (uint8_t s = 0; s < 2; s++) {
        uint8_t key = s ? K_RIGHT : K_LEFT;
        if (ai.hold[s]) { ai.hold[s]--; k |= key; continue; }
        if (ai.rest[s]) { ai.rest[s]--; continue; }
        bool want = false;
        for (uint8_t i = 0; i < MAXB; i++) {
            const Ball &b = g.balls[i];
            if (b.state != PLAY || inLane(b) || b.vy >= 0) continue;
            int32_t middle=(devices.flippers[0].x+devices.flippers[1].x)/2;
            if ((b.y >> 8) <= devices.flippers[s].y+70 && (((b.x >> 8) >= middle) == (s == 1))) want = true;
            // Upper paddles share the player's buttons. Watch their actual
            // approach zones too, rather than waiting for the lower pair.
            for(uint8_t f=2;f<devices.nFlippers;f++) {
                const FlipperDef &d=devices.flippers[f];
                if(d.key!=key)continue;
                int32_t dx=((b.x>>8)-d.x)*(d.mirror?-1:1),dy=(b.y>>8)-d.y;
                if(dx>=-20 && dx<=d.length+25 && dy>=-35 && dy<=90)want=true;
            }
        }
        if (!want) { ai.react[s] = 0; continue; }
        if (!ai.react[s]) {
            if ((int32_t)(rnd(ai.rng) & 65535) < miss * miss * 9 / 10) { ai.rest[s] = 20; continue; }   // fumbles it
            ai.react[s] = (uint8_t)(1 + rnd(ai.rng) % (uint32_t)(1 + miss / 12));
        }
        if (ai.react[s] > 1) { ai.react[s]--; continue; }
        k |= key;
    }
    return k;
}

}  // namespace pin
