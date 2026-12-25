// BLGolf host tests: the holes are sound, the clubs are in order, the ball
// flies, rolls, drops and drowns as it should, and the AI gets round.
//   chgame test        (builds with -DCHTEST, graphics-free)
//   test_golf.exe card  prints every hole and the AI's scorecard
#include <stdio.h>
#include <string.h>
#include "../../Golf.h"
#include "../../Save.h"

using namespace golf;
using course::Hole;

static int fails = 0;
static bool verbose = false;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void testHoles() {
    for (uint8_t venue = 0; venue < Settings::VENUES; venue++) {
    course::selected = venue;
    int par = 0;
    for (uint8_t i = 0; i < course::HOLES; i++) {
        Hole h, h2;
        course::make(h, i, 5);
        course::make(h2, i, 5);
        CHECK(memcmp(&h, &h2, sizeof h) == 0, "hole %d: not deterministic", i + 1);
        int32_t yd = course::yards(h.len);
        CHECK(h.index == i && h.par >= 3 && h.par <= 5, "venue %u hole %u invalid identity", venue, i);
        CHECK(yd >= 70 && yd <= 800, "venue %u hole %u mapped route %d yards", venue, i, yd);
        CHECK(h.np >= 2 && h.np <= course::MAX_PATH && h.nr > 0 && h.nr <= course::MAX_RINGS &&
              h.nv <= course::MAX_VERTICES && h.nt <= course::MAX_TREES, "hole %d: geometry capacity", i + 1);
        int length = 0;
        for (uint8_t p = 0; p + 1 < h.np; p++) {
            CHECK(h.seg[p] > 0 && h.seg[p] == course::hyp(h.px[p+1]-h.px[p], h.py[p+1]-h.py[p]),
                  "venue %u hole %u segment %u", venue, i, p);
            length += h.seg[p];
        }
        CHECK(length == h.len, "venue %u hole %u route sum", venue, i);
        par += h.par;
        CHECK(course::terrain(h, 0, 0) == course::TEE, "hole %d: the tee is %s", i + 1,
              course::TERRAIN_NAME[course::terrain(h, 0, 0)]);
        CHECK(course::terrain(h, h.cupX, h.cupY) == course::GREEN, "hole %d: the cup is off the green", i + 1);
        // Course vegetation is source-dependent, including treeless links.
        for (uint8_t t = 0; t < h.nt; t++) {
            uint8_t ter = course::terrain(h, h.trees[t].x, h.trees[t].y);
            CHECK(ter == course::ROUGH || ter == course::WOODS || ter == course::FAIRWAY,
                  "hole %d: tree %d on %s", i + 1, t, course::TERRAIN_NAME[ter]);
        }
        if (verbose)
            printf("venue %u hole %2d par %d %3d yds  rings %u vertices %u trees %u  wind %u mph\n", venue, i + 1, h.par, yd,
                   h.nr, h.nv, h.nt, h.windMph);
    }
    CHECK(course::totalPar(0, 18) == par && course::totalPar(0, 9)+course::totalPar(9,9) == par,
          "venue %u directory and hole pars differ", venue);
    }
    course::selected = 0;
}

static void testClubs() {
    for (uint8_t c = 1; c < PT; c++)
        CHECK(clubReach(c, course::FAIRWAY) < clubReach((uint8_t)(c - 1), course::FAIRWAY), "club %d reaches past %d", c, c - 1);
    CHECK(clubReach(I7, course::ROUGH) < clubReach(I7, course::FAIRWAY), "the rough should cost distance");
    CHECK(!clubAllowed(DR, course::FAIRWAY) && clubAllowed(DR, course::TEE), "the driver is for the tee");
}

