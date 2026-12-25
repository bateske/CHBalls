// Validation shared by firmware and the graphics-free physics tests.
#pragma GCC optimize("Os")
#include "Pin.h"
#include <stddef.h>
#include <string.h>
namespace pin {
namespace {
struct ByteRange { uint8_t offset, count, low, span; };
struct WordRange { uint8_t offset, count; int16_t low; uint16_t span; };
#define BYTE_RANGE(field,lo,hi) {offsetof(Machine,field),sizeof(((Machine*)0)->field),lo,hi-lo}
#define WORD_RANGE(field,lo,hi) {offsetof(Machine,field),sizeof(((Machine*)0)->field)/2,lo,hi-lo}
// Each run covers adjacent fields of one type. Keeping the bounds in data
// avoids repeating a branch sequence for every configurable coordinate.
const ByteRange bytes[] = {
    BYTE_RANGE(id,1,128), BYTE_RANGE(nsegs,1,MAX_SEGS),
    BYTE_RANGE(modeGoal,1,99), BYTE_RANGE(modeOrder,0,5),
    BYTE_RANGE(scorePercent,25,200), BYTE_RANGE(aiAim,25,85),
};
const WordRange words[] = {
    WORD_RANGE(palette,0,4095), WORD_RANGE(gravity,60,160),
    WORD_RANGE(saveTicks,0,3600), WORD_RANGE(modeTicks,300,7200),
    WORD_RANGE(bumpX,45,555), WORD_RANGE(bumpY,400,1100),
    WORD_RANGE(bumpR,15,45), WORD_RANGE(scoopX,40,520),
    {offsetof(Machine,scoopY),3,400,600}, WORD_RANGE(loopX,35,120),
    {offsetof(Machine,rampX0),2,20,500},
    {offsetof(Machine,rampY0),2,400,600},
    WORD_RANGE(laneCX,30,530), {offsetof(Machine,lanesY),3,800,320},
};
const WordRange flipWords[]={{0,1,40,480},{2,1,80,870},{4,1,-8192,8192},{6,1,0,8192}};
const WordRange kickWords[]={{0,1,20,520},{2,1,80,270},{4,1,-4000,8000},{6,1,1000,7000}};
const WordRange routeWords[]={{0,2,20,520},{4,2,100,1000},{8,2,-12000,24000}};
bool validWords(const void *object,const WordRange *ranges,uint8_t count) {
    // Callers are naturally aligned records; all range offsets are even and
    // address signed words or their corresponding unsigned type.
    static_assert(alignof(Machine)>=2 && alignof(FlipperDef)>=2 &&
        alignof(RouteDef)>=2 && alignof(KickbackDef)>=2,"word range alignment");
    const uint8_t *data=(const uint8_t*)object;
    for(uint8_t j=0;j<count;j++) {
        const WordRange &r=ranges[j];
        for(uint8_t i=0;i<r.count;i++) {
            int16_t value=*(const int16_t*)(data+r.offset+2*i);
            if((uint16_t)(value-r.low)>r.span) return false;
        }
    }
    return true;
}
#undef BYTE_RANGE
#undef WORD_RANGE
bool point(int16_t x,int16_t y,int16_t lowY,int16_t highY) {
    return (uint16_t)x<=W && (uint16_t)(y-lowY)<=highY-lowY;
}
bool pathValid(const P3 *path,int16_t x0,int16_t x1,int16_t y0,int16_t y1) {
    for(uint8_t i=0;i<NRAMP;i++) {
        const P3 &p=path[i];
        if(!point(p.x,p.y,0,H) || (uint16_t)p.z>200 ||
           (i && p.x==path[i-1].x && p.y==path[i-1].y && p.z==path[i-1].z)) return false;
    }
    return !path[0].z && !path[NRAMP-1].z && path[0].x>=x0 && path[0].x<=x1 &&
        path[0].y>=y0 && path[0].y<=y1;
}
}
void defaultDevices() {
    static const FlipperDef flippers[2] = {
        {175,170,-5100,5460,90,0,1,0}, {385,170,-5100,5460,90,1,2,0}};
    static const KickbackDef kickbacks[2] = {
        {25,235,400,4200}, {535,235,-400,4200}};
    memset(&devices,0,sizeof devices);
    devices.nFlippers=2; devices.nTargets=3; devices.nBanks=devices.nRoutes=1;
    devices.nLanes=3; devices.bankMask[0]=7; devices.extraLaneX=420;
    memcpy(devices.flippers,flippers,sizeof flippers);
    memcpy(devices.kickbacks,kickbacks,sizeof kickbacks);
}
bool validateKickers() {
    const Kickers &k=table.kickers;
    if(!k.magic) {
        const uint8_t *b=(const uint8_t*)&k;
        for(uint8_t i=0;i<sizeof k;i++) if(b[i]) return false;
        return true;
    }
    if(k.magic!=0x4B || k.count>MAX_KICKERS || k.reserved[0] || k.reserved[1]) return false;
    for(uint8_t i=0;i<MAX_KICKERS;i++) {
        const KickerDef &d=k.k[i];
        if(i>=k.count) { if(d.x||d.y||d.vx||d.vy||d.hold||d.reserved) return false; continue; }
        if((uint16_t)(d.x-20)>520 || (uint16_t)(d.y-100)>1000 || (uint16_t)(d.vx+8000)>16000 ||
           (uint16_t)(d.vy+8000)>16000 || (!d.vx && !d.vy) || d.hold<10 || d.reserved) return false;
    }
    return true;
}
bool validateDevices() {
    const DeviceSet &d=devices;
    if(d.nFlippers<2 || d.nFlippers>MAX_FLIPPERS || !d.nTargets || d.nTargets>MAX_TARGETS ||
       d.nBanks>2 || (!d.nRoutes && table.layout.magic!=0xB8) || d.nRoutes>MAX_ROUTES || d.rulesMode>1 ||
       d.nLanes<3 || d.nLanes>4) return false;
    uint8_t targets=(1u<<d.nTargets)-1, used=0;
    for(uint8_t i=0;i<d.nBanks;i++) {
        uint8_t mask=d.bankMask[i];
        if(!mask || (mask&~targets) || (mask&used)) return false;
        used|=mask;
    }
    for(uint8_t i=0;i<d.nFlippers;i++) {
        const FlipperDef &f=d.flippers[i];
        if(!validWords(&f,flipWords,4) || (uint8_t)(f.length-50)>60 || f.rest>=f.up ||
           f.mirror>1 || (f.key!=K_LEFT && f.key!=K_RIGHT) || f.reserved ||
           (i<2 && (f.mirror!=i || f.key!=(1u<<i)))) return false;
    }
    for(uint8_t i=1;i<d.nRoutes;i++) {
        const RouteDef &r=d.routes[i-1];
        if(!validWords(&r,routeWords,3) || r.x1-r.x0<40 || r.y1-r.y0<40 || (!r.exitVx && !r.exitVy) ||
           !pathValid(r.path,r.x0,r.x1,r.y0,r.y1)) return false;
    }
    for(uint8_t i=0;i<2;i++) {
        const KickbackDef &k=d.kickbacks[i];
        if(!validWords(&k,kickWords,4)) return false;
    }
    if(d.nLanes==4 && (d.extraLaneX<=machine.laneCX[2] || d.extraLaneX>530)) return false;
    for(uint8_t i=0;i<machine.nsegs;i++) {
        uint8_t t=targetIndex(machine.segs[i].kind);
        if(t!=255 && t>=d.nTargets) return false;
    }
    return true;
}
bool validateLayoutExtra() {
    const LayoutExtra &e=table.layout;
    if(!e.magic) {
        const uint8_t *p=(const uint8_t*)&e;
        for(unsigned i=0;i<sizeof e;i++)if(p[i])return false;
        return true;
    }
    if(e.magic!=0xB8 || e.bumperCount>MAX_BUMPERS || e.reserved || (e.autoLaunchPower && e.autoLaunchPower<4))return false;
    for(uint8_t i=0;i<2;i++) {
        if(i+3<e.bumperCount) {
            if(e.extraX[i]<45 || e.extraX[i]>555 || e.extraY[i]<400 || e.extraY[i]>1100)return false;
        } else if(e.extraX[i] || e.extraY[i])return false;
    }
    return true;
}
bool validateMachine() {
    const Machine &m=machine;
    const uint8_t *data=(const uint8_t*)&m;
    if(!m.name[0] || m.name[15]) return false;
    for(const ByteRange &r:bytes) for(uint8_t i=0;i<r.count;i++)
        if((uint8_t)(data[r.offset+i]-r.low)>r.span) return false;
    if(!validWords(&m,words,sizeof words/sizeof *words)) return false;
    uint8_t modes=0;
    for(uint8_t i=0;i<6;i++) modes|=1u<<m.modeOrder[i];
    if(modes!=63) return false;
    for(uint8_t i=1;i<3;i++) if(m.laneCX[i]<=m.laneCX[i-1]) return false;
    if(m.spinY>m.loopY || m.rampX1-m.rampX0<40 || m.rampY1-m.rampY0<40 ||
       m.lanesY0>=m.lanesY || m.lanesY>=m.lanesY1) return false;
    for(uint8_t i=0;i<m.nsegs;i++) {
        const Seg &s=m.segs[i];
        if(!point(s.x0,s.y0,-60,H) || !point(s.x1,s.y1,-60,H) ||
           s.kind>=TARGET3+5 || (s.x0==s.x1 && s.y0==s.y1)) return false;
    }
    if(!pathValid(m.ramp,m.rampX0,m.rampX1,m.rampY0,m.rampY1)) return false;
    for(uint8_t i=0;i<NARCH;i++) if(!point(m.arch[i][0],m.arch[i][1],880,H)) return false;
    return true;
}
}

