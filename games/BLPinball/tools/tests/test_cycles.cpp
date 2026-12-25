// Run from the game directory. Only the recorded buttons drive the simulation.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../Pin.cpp"
using namespace pin;

struct Cycle {
    int id, first, three, jackpot, oneLeft, second, event, arg, award, total, saves;
    const char *buttons;
};
#include "cycles.h"

static int id, frame;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL table %d tick %d: %s\n",id,frame,#c); exit(1); } } while(0)

static void replay(const Cycle &c) {
    Game g;
    newGame(g,1,19);
    startBall(g);
    int starts=0, drains=0, saves=0, three=0;
    bool paid=false;
    const char *keys=".LRBP";
    for(const char *p=c.buttons; *p;) {
        const char *k=strchr(keys,*p++);
        CHECK(k && *p>='1' && *p<='9');
        int ticks=0;
        while(*p>='0' && *p<='9') {
            ticks=10*ticks+(*p++-'0');
            CHECK(ticks<=c.second);
        }
        while(ticks--) {
            ++frame;
            bool wasMulti=g.multiball, qualified=(g.p.rules.flags&3)==3, scoop=false;
            uint32_t score=g.p.score;
            tick(g,(uint8_t)(k-keys));
            CHECK(!ballOver(g) && frame<=c.second);
            for(int e=0;e<g.nev;e++) {
                const Ev &ev=g.ev[e];
                if(ev.type==E_SCOOP) scoop=true;
                if(ev.type==E_SAVE) { CHECK(wasMulti); ++saves; }
                if(ev.type==E_DRAIN) {
                    ++drains;
                    CHECK(wasMulti && drains<=2 && ev.arg==3-drains);
                }
                if(frame==c.jackpot && ev.type==c.event && ev.arg==c.arg && ev.pts==c.award) {
                    CHECK(wasMulti && three && g.p.score>=score+c.award);
                    paid=true;
                }
            }
            if(!wasMulti && g.multiball) {
                CHECK(qualified && scoop && g.p.rules.flags==4);
                CHECK(frame==(starts ? c.second : c.first));
                ++starts;
            }
            if(wasMulti && !g.multiball)
                CHECK(frame==c.oneLeft && paid && drains==2);
            int live=ballsInPlay(g)+g.serve+g.ejects;
            CHECK(live==1+2*starts-drains && live<=MAXB);
            CHECK(g.multiball==(live>1) && g.multiball==bool(g.p.rules.flags&4));
            int playing=0;
            for(int j=0;j<MAXB;j++) {
                CHECK(g.still[j]<300);
                if(g.balls[j].state==PLAY && !inLane(g.balls[j])) ++playing;
            }
            if(playing==3 && !three) three=frame;
        }
    }
    CHECK(starts==2 && g.multiball && paid && three==c.three && frame==c.second);
    CHECK(drains==2 && saves==c.saves && g.drains==drains+saves);
    CHECK(g.p.score==uint32_t(c.total));
}

int main() {
    FILE *file=fopen("sdcard/PNSILVER.DAT","rb");
    uint8_t sector[512];
    CHECK(file && fread(sector,512,1,file)==1);
    static_assert(sizeof cycles/sizeof *cycles==19,"Expected 19 tapes");
    CHECK(!memcmp(sector,"BLPIN:",6) && sector[8]==10 && sector[10]==19);
    int i=0,total=0;
    for(const auto &c:cycles) {
        id=c.id; frame=0;
        CHECK(sector[64+i]==id);
        long offset=(16+191*i++)*512L;
        uint8_t routes[512];
        CHECK(!fseek(file,offset,SEEK_SET) && fread(&table,sizeof table,1,file)==1);
        CHECK(!fseek(file,offset+190*512L,SEEK_SET) && fread(routes,512,1,file)==1);
        CHECK(machine.id==id && validateMachine() && validateRules() && validateDevices());
        CHECK(validateFeatures() && validateLayoutExtra() && validateKickers() && loadRefinedRoutes(routes));
        resetLayout();
        replay(c);
        total+=frame;
    }
    fclose(file);
    printf("PASS 19 cycles, 38 multiball starts, 19 jackpots, %d ticks\n",total);
}
