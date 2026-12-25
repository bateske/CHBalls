// Shared host regression suite. Runs real ticks, including complete matches.
#include <stdio.h>
#include "../../src/sports/Sports.h"
using namespace sports;
static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (line %d)\n",msg,__LINE__); ++fails; } } while (0)
static const Pad NONE = {0,0,false,false,false};
static Game make(Kind k) { Game g; start(g,k,170,180,140,77); return g; }
static void goal() {
    Game g = make(SOCCER); g.phase = LIVE; g.owner = -1; g.ball.x = 5960; g.ball.y = 1800; g.ball.z = 100; g.ball.vx = 60;
    tick(g,NONE); CHECK(g.score[0] == 1 && g.phase == CELEBRATE,"goal awards one and celebrates");
    for (int i = 0; i < 30; i++) tick(g,NONE);
    CHECK(g.score[0] == 1,"no duplicate goal during celebration");
    g = make(SOCCER); g.phase = LIVE; g.owner = -1; g.ball.x = 5960; g.ball.y = 400; g.ball.vx = 60;
    tick(g,NONE); CHECK(g.score[0] == 0 && g.ball.vx < 0,"wide shot rebounds, no goal");
}
static void turnovers() {
    // Who has saved, stolen or blocked what: a shot in the keeper's hands is a save, a pass there is a steal.
    for (int shot = 0; shot < 2; shot++) {
        Game g = make(SOCCER); g.phase = LIVE; g.owner = -1; g.last = 1; g.target = -1; g.cooldown = 0; g.shot = shot != 0;
        g.ball.x = g.p[4].x; g.ball.y = g.p[4].y; g.ball.z = 100;
        tick(g,NONE);
        CHECK(g.owner == 4 && g.eventTeam == 1,"the keeper gathers the ball");
        CHECK(g.event == (shot ? SAVE : STEAL),"a save needs a shot");
    }
    int blocks = 0;
    for (int seed = 1; seed <= 40; seed++) {
        Game g; start(g,SOCCER,245,180,140,(uint32_t)seed * 7919u); g.phase = LIVE; g.phaseT = 60; g.cooldown = 0;
        g.p[3].x = 3400; g.p[3].y = 1800; g.p[5].x = 3400; g.p[5].y = 2150;      // my man, marked
        g.owner = -1; g.last = 2; g.target = 3; g.ball.x = 3400; g.ball.y = 1800; g.ball.z = 100;
        tick(g,NONE);
        CHECK(g.event != SAVE,"a pass knocked away is not a save");
        blocks += g.event == BLOCK && g.eventTeam == 1;
    }
    CHECK(blocks > 0,"a marker can knock a pass away");
}
static void diamond() {
    Game g = make(BASEBALL); g.phase = LIVE; g.owner = -1; g.ball.y = 420; g.ball.vy = -40;
    Pad swing = {0,0,true,true,false}; tick(g,swing);
    CHECK(g.inPlay && g.contact > 200,"well timed swing makes strong contact");
    g = make(BASEBALL); g.phase = LIVE; g.owner = -1; g.strikes = 2; g.ball.y = 110; g.ball.vy = -40;
    tick(g,NONE); CHECK(g.outs == 1 && g.strikes == 0,"three strikes records out");
    g = make(BASEBALL); g.phase = LIVE; g.owner = -1; g.inPlay = true; g.bases = 7;
    g.ball.y = 3540; g.ball.vy = 80; g.ball.z = 1200;
    tick(g,NONE); CHECK(g.score[0] == 4 && g.bases == 0 && g.event == HOMER,"grand slam clears bases and scores four");
    g = make(BASEBALL); g.phase = LIVE; g.owner = -1; g.outs = 2; g.strikes = 2; g.ball.y = 110; g.ball.vy = -40;
    tick(g,NONE); CHECK(g.half == 0 && g.outs == 3 && g.phase == CELEBRATE,"the third out is seen before the sides change");
    for (int i = 0; i < 130 && g.phase == CELEBRATE; i++) tick(g,NONE);
    CHECK(g.half == 1 && g.outs == 0 && g.phase == READY,"three outs switches batting team");
    // The last inning: the home side does not bat on once it leads, and a tie plays on.
    for (int lead = -1; lead <= 1; lead++) {
        g = make(BASEBALL); g.inning = 3; g.outs = 2; g.strikes = 2; g.score[0] = 2; g.score[1] = (uint8_t)(2 + lead);
        g.phase = LIVE; g.owner = -1; g.ball.y = 110; g.ball.vy = -40;
        for (int i = 0; i < 130 && g.phase != READY && g.phase != FINAL; i++) tick(g,NONE);
        CHECK((g.phase == FINAL) == (lead > 0),"the rival leading after the top of the third ends it");
    }
    g = make(BASEBALL); g.inning = 3; g.half = 1; resetPlay(g); g.score[0] = g.score[1] = 2; g.phase = LIVE; g.owner = -1; g.inPlay = true;
    g.ball.y = 3540; g.ball.vy = 80; g.ball.z = 1200;
    for (int i = 0; i < 130 && g.phase != READY && g.phase != FINAL; i++) tick(g,NONE);
    CHECK(g.score[1] == 3 && g.phase == FINAL,"a walk-off home run ends the match");
    // A runner nobody throws out stays home instead of starting again from third.
    g = make(BASEBALL); g.phase = LIVE; g.owner = -1; g.inPlay = true; g.runT = 330; g.ball.y = 1200;
    tick(g,NONE); CHECK(g.p[0].x == 3000 && g.p[0].y == 300,"the runner stops at home");
    // The batter and the catcher never stand in the same place.
    g = make(BASEBALL); CHECK(g.p[0].x != g.p[4].x,"catcher clear of the batter");
}
static void matches() {
    for (int kind = 0; kind < 2; kind++) {
        int total = 0, ended = 0, points[2] = {};
        for (int seed = 1; seed <= 24; seed++) {
            Game g; start(g,(Kind)kind,95+(seed%3)*65,60+seed*7,seed*9,seed); g.cpu = true;
            int ticks = 0;
            for (; ticks < 60000 && g.phase != FINAL; ticks++) {
                tick(g,NONE);
                if (g.owner >= g.n*2 || g.owner < -1 || g.selected >= g.n*2) { CHECK(false,"legal owner / selection"); break; }
                if (g.bases > 7 || g.strikes > 2 || g.outs > (g.phase == CELEBRATE ? 3 : 2)) { CHECK(false,"legal baseball counters"); break; }
            }
            total += g.score[0]+g.score[1]; ended += g.phase == FINAL;
            points[0] += g.score[0]; points[1] += g.score[1];
            if (g.phase != FINAL) printf("stalled kind=%d seed=%d phase=%d score=%d:%d clock=%d owner=%d ball=%d,%d,%d inning=%d/%d\n",kind,seed,g.phase,g.score[0],g.score[1],g.clock,g.owner,(int)g.ball.x,(int)g.ball.y,(int)g.ball.z,g.inning,g.half);
            CHECK(g.phase == FINAL,"CPU match reaches result");
        }
        printf("sport %d: %d/24 complete, %d combined points\n",kind,ended,total);
        CHECK(total > 0,"sport has scoring plays");
        CHECK(points[0] > 0 && points[1] > 0,"both teams can score across varied rivals");
    }
}
// Simple human policies, as a pad each tick (UP raises y).
enum Policy { IDLE, MASH_A, RIGHT_A, MASH_B, CHASE, REACT };
static Pad human(int pol, const Game &g, int t) {
    Pad p = NONE;
    bool tap = t % 8 == 0;
    if (pol == MASH_A || pol == RIGHT_A || pol == CHASE) { p.pressA = tap; p.a = t % 8 < 2; }
    if (pol == RIGHT_A) p.dx = 1;
    if (pol == MASH_B) p.b = t % 10 == 0;
    if (pol == CHASE) {     // run at the ball, or at goal with it, and mash A
        int s = g.selected, dx, dy;
        if (g.owner >= 0 && g.owner < g.n) { dx = 1000; dy = 1800 - g.p[s].y; }
        else { dx = g.ball.x - g.p[s].x; dy = g.ball.y - g.p[s].y; }
        p.dx = (int8_t)(dx > 150 ? 1 : dx < -150 ? -1 : 0); p.dy = (int8_t)(dy > 150 ? 1 : dy < -150 ? -1 : 0);
    }
    if (pol == REACT) {     // baseball: swing as the pitch arrives (+-150 mm late or early), pitch at once
        int jitter = (int)((uint32_t)(t * 2654435761u) >> 20) % 300 - 150;
        if (g.half == 0 && g.phase == LIVE && !g.inPlay && !g.swung && g.ball.y < 520 + jitter) p.pressA = p.a = true;
        if (g.half == 1 && g.phase == READY && t % 20 == 0) p.pressA = p.a = true;
    }
    return p;
}
static int wins(Kind k, int pol, int skill, int seeds) {
    int w = 0;
    for (int seed = 1; seed <= seeds; seed++) {
        Game g; start(g,k,(uint8_t)skill,200,120,(uint32_t)seed*7919u);
        for (int t = 0; t < 80000 && g.phase != FINAL; t++) tick(g,human(pol,g,t));
        w += g.score[0] > g.score[1];
    }
    return w;
}
// Design pass: simple play loses at CLUB (165) and PRO (245); a newcomer's
// play beats EASY (80) and loses to PRO. Both sports.
static void policies() {
    static const char *const names[] = {"idle","mash A","right+A","mash B","chase","react"};
    for (int k = 0; k < 2; k++) {
        int newcomer = k == BASEBALL ? REACT : CHASE;
        for (int pol = IDLE; pol <= MASH_B; pol++) for (int s = 165; s <= 245; s += 80) {
            int w = wins((Kind)k,pol,s,12);
            if (w > 2) printf("kind %d: %s won %d/12 at skill %d\n",k,names[pol],w,s);
            CHECK(w <= 2,"simple play loses at CLUB and PRO");
        }
        int easy = wins((Kind)k,newcomer,80,200), pro = wins((Kind)k,newcomer,245,200);
        printf("sport %d: %s wins %d/200 vs EASY, %d/200 vs PRO\n",k,names[newcomer],easy,pro);
        CHECK(easy >= 100,"a newcomer's play beats EASY");
        CHECK(pro <= 50,"PRO beats a newcomer's play");
    }
}
int main(int argc, char **argv) {
    if (argc > 1 && (argv[1][0] == 't' || argv[1][0] == 'b')) {
        Game g = make(argv[1][0] == 'b' ? BASEBALL : SOCCER); g.cpu = true;
        for (int i = 0; i < 7000; i++) { tick(g,NONE); if (g.event) printf("%d ev=%s team=%d own=%d last=%d pos=%d b=%d,%d,%d score=%d:%d\n",i,eventName(g.event),g.eventTeam,g.owner,g.last,g.possession,(int)g.ball.x,(int)g.ball.y,(int)g.ball.z,g.score[0],g.score[1]); }
        return 0;
    }
    goal(); turnovers(); diamond(); matches(); policies(); printf("%d failures\n",fails); return fails ? 1 : 0;
}