// A flat practice ground: all fairway, a green far away.
static void rectangle(Hole &h, int x1, int y1, int x2, int y2, uint8_t material) {
    uint8_t ax=(uint8_t)((x1-h.x0)/h.stepX), ay=(uint8_t)((y1-h.y0)/h.stepY);
    uint8_t bx=(uint8_t)((x2-h.x0)/h.stepX), by=(uint8_t)((y2-h.y0)/h.stepY);
    course::Ring &r=h.rings[h.nr++];
    r={h.nv,4,material,ax,ay,bx,by};
    h.vertices[h.nv++]={ax,ay}; h.vertices[h.nv++]={bx,ay};
    h.vertices[h.nv++]={bx,by}; h.vertices[h.nv++]={ax,by};
}
static void flat(Hole &h) {
    memset(&h, 0, sizeof h);
    h.np=3; h.par=5; h.x0=-4000; h.y0=-1000; h.stepX=h.stepY=40; h.heightStep=1;
    h.px[1] = 0; h.py[1] = 3500; h.px[2] = 0; h.py[2] = 7000;
    h.seg[0] = 3500; h.seg[1] = 3500; h.len = 7000;
    h.gr = 40; h.cupX = 0; h.cupY = 7000;
    rectangle(h,-4000,-1000,6200,9200,course::FAIRWAY);
    rectangle(h,-80,-80,80,80,course::TEE);
    rectangle(h,-80,6920,80,7080,course::GREEN);
}

static void testGeometry() {
    Hole h; flat(h);
    rectangle(h,-600,1200,600,2400,course::WATER);
    rectangle(h,-200,1600,200,2000,course::WATER|128);
    CHECK(course::terrain(h,400,1800)==course::WATER, "polygon water outer ring");
    CHECK(course::terrain(h,0,1800)==course::FAIRWAY, "polygon island interior ring");
    rectangle(h,320,1720,520,1920,course::GREEN);
    CHECK(course::terrain(h,400,1800)==course::GREEN, "last mapped surface must win");
    rectangle(h,-600,1200,600,2400,course::MOWING);
    rectangle(h,-200,1600,200,2000,course::MOWING|128);
    rectangle(h,-600,1200,600,2400,course::TUFTS);
    CHECK(course::terrain(h,400,1800)==course::GREEN, "decoration must not replace green lie");
    CHECK(course::terrain(h,0,1800)==course::FAIRWAY, "decoration must not fill hazard island");
    CHECK(course::terrain(h,-400,1800)==course::WATER, "decoration must not hide water from physics");
    CHECK(course::terrain(h,6201,0)==course::OUTSIDE, "stream boundary is explicit out of bounds");
    h.np=4; h.px[1]=0; h.py[1]=1000; h.px[2]=600; h.py[2]=1800; h.px[3]=600; h.py[3]=2800;
    h.seg[0]=h.seg[1]=h.seg[2]=1000; h.len=3000;
    int32_t x,y,along;
    course::pathPoint(h,2500,0,x,y);
    CHECK(x==600 && y==2300 && course::pathDist(h,x,y,&along)==0 && along==2500, "multi-segment dogleg route");
    h.heightBase=-50; h.heightStep=2;
    for(int row=0;row<9;row++) for(int col=0;col<9;col++) h.elevations[row*9+col]=3*col+5*row;
    CHECK(course::height(h,h.x0,h.y0)==-50, "negative course elevation datum");
    CHECK(course::height(h,h.x0+5100,h.y0+5100)==14, "bilinear centre elevation");
    for(uint16_t i=0;i<h.nv;i++) {
        fix::V3 v=course::vertex(h,i);
        CHECK(v.z==course::height(h,v.x,v.y), "render/collision elevation disagree");
    }
    flat(h); Wind calm={0,0};
    Outcome low=simulate(h,0,0,I7,16384,POWER_FULL,0,course::TEE,calm);
    h.heightBase=1200;
    Outcome high=simulate(h,0,0,I7,16384,POWER_FULL,0,course::TEE,calm);
    CHECK(low.x==high.x && low.y==high.y && low.mode==high.mode, "elevation datum changed ball physics");
}

static void testFlight() {
    Hole h;
    flat(h);
    Wind calm = {0, 0};
    for (uint8_t c = DR; c < PT; c++) {
        Outcome o = simulate(h, 0, 0, c, 16384, POWER_FULL, 0, course::FAIRWAY, calm);
        int32_t yd = course::yards(o.y);
        CHECK(yd >= CLUB[c].yards - 6 && yd <= CLUB[c].yards + 6, "%s: %d yds, want %d", CLUB[c].name, yd, CLUB[c].yards);
        CHECK(fix::iabs(o.x) < 3, "%s: drifted %d dm in still air", CLUB[c].name, o.x);
        Outcome s = simulate(h, 0, 0, c, 16384, POWER_FULL, 80, course::FAIRWAY, calm);
        Outcome k = simulate(h, 0, 0, c, 16384, POWER_FULL, -80, course::FAIRWAY, calm);
        CHECK(s.x > 30 && k.x < -30, "%s: early should slice right (%d), late hook left (%d)", CLUB[c].name, s.x, k.x);
    }
    // a following wind carries further
    h.windMph = 12; h.windDir = 16384;
    Outcome down = simulate(h, 0, 0, I7, 16384, POWER_FULL, 0, course::FAIRWAY, wind(h));
    h.windDir = 49152;
    Outcome up = simulate(h, 0, 0, I7, 16384, POWER_FULL, 0, course::FAIRWAY, wind(h));
    CHECK(down.y > up.y + 150, "wind: downwind %d vs into %d", down.y, up.y);
}

