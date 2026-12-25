// Presentation-only, bounded past-position history. No physics or SD state.
#pragma once
#include "Pin.h"
namespace board {
struct BallTrail {
    enum { LENGTH=18 };
    struct Point { int16_t x,y; } points[LENGTH]; // Q4 unscrolled table pixels
    uint8_t count,state,headX,headY;
    void clear() { count=0;state=pin::OFF; }
    void sample(const pin::Ball &b) {
        if(b.state!=pin::PLAY && b.state!=pin::ON_RAMP) { clear();return; }
        // Retain subpixels until rasterization; repeated rounded samples made
        // the old trail bunch up at some speeds and disappear at others.
        int x=b.x*8/pin::W,y=(pin::H*256-b.y)*16/pin::H;
        int hx=(b.x>>8)*128/pin::W,hy=(pin::H-(b.y>>8))*256/pin::H;
        if(x<0 || x>=128*16 || y<0 || y>=256*16 ||
           hx<0 || hx>127 || hy<0 || hy>255) { clear();return; }
        // Continuous ramp entry/exit keeps its trace. Held/off balls clear it;
        // large relocations never draw a bridge across the table.
        if(count && (fix::iabs(x-points[0].x)>24*16 ||
                     fix::iabs(y-points[0].y)>24*16)) count=0;
        state=b.state;
        headX=hx;headY=hy;
        if(count<LENGTH) ++count;
        for(uint8_t i=count-1;i;i--) points[i]=points[i-1];
        points[0]={(int16_t)x,(int16_t)y};
    }
    // A motion blur in line segments, every shadow before any core: the
    // ball's black border smears first, then a short light grey key, then a
    // thin coloured tail; the front ~45% is doubled for width. Length grows
    // with speed squared, so a medium ball has a compact blur and a fast
    // shot the full 42 pixels.
    // Line receives x0, y0, x1, y1, shade (0 neck, 1 mid, 2 dim), shadow, wide.
    template<class Line> void raster(int cameraTop,Line line) const {
        if(count<2)return;
        int speed=fix::hypot(points[0].x-points[1].x,points[0].y-points[1].y);
        // samples spanning speed^2*42/64^2 px, at most ~42 px
        int n=speed*21/128;
        if(n*speed>672)n=(671+speed)/(speed?speed:1);
        n=fix::clamp(n,0,count-1);
        for(uint8_t pass=0;pass<2;pass++)
            for(int i=n;i>0;i--) {
                int down=pass==0;
                // The head is the ball sprite's exact anchor: never detached.
                int x1=i==1?headX:points[i-1].x>>4,y1=(i==1?headY:points[i-1].y>>4)-cameraTop+down;
                line(points[i].x>>4,(points[i].y>>4)-cameraTop+down,x1,y1,
                     (uint8_t)(i==1?0:i*4<=n?1:2),pass==0,i*20<=n*9);
            }
    }
};
}
