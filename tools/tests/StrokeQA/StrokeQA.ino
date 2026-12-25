// Native renderer checks and microbenchmark; not a device game.
#include <CHGame.h>
#include "config.h"
#include "src/kit/Neon.h"
#include "src/kit/Stroke.h"
#include "src/kit/View.h"
#include <assert.h>
#include <chrono>
#include <stdio.h>
#include <string.h>
#include "Invariants.h"
static void benchmark() {
    FILE *f=fopen(STROKE_QA_LOG,"w");assert(f);
    const int repeats=40000;
    for(int kind=0;kind<6;++kind) {
        auto t=std::chrono::steady_clock::now();
        for(int i=0;i<repeats;++i) {
            if(kind==0)gfx_line(12,20,116,72,WHITE);
            if(kind==1)stroke::line(12,20,116,72,WHITE,stroke::SOLID);
            if(kind==2)stroke::line(12,20,116,72,WHITE,stroke::DOTS);
            if(kind==3)stroke::line(12,20,116,72,WHITE,stroke::DEPTH);
            if(kind==4)gfx_hline(12,64,105,WHITE);
            if(kind==5)stroke::line(12,64,116,64,WHITE,stroke::DOTS);
        }
        auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-t).count();
        fprintf(f,"%d %.1f ns/line\n",kind,(double)ns/repeats);
    }
    fclose(f);
}
void setup() {
    chgame.boot();dbg::begin("STQA 1");gfx_begin(GFX_DIV2,GFX_12BPP);neon::begin();
    check();benchmark();chgame.setFrameRate(30);
}
void loop() {
    dbg::poll();if(!chgame.nextFrame())return;
    gfx_wait();pal::commit();gfx_clear(NIGHT);
    text35(4,3,"EXACT / REGULAR",WHITE);
    for(int i=0;i<4;++i) {
        gfx_line(4,14+i*11,55,34+i*11,CHROME);
        stroke::line(68,14+i*11,119,34+i*11,AQUA,stroke::REGULAR);
    }
    text35(4,82,"DEPTH DENSITY",WHITE);
    for(int x=4;x<124;x+=12)stroke::line(x,91,x+8,126,AQUA,stroke::DEPTH);
    stroke::Dots dots(4*16,70*16);dots.to(120*16,70*16,WHITE);
    gfx_flushAsync();
}