static void testPutts() {
    Hole h; flat(h); h.cupX=0; h.cupY=7000;
    rectangle(h,-640,6360,640,7640,course::GREEN);
    h.slopeX=30; h.slopeY=-30; h.windMph=14;
    for(uint8_t level=0;level<3;level++) for(int d=1;d<600;d+=11) {
        int target=puttTarget(d), width=puttWindow(d,level);
        // the eased scanner's stops over one sweep, as Screens.cpp runs it
        int best=1000;
        for(uint32_t k=1;k*SCAN_STEP[level]<=32768u;k++) {
            int m=scanMeter((uint16_t)(k*SCAN_STEP[level]),1000);
            if(fix::iabs(m-target)<best) best=fix::iabs(m-target);
        }
        CHECK(best<=width,"perfect putt unreachable at level %u, distance %d",level,d);
        for(int e=-width;e<=width;e+=width) {
            Ball b; place(b,0,7000-d); putt(b,h,(int16_t)(target+e),level,12345);
            int ticks=0; while(moving(b) && ticks++<65) step(b,h,wind(h));
            CHECK(b.mode==HOLED && dmX(b)==h.cupX && dmY(b)==h.cupY,"perfect putt must sink despite slope/wind");
        }
        CHECK(puttChance(d,target+width+2,level)>puttChance(d,target+width+20,level),"near misses must lose probability");
        CHECK(puttChance(d,target+width+60,level)==0,"bad putts cannot sink");
        for(int sign=-1;sign<=1;sign+=2) {
            Ball b; place(b,0,7000-d); putt(b,h,(int16_t)(target+sign*150),level,1);
            int ticks=0; while(moving(b) && ticks++<65) step(b,h,wind(h));
            CHECK(b.mode==REST && cupDist(h,dmX(b),dmY(b))>0,"miss must leave another putt");
            CHECK(course::terrain(h,dmX(b),dmY(b))==course::GREEN,"miss stays on the green");
        }
    }
    int made=0;
    for(uint32_t i=0;i<1024;i++) {
        Ball b; place(b,0,6900); putt(b,h,puttTarget(100)+puttWindow(100,1)+10,1,i*7919);
        while(moving(b)) step(b,h,wind(h));
        made+=b.mode==HOLED;
    }
    CHECK(made>550 && made<900,"near-perfect sample should contain sinks and misses: %d",made);
    CHECK(puttTarget(10)<puttTarget(100) && puttWindow(10,1)>puttWindow(100,1),"long putts move target and narrow window");
    CHECK(aimSpread(1000,DR,course::TEE,0,1)>aimSpread(100,DR,course::TEE,0,1),"distance grows ring");
    CHECK(aimSpread(1000,DR,course::ROUGH,14,1)>aimSpread(1000,DR,course::TEE,0,1),"wind and lie grow ring");
}

