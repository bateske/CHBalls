// Directed unit fixtures only. No pack is loaded and no table is played.
// Compile this TU plus Rules.cpp, Machine.cpp and src/kit/Fix.cpp with CHTEST.
// PIN_SOURCE may select the frozen Pin.cpp to prove the regressions fail there.
#include <cstdio>
#include <cstring>
#include <initializer_list>
#ifndef PIN_SOURCE
#define PIN_SOURCE "../../Pin.cpp"
#endif
#include PIN_SOURCE
using namespace pin;
static int failures,checks;
#define CHECK(c) do { ++checks; if(!(c)){++failures;std::printf("FAIL line %d: %s\n",__LINE__,#c);} } while(0)
static void bare(Game &g) {
    std::memset(&table,0,sizeof table);std::memset(&g,0,sizeof g);
    devices.rulesMode=1;devices.nLanes=3;
    table.layout.magic=0xB8;table.layout.bumperCount=0;
    machine.scorePercent=100;machine.bumpX[0]=300;machine.bumpY[0]=800;machine.bumpR=20;
    g.mode=NO_MODE;g.p.bonusX=1;g.p.ball=1;
    loadRefinedRoutes(nullptr);resetLayout();
}
static int events(const Game &g,int event){int n=0;for(int i=0;i<g.nev;i++)n+=g.ev[i].type==event;return n;}
static Ball bumperBall(int vx){Ball b={};b.state=PLAY;b.x=334*256;b.y=800*256;b.vx=vx;return b;}
static Ball slingBall(){Ball b={};b.state=PLAY;b.x=200*256;b.y=614*256;b.vy=-1000;return b;}
static void dragTest(){
    Game g;bare(g);
    g.balls[0].state=g.balls[1].state=PLAY;
    g.balls[0].x=100*256;g.balls[1].x=500*256;
    g.balls[0].y=400*256;g.balls[1].y=800*256;
    g.balls[0].vx=384;g.balls[1].vx=-384;
    for(int i=0;i<300;i++)tick(g,0);
    CHECK(g.balls[0].vx==-g.balls[1].vx);
    CHECK(g.balls[0].vx>200 && g.balls[0].vx<220); // 384*(511/512)^300, within Q8 rounding.
    std::printf("drag +/-%d Q8 after300 ticks: %d,%d\n",384,g.balls[0].vx,g.balls[1].vx);
}
static void bumperTest(){
    Game g;bare(g);Ball b=bumperBall(-1000);
    hitBumper(g,b,0);CHECK(b.vx==3800);CHECK(events(g,E_BUMPER)==1);
    bare(g);b=bumperBall(256);hitBumper(g,b,0);
    CHECK(b.vx==256);CHECK(events(g,E_BUMPER)==0);
    bare(g);b=bumperBall(-1000);g.tilted=true;hitBumper(g,b,0);
    CHECK(b.vx>0 && b.vx<500);CHECK(events(g,E_BUMPER)==0);
    bare(g);b=bumperBall(-1000);g.bumpFlash[0]=10;hitBumper(g,b,0);
    CHECK(b.vx>0 && b.vx<500);CHECK(events(g,E_BUMPER)==0);
    b=bumperBall(-1000);g.bumpFlash[0]=3;hitBumper(g,b,0);
    CHECK(b.vx==3800);CHECK(events(g,E_BUMPER)==1);
    bare(g);b=bumperBall(-14000);hitBumper(g,b,0);CHECK(b.vx==4210); // preserve faster passive rebounds.
}
static void slingTest(){
    Game g;bare(g);machine.nsegs=1;machine.segs[0]={100,600,300,600,SLING_L};
    Ball b=slingBall();hitSeg(g,b,0,false);
    const int32_t powered=b.vy;CHECK(powered>4500);CHECK(events(g,E_SLING)==1);
    b=slingBall();hitSeg(g,b,0,false);
    CHECK(b.vy>0 && b.vy<1000);CHECK(events(g,E_SLING)==1);
    g.slingFlash[0]=0;g.tilted=true;b=slingBall();hitSeg(g,b,0,false);
    CHECK(b.vy>0 && b.vy<1000);CHECK(events(g,E_SLING)==1);
    g.tilted=false;b=slingBall();hitSeg(g,b,0,false);
    CHECK(b.vy==powered);CHECK(events(g,E_SLING)==2);
}
static void rampTest(){
    Game g;bare(g);machine.gravity=100;devices.nRoutes=1;
    machine.ramp[0]={300,500,0};machine.ramp[1]={300,510,100};
    for(int i=2;i<NRAMP;i++)machine.ramp[i]={300,(int16_t)(510+20*i),0};
    resetLayout();buildBands();Ball b={};b.state=ON_RAMP;b.s=rampCrest[0]-100;b.vx=200;
    const int32_t before=b.s;stepRamp(g,b);
    CHECK(b.state==ON_RAMP);CHECK(!b.t);CHECK(events(g,E_RAMP)==0);
    CHECK(b.s==before);CHECK(b.vx==-200); // no fabricated climb, energy, or 1/256-mm crawl.
    b={};b.state=ON_RAMP;b.s=rampCrest[0]-100;b.vx=6000;
    stepRamp(g,b);CHECK(b.t==1);CHECK(events(g,E_RAMP)==1);CHECK(b.vx>0);
    stepRamp(g,b);CHECK(events(g,E_RAMP)==1);
    int32_t x,y,z;rampPoint(rampCrest[0],x,y,z,0);
    CHECK(x==300 && y==510 && z==100); // exact endpoint; no division by len+1 gap.
    // Last-step descent to the mouth pays back gravity, and never awards a ramp.
    g.nev=0;b={};b.state=ON_RAMP;b.s=100;b.vx=-200;stepRamp(g,b);
    CHECK(b.state==PLAY);CHECK(b.vy<0);CHECK(events(g,E_RAMP)==0);
    CHECK(fix::hypot(b.vx,b.vy)>200);
    // Every authored endpoint is continuous, not short by len/(len+1).
    int32_t at=0;
    for(int i=1;i<NRAMP;i++) {
        at+=rampSegLen[0][i-1]*256;rampPoint(at,x,y,z,0);
        CHECK(x==machine.ramp[i].x && y==machine.ramp[i].y && z==machine.ramp[i].z);
    }
    // Small local peak crossed backwards: same energy requirement both ways.
    machine.ramp[0]={300,500,0};machine.ramp[1]={300,510,100};
    for(int i=2;i<NRAMP;i++)machine.ramp[i]={300,(int16_t)(510+20*i),0};
    resetLayout();buildBands();g.nev=0;b={};b.state=ON_RAMP;b.s=rampCrest[0]+100;b.vx=-200;
    const int32_t reverseStart=b.s;stepRamp(g,b);
    CHECK(b.s==reverseStart);CHECK(b.vx==200);CHECK(events(g,E_RAMP)==0);
    std::printf("ramp insufficient-energy reversal=%d Q8, valid crest award once; endpoint=(%d,%d,%d)\n",-200,x,y,z);
}
static void routeSearchTest(){
    Game g;bare(g);machine.gravity=100;devices.nRoutes=1;
    machine.ramp[0]={300,500,0};machine.ramp[1]={300,600,0};
    machine.ramp[2]={301,599,0};machine.ramp[3]={302,600,0};
    for(int i=4;i<NRAMP;i++)machine.ramp[i]={302,(int16_t)(600+20*i),0};
    resetLayout();buildBands();Ball &b=g.balls[0];b.state=ON_RAMP;
    b.s=(rampSegLen[0][0]+rampSegLen[0][1])*256;b.vx=128;
    const int32_t valley=b.s;
    // Both uphill half-mm steps require more energy than this ball has.
    for(int i=0;i<6;i++)stepRamp(g,b);
    CHECK(b.s==valley);CHECK(b.vx==128);
    for(int i=0;i<300;i++)tick(g,0);
    CHECK(b.state==ON_RAMP);CHECK(!b.t);
    tick(g,0);CHECK(b.state==PLAY);CHECK(b.x==300*256 && b.y==500*256 && b.z==0);
    CHECK(!b.vx && !b.vy);CHECK(events(g,E_RAMP_FAIL)==1);CHECK(events(g,E_RAMP)==0);CHECK(!g.p.score);
    // A credited slow route gets its existing exit, without another ramp award.
    b={};b.state=ON_RAMP;b.s=valley;b.vx=128;b.t=1;g.still[0]=0;g.rng=1;
    for(int i=0;i<301;i++)tick(g,0);
    CHECK(b.state==PLAY);CHECK(b.x==302*256 && b.y==780*256 && b.z==0);
    CHECK(b.vy>0);CHECK(events(g,E_RAMP)==0);CHECK(events(g,E_RAMP_FAIL)==0);CHECK(!g.still[0]);
    // Ordinary progress resets an aged counter immediately.
    b={};b.state=ON_RAMP;b.s=20*256;b.vx=3000;g.still[0]=299;
    tick(g,0);CHECK(b.state==ON_RAMP);CHECK(!g.still[0]);
    std::printf("route no-progress recovery after301 ticks: mouth at rest or credited authored exit; no duplicate award\n");
}
int main(){dragTest();bumperTest();slingTest();rampTest();routeSearchTest();std::printf("%d checks, %d failures\n",checks,failures);return failures?1:0;}