namespace pin {
bool validateFeatures() {
    const Features &f=table.features;
    if(!f.magic) { const uint8_t *p=(const uint8_t*)&f;for(unsigned i=0;i<sizeof f;i++)if(p[i])return false;return true; }
    if(f.magic!=76 || f.count>MAX_INSERTS || f.spinnerX < -1 || f.spinnerX>600)return false;
    for(uint8_t i=0;i<f.count;i++) {
        const InsertDef &d=f.inserts[i];
        if(d.x<15 || d.x>550 || d.y<80 || d.y>1140 || d.control>I_MODE ||
           (d.style&~7) || (d.style&3)>2 || d.colour<2 || d.colour>13)return false;
        if(d.control<=I_TARGETS && !d.arg)return false;
        if(d.control>=I_COUNTER0 && d.control<=I_COUNTER3 && !d.arg)return false;
    }
    const uint8_t *p=(const uint8_t*)(f.inserts+f.count),*end=(const uint8_t*)(&f+1);
    while(p<end)if(*p++)return false;
    return true;
}
bool insertOn(const Game &g,const InsertDef &d,uint8_t index) {
    if(g.tilted)return false;
    const Player &p=g.p;
    switch(d.control) {
    case I_FLAGS:return (p.rules.flags&d.arg)==d.arg;
    case I_LANES:return (p.lanes&d.arg)==d.arg;
    case I_TARGETS:return (p.targets&d.arg)==d.arg;
    case I_MULTIBALL:return g.multiball;
    case I_BONUS:return p.bonusX>=d.arg;
    case I_ROLLOVER:return p.inserts&(1u<<index);
    case I_LOCKS:return p.locks>=d.arg;
    case I_MODE:return p.modeLit;
    default:return p.rules.counters[d.control-I_COUNTER0]>=d.arg;
    }
}
}