// The swing meter: a frame-perfect hand can always reach PERFECT, and the
// putter's bar shrinks so short putts use the whole meter.
static void testMeter() {
    for (uint8_t level = 0; level < 3; level++) {
        int16_t sp = METER_SPEED[level], back = (int16_t)(sp * 5 / 4);
        // The eased sweep reaches the overswing and its steps stay small enough
        // to aim with. Whatever it stops on, the return starts on a multiple of
        // its step (at most one step lower), so a tick lands on the mark itself.
        int32_t prev = 0, top = 0, step = 0;
        for (uint32_t k = 1; k * SCAN_STEP[level] <= 32768u; k++) {
            int32_t m = scanMeter((uint16_t)(k * SCAN_STEP[level]), POWER_MAX);
            if (m - prev > step) step = m - prev;
            if (m > top) top = m;
            prev = m;
            int32_t r = m - m % back;
            CHECK(r >= 0 && r % back == 0 && m - r < back, "level %d: the return from %d misses the mark", level, m);
        }
        CHECK(top >= POWER_MAX * 98 / 100, "level %d: the sweep tops out at %d", level, top);
        CHECK(step <= 32, "level %d: the sweep steps %d units a tick at its fastest", level, step);
        if (level) CHECK(PERFECT_WIN[level] * 100 / back <= PERFECT_WIN[level - 1] * 100 / (METER_SPEED[level - 1] * 5 / 4),
                         "level %d: PERFECT wider (in ticks) than the level below", level);
    }
    int32_t reach = clubReach(PT, course::GREEN);
    CHECK(putShift(reach, reach) == 0 && putShift(reach, reach / 2) == 0, "long putts use the full bar");
    CHECK(putShift(reach, 12) == 3, "a 4 ft putt: shift %d, want 3", putShift(reach, 12));
    for (int32_t d = 5; d < reach; d += 7)
        CHECK(!putShift(reach, d) || (reach >> putShift(reach, d)) >= d + d / 4, "a %d dm putt runs off the shrunk bar", d);
}

static void testHazards() {
    Hole h;
    flat(h);
    rectangle(h,-600,1200,600,2400,course::WATER);
    Wind calm = {0, 0};
    Ball b; place(b,0,1800); b.mode=FLY; b.z=Q; b.vz=-3*Q;
    step(b,h,calm);
    CHECK(b.mode == SPLASH, "landing in polygon water: mode %u", b.mode);
    int32_t dx, dy;
    dropPoint(h, dmX(b), dmY(b), 0, 0, dx, dy);
    uint8_t t = course::terrain(h, dx, dy);
    CHECK(t != course::WATER && t != course::OUTSIDE, "the drop is %s", course::TERRAIN_NAME[t]);
    CHECK(dy < dmY(b), "the drop goes back toward the tee");
    // a tree stops a low ball
    flat(h); h.nt=1; h.trees[0]={0,300,120,50};
    place(b,0,200);
    b.mode = FLY; b.vz = 0; b.z = 30 * Q;
    b.vx=0; b.vy=12*Q;
    bool hit = false;
    for (int i = 0; i < 2000 && moving(b); i++) if (step(b, h, calm) & EV_TREE) hit = true;
    CHECK(hit, "a low ball should clip the source tree canopy");
}

// The AI plays a hole on its own. Returns the strokes (penalties included).
static int playHole(const Hole &h, uint8_t skill, bool shaky, uint32_t seed, int *sims = nullptr) {
    int32_t x = 0, y = 0;
    uint8_t lie = course::TEE;
    Wind w = wind(h);
    int strokes = 0;
    while (strokes < 12) {
        Plan p = plan(h, x, y, lie, skill, 90);
        int16_t power = p.power, err = 0;
        if (shaky) scatter(p, skill, seed + strokes * 77, cupDist(h, x, y), power, err);
        Ball b;
        place(b, x, y);
        if(lie==course::GREEN) putt(b,h,power,1,seed+strokes*77);
        else launch(b, p.club, p.aim, power, err, lie);
        int ticks=0;
        while (moving(b) && ticks++<3000) step(b, h, w);
        CHECK(!moving(b), "shot failed to settle within 50 seconds of game time");
        if (moving(b)) return 12;
        strokes++;
        if (b.mode == HOLED) return strokes;
        if (b.mode == SPLASH || b.mode == OUT) {
            strokes++;
            int32_t nx, ny;
            dropPoint(h, dmX(b), dmY(b), x, y, nx, ny);
            x = nx; y = ny;
        } else {
            x = dmX(b); y = dmY(b);
        }
        lie = course::terrain(h, x, y);
    }
    (void)sims;
    return strokes;
}

