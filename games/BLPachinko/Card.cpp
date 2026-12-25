#pragma GCC optimize("Os")
#include "Card.h"
#include "Pachi.h"
#include "Builtin.h"
#include <CHGame.h>
#include <Fat.h>
#include <SdSpi.h>
#include <string.h>

namespace card {
static fat::Run runs[4];
static uint16_t ids[32];
static uint8_t nr, nc, current, failure = 1;
static bool fail(uint8_t reason) { failure=reason; return false; }
bool ready() { return !failure; }
uint8_t error() { return failure; }
uint8_t count() { return nc; }
uint8_t selected() { return current; }
static uint32_t u32(const uint8_t *p) { return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static uint32_t hash(uint32_t h,const uint8_t *p,uint16_t n) {
    while(n--) h=(h^*p++)*16777619u;
    return h;
}
static bool block(uint16_t sector) {
    gfx_wait();
    return fat::read(runs,nr,sector,gfx_chunkScratch()) || fail(1);
}
bool begin(uint16_t preferred) {
    gfx_wait(); failure=1; nc=0;
    uint8_t *b=gfx_chunkScratch();
    fat::File file;
    if(!sd::init() || fat::mount(b)) return false;
    if(fat::find("PACHINKODAT",file,b)) return fail(3);
    int8_t n=fat::runs(file,runs,4,b);
    if(n<=0) return fail(2);
    nr=(uint8_t)n;
    if(!block(0)) return false;
    if(memcmp(b,"BLPACHI1",8) || b[8]!=1 || b[9] || b[10]<1 || b[10]>32 || b[11]!=3 ||
       u32(b+12)!=1u+b[10]*3u || file.size!=(1u+b[10]*3u)*512u ||
       hash(2166136261u,b,508)!=u32(b+508)) return fail(2);
    nc=b[10];
    memcpy(ids,b+32,nc*2);
    uint8_t chosen=0;
    for(uint8_t i=0;i<nc;i++) {
        if(!ids[i]) return fail(2);
        for(uint8_t j=0;j<i;j++) if(ids[i]==ids[j]) return fail(2);
        if(ids[i]==preferred) chosen=i;
    }
    return select(chosen);
}
bool select(uint8_t index) {
    failure=2;
    if(index>=nc) return false;
    uint32_t h=2166136261u;
    for(uint8_t i=0;i<3;i++) {
        if(!block(1+index*3+i)) return false;
        uint8_t *b=gfx_chunkScratch();
        h=hash(h,b,i==2?508:512);
        if(!i) memcpy(&pachi::machine,b,sizeof pachi::machine);
        else memcpy(i==1?pachi::pinX:pachi::pinY,b,pachi::MAX_PINS*2);
        if(i==2 && h!=u32(b+508)) return fail(2);
    }
    if(pachi::machine.id!=ids[index] || !pachi::validMachine()) return fail(2);
    pachi::buildPins();
    current=index; failure=0;
    return true;
}
void builtin() {
    memset(&pachi::machine,0,sizeof pachi::machine);
    memcpy(&pachi::machine,MACHINE,sizeof MACHINE);
    int16_t y=0;
    for(uint8_t i=0;i<pachi::machine.pins;i++) {
        y+=(int16_t)(NAILS[i]>>9);
        pachi::pinX[i]=NAILS[i]&511; pachi::pinY[i]=y;
    }
    pachi::buildPins();
}
void palette() {
    for(uint8_t i=0;i<3;i++) pal::setFx(2+i,pachi::machine.palette[i]);
}
}
