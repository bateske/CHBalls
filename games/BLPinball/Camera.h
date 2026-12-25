// Camera choice is independent of graphics so multiball focus is host-tested.
#pragma once
#include "Pin.h"

namespace board {
struct Camera { int16_t top; bool overview; };
inline int8_t focusBall(const pin::Game &g) {
    int8_t chosen=-1;
    uint8_t priority=4;
    int32_t lowest=0x7fffffff;
    for(uint8_t i=0;i<pin::MAXB;i++) {
        const pin::Ball &b=g.balls[i];
        if(b.state==pin::OFF) continue;
        // A ball in the launcher or safely on a raised route must not steal
        // attention from a live playfield ball approaching the flippers.
        uint8_t rank=b.state==pin::PLAY ?
            (b.x>556*256 && b.y<840*256 ? 2 : 0) :
            b.state==pin::ON_RAMP ? 1 : 3;
        if(rank<priority || (rank==priority && b.y<lowest)) {
            chosen=i; priority=rank; lowest=b.y;
        }
    }
    return chosen;
}
// Bottom of the lowest resting paddle, in unscrolled SD pixels. Alternate
// layouts get the same framing, including tables with raised flipper pivots.
inline int paddleBottom() {
    int lowest=pin::H;
    for(uint8_t i=0;i<pin::devices.nFlippers;i++) {
        const pin::FlipperDef &f=pin::devices.flippers[i];
        int tip=f.y+fix::sin16(f.rest)*f.length/16384;
        if(tip<lowest)lowest=tip;
        if(f.y<lowest)lowest=f.y;
    }
    return (pin::H-lowest)*256/pin::H;
}
inline int paddleLimit() { return fix::clamp(paddleBottom()+8-127,0,128); }
// Aim at the top third, leaving room to read the shots below. Only a lone
// draining ball can pull the view slightly below the normal paddle floor.
inline void track(Camera &c,const pin::Game &g) {
    c.overview=false;
    int8_t focus=focusBall(g);
    if(focus<0) return;
    const pin::Ball &b=g.balls[focus];
    int live=0;
    for(uint8_t i=0;i<pin::MAXB;i++)if(g.balls[i].state!=pin::OFF)++live;
    if(live==1 && !g.multiball && pin::inLane(b)) {
        // Show the entire fixed spring foot throughout pull/release. Moving
        // the camera with the plunger would hide the compression itself.
        c.top=128;
        return;
    }
    int y=(pin::H-(b.y>>8))*256/pin::H;
    int screen=y-c.top;
    int delta=screen<36 ? screen-36 : screen>44 ? screen-44 : 0;
    if(delta) c.top+=(delta>0 ? delta+2 : delta-2)/3;
    if(y-c.top<12) c.top=y-12;
    if(y-c.top>60) c.top=y-60;
    int limit=paddleLimit();
    if(live==1 && !g.multiball && !g.serve && !g.ejects &&
       b.state==pin::PLAY && b.x<556*256)
        limit+=fix::clamp(y-(limit+124),0,12);
    c.top=(int16_t)fix::clamp(c.top,0,fix::clamp(limit,0,128));
}
}