static void testRounds() {
    for (uint8_t venue=0;venue<Settings::VENUES;venue++) {
    course::selected=venue;
    // Every venue gets a full strong-player round. Five representative
    // courses also exercise the complete rival skill range with misses.
    bool range=venue==0 || venue==8 || venue==14 || venue==20 || venue==24;
    for (int pass = 0; pass < 5; pass++) {
        if(pass && !range) break;
        static const uint8_t SK[5] = {250, 245, 205, 165, 110};
        uint8_t skill = SK[pass];
        bool shaky = pass > 0;
        int total = 0, par = 0, worst = 0;
        char card[64], *c = card;
        for (uint8_t i = 0; i < course::HOLES; i++) {
            Hole h;
            course::make(h, i, 3 + pass);
            int s = playHole(h, skill, shaky, 1000 + i);
            if(pass==0) CHECK(s<12,"venue %u hole %u: strong AI reached pickup at %d strokes",venue,i+1,s);
            total += s; par += h.par;
            if (s - h.par > worst) worst = s - h.par;
            c += sprintf(c, "%d", s > 9 ? 9 : s);
        }
        printf("Venue %u AI skill %3d%s: %d (par %d, %+d)  worst hole %+d  %s\n", venue, skill, shaky ? " shaky" : "", total, par,
               total - par, worst, card);
        if (pass == 0) CHECK(total <= par + 6, "venue %u: strong AI shot %+d", venue, total - par);
        if (pass == 2) CHECK(total <= par + 20, "venue %u: club player shot %+d", venue, total - par);
        CHECK(total <= par + 50, "skill %d shot %+d", skill, total - par);
    }
    }
    course::selected=0;
}

// ---------------------------------------------------------------- a model of the human (test_golf.exe human)
// The swing meter as Screens.cpp runs it, pressed by a hand whose timing is
// off by a gaussian number of ticks (sd `sdq` quarter-ticks). `attentive`
// plays the planner's club, aim and power (what reading the preview gives);
// otherwise the default club and aim at full power. Putts: aim at the cup,
// the gold tick's power (+ a little), except on EASY where the preview
// shows the roll (planner).
static uint32_t hr = 1;
static int hPutts;
static bool hTiers = true;
static int32_t hgauss() { int32_t s = 0; for (int i = 0; i < 4; i++) { hr = hr * 1103515245u + 12345u; s += (int32_t)((hr >> 16) & 1023) - 512; } return s; }  // sd ~591
static void humanSwing(uint8_t level, int16_t want, int sdq, int16_t &power, int16_t &err) {
    int16_t back = (int16_t)(METER_SPEED[level] * 5 / 4);
    // the tick the hand presses on: the sweep's tick nearest the intent, off by the noise
    int32_t t = 1, best = 1 << 20;
    for (int32_t k = 1; k * SCAN_STEP[level] <= 32768; k++) {
        int32_t dd = fix::iabs(scanMeter((uint16_t)(k * SCAN_STEP[level]), POWER_MAX) - want);
        if (dd < best) { best = dd; t = k; }
    }
    t += (hgauss() * sdq / 4 + (hgauss() > 0 ? 295 : -295)) / 591;
    if (t < 1) t = 1;
    int32_t m = scanMeter((uint16_t)(t * SCAN_STEP[level]), POWER_MAX);
    if (m < 12) m = 12;     // the game ignores a press below 12: the hand tries again
    power = (int16_t)m;
    // the return steps onto the mark exactly; the hand is off by the noise
    int32_t e = (hgauss() * sdq / 4 + (hgauss() > 0 ? 295 : -295)) / 591 * back;
    if (e < -ERR_MAX) e = -ERR_MAX;
    if (e > ERR_MAX) e = ERR_MAX;
    err = (int16_t)(fix::iabs(e) <= PERFECT_WIN[level] ? 0 : e);
}
static int humanHole(const Hole &h, uint8_t level, bool attentive, int sdq, int *perfects, int *shots) {
    int32_t x = 0, y = 0;
    uint8_t lie = course::TEE;
    Wind w = wind(h);
    int strokes = 0;
    while (strokes < h.par + 5) {
        uint8_t club; uint16_t aim; int16_t want;
        int32_t d = cupDist(h, x, y);
        if (lie == course::GREEN) {
            club = PT; aim = autoAim(h, x, y, PT, lie);
            want = puttTarget(d);
        } else if (attentive) {
            Plan p = plan(h, x, y, lie, 240, 90);
            club = p.club; aim = p.aim; want = p.power;
        } else {
            club = autoClub(h, x, y, lie); aim = autoAim(h, x, y, club, lie);
            want = club == PT ? (int16_t)fix::clamp(POWER_FULL * (d + 4) / clubReach(PT, lie), 12, POWER_MAX) : POWER_FULL;
        }
        // the hand works the meter, whose scale shrinks for putts (golf::putShift)
        uint8_t k = hTiers && club == PT && lie != course::GREEN ? putShift(clubReach(PT, lie), d) : 0;
        want = (int16_t)fix::clamp(want << k, 12, POWER_MAX);
        int16_t power, err;
        humanSwing(level, want, sdq, power, err);
        power = (int16_t)(power >> k);
        if (err == 0) (*perfects)++;
        (*shots)++;
        if (lie == course::GREEN) hPutts++;
        Ball b;
        place(b, x, y);
        if(lie==course::GREEN) putt(b,h,power,level,hr);
        else launch(b, club, aim, power, err, lie);
        while (moving(b)) step(b, h, w);
        strokes++;
        if (b.mode == HOLED) return strokes;
        if (b.mode == SPLASH || b.mode == OUT) {
            strokes++;
            int32_t nx, ny;
            dropPoint(h, dmX(b), dmY(b), x, y, nx, ny);
            x = nx; y = ny;
        } else { x = dmX(b); y = dmY(b); }
        lie = course::terrain(h, x, y);
    }
    return h.par + 5;
}
static void humanReport() {
    // how long a shot takes: ticks in the air, rolling on the fairway / green
    {
        Hole h; flat(h); Wind calm = {0, 0};
        for (uint8_t c = DR; c <= PT; c += 2) {
            Ball b; place(b, 0, 0); launch(b, c, 16384, c == PT ? 500 : POWER_FULL, 0, course::FAIRWAY);
            int air = 0, roll = 0;
            while (moving(b)) { if (b.mode == FLY) air++; else roll++; step(b, h, calm); }
            printf("%s full: %d ticks in the air, %d rolling\n", CLUB[c].name, air, roll);
        }
    }
    // the return lands on the mark from every power; how many of its ticks count as PERFECT
    for (uint8_t level = 0; level < 3; level++) {
        int16_t back = (int16_t)(METER_SPEED[level] * 5 / 4);
        printf("level %d: PERFECT is %d tick(s) of the return\n", level, 1 + 2 * (PERFECT_WIN[level] / back));
    }
    static const uint8_t SKILL[3][2] = {{150, 80}, {205, 130}, {245, 185}};
    for (uint8_t level = 0; level < 3; level++) {
        for (int pol = 0; pol < 4; pol++) {
            bool att = pol & 1; int sdq = pol < 2 ? 4 : 8;      // 1 tick / 2 ticks
            int tot = 0, pf = 0, sh = 0;
            hPutts = 0;
            for (uint8_t r = 0; r < 4; r++)
                for (uint8_t i = 0; i < course::HOLES; i++) {
                    Hole h; course::make(h, i, 11 + r); hr = 77 + r * 1000 + i;
                    tot += humanHole(h, level, att, sdq, &pf, &sh) - h.par;
                }
            printf("level %d %s timing sd %d tick: %+.1f per 18  perfect %d%%  putts %.1f\n", level, att ? "attentive" : "simple   ",
                   sdq / 4, tot / 4.0, pf * 100 / (sh ? sh : 1), hPutts / 4.0);
        }
        for (uint8_t k = 0; k < 2; k++) {
            int tot = 0;
            for (uint8_t r = 0; r < 4; r++)
                for (uint8_t i = 0; i < course::HOLES; i++) {
                    Hole h; course::make(h, i, 11 + r);
                    tot += playHole(h, SKILL[level][k], true, 500 + r * 100 + i) - h.par;
                }
            printf("level %d rival skill %d: %+.1f per 18\n", level, SKILL[level][k], tot / 4.0);
        }
    }
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "card")) verbose = true;
    if (argc > 2) hTiers = false;      // human x: the putter's meter at full scale
    if (argc > 1 && !strcmp(argv[1], "human")) { humanReport(); return 0; }
    bool fixtures=argc>1 && !strcmp(argv[1],"fixtures");
    if(!fixtures) testHoles();
    testGeometry();
    testClubs();
    testFlight();
    testPutts();
    testHazards();
    testMeter();
    if(!fixtures) testRounds();
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("test_golf: all passed\n");
    return 0;
}
