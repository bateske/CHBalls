// Orthographic SD renderer with top-left to bottom-right component painter order.
#pragma GCC optimize("Os")
#include "Board.h"
#include "Card.h"
#include "Trail.h"
#include "DrawOrder.h"
#include "LauncherSprite.h"
#include <CHGame.h>
#include "src/kit/Neon.h"
namespace board {
using namespace pin;
static BallTrail trails[MAXB];
void clearTrails() { for(uint8_t i=0;i<MAXB;i++) trails[i].clear(); }
void sampleTrails(const Game &g) { for(uint8_t i=0;i<MAXB;i++) trails[i].sample(g.balls[i]); }
static void drawTrails(const Camera &c,const Game &g) {
    if(c.overview)return;
    for(uint8_t b=0;b<MAXB;b++) {
        const BallTrail &t=trails[b];
        if(g.balls[b].state!=t.state || t.count<2)continue;
        t.raster(c.top,[](int x0,int y0,int x1,int y1,uint8_t shade,bool shadow,bool wide) {
            uint8_t col=shadow || shade==0?INK:shade==1?CHROME:VIOLET;
            gfx_line(x0,y0,x1,y1,col);
            if(wide)gfx_line(x0+1,y0,x1+1,y1,col);
        });
    }
}
void topCam(Camera &c) { c.top=0;c.overview=true; }
uint8_t modeColour(uint8_t m) {
    static const uint8_t colours[NMODES]={VIOLET,ORANGE,AQUA,HOT,PEACH,GOLD};
    return colours[m%NMODES];
}
bool screenOf(const Camera &c,int32_t x,int32_t y,int32_t z,int &sx,int &sy) {
    (void)z;
    sx=x*128/W;sy=(H-y)*256/H;
    if(c.overview) { sx/=2;sy/=2; } else sy-=c.top;
    return sx>=-32 && sx<160 && sy>=-32 && sy<160;
}
static void line(const Camera &c,int x0,int y0,int x1,int y1,uint8_t col) {
    int ax,ay,bx,by;
    screenOf(c,x0,y0,0,ax,ay);screenOf(c,x1,y1,0,bx,by);
    gfx_line(ax,ay,bx,by,col);
}
static void lamp(const Camera &c,int x,int y,bool on,uint8_t col) {
    int sx,sy;if(!screenOf(c,x,y,0,sx,sy))return;
    gfx_fillCircle(sx,sy,c.overview?1:2,INK);
    if(on)gfx_fillCircle(sx,sy,1,col);
}
static void rollover(const Camera &c,int x,int y,bool on) {
    int sx,sy;if(!screenOf(c,x,y,0,sx,sy))return;
    gfx_fillCircle(sx,sy,c.overview?1:2,INK);
    if(c.overview)gfx_pixel(sx,sy,on?SURF_LT:SURF);
    else {
        gfx_fillCircle(sx,sy,1,on?SURF_LT:SURF);
        gfx_pixel(sx,sy-1,on?CHROME:VIOLET);
    }
}
static void inserts(const Camera &c,const Game &g,uint32_t frame) {
    for(uint8_t i=0;i<table.features.count;i++) {
        const InsertDef &d=table.features.inserts[i];int x,y;
        if(!screenOf(c,d.x,d.y,0,x,y))continue;
        bool on=insertOn(g,d,i) && (!(d.style&4) || (frame&16));
        uint8_t col=on?d.colour:SURF_DK;
        if(c.overview) { gfx_fillCircle(x,y,1,INK);gfx_pixel(x,y,col);continue; }
        // Recessed lenses, not raised bumpers. Circle, arrow and diamond.
        for(int dy=-3;dy<=3;dy++) {
            int w=(d.style&3)==1 ? (dy<=0?dy+3:1) :
                  (d.style&3)==2 ? 3-fix::iabs(dy) : (fix::iabs(dy)==3?1:fix::iabs(dy)==2?2:3);
            gfx_line(x-w,y+dy,x+w,y+dy,INK);
            if(w>0 && dy>-3 && dy<3)gfx_line(x-w+1,y+dy,x+w-1,y+dy,col);
        }
        gfx_pixel(x-1,y-1,on?CHROME:SURF);
        if(on)gfx_pixel(x+1,y+1,d.colour==SURF_LT?HOT:d.colour);
    }
}
static void spinner(const Camera &c,const Game &g) {
    int x,y;if(!screenOf(c,spinnerX(),machine.spinY,0,x,y))return;
    int half=c.overview?2:4,face=c.overview?1:2;
    int height=fix::iabs(fix::cos16(g.spinAngle))*face/16384;
    // Two small brackets carry a rotating paddle, not a glowing lane barrier.
    gfx_fillRect(x-half,y-2,2*half+1,5,INK);
    gfx_line(x-half,y-2,x-half,y+1,VIOLET);
    gfx_line(x+half,y-2,x+half,y+1,VIOLET);
    gfx_line(x-half+1,y,x+half-1,y,CHROME);
    if(height) {
        gfx_fillRect(x-face,y-height,2*face+1,2*height+1,
                     g.spinAngle&32768?ORANGE:SURF_LT);
        gfx_line(x-face,y-height,x+face,y-height,CHROME);
    }
}
static void flipper(const Camera &c,const Game &g,uint8_t i) {
    const FlipperDef &d=devices.flippers[i];
    int x,y;
    if(screenOf(c,d.x,d.y,0,x,y))card::drawFlipper(i,x,y,g.fl[i].a);
}
void draw(const Camera &c,const Game &g,uint32_t frame) {
    dbg::profStart();
    if(c.overview) { gfx_clear(INK);card::drawStrategy();return; }
    card::drawPlayfield(c.top);
    dbg::prof(0);
    int sx,sy;
    if(screenOf(c,machine.scoopX,machine.scoopY,0,sx,sy))card::drawSprite(7,sx,sy);
    for(uint8_t i=0;i<table.kickers.count;i++) {
        const KickerDef &k=table.kickers.k[i];
        if(screenOf(c,k.x,k.y,0,sx,sy))card::drawSprite(7,sx,sy);
    }
    inserts(c,g,frame);
    drawTrails(c,g);
    enum { TARGET_ITEM,BUMPER_ITEM,LANE_ITEM,SPINNER_ITEM };
    PaintItem items[MAX_TARGETS+MAX_BUMPERS+4+1];uint8_t count=0;
    for(uint8_t i=0;i<machine.nsegs;i++) {
        const Seg &s=machine.segs[i];
        if((s.kind==SLING_L || s.kind==SLING_R) && g.slingFlash[s.kind-SLING_L])
            line(c,s.x0,s.y0,s.x1,s.y1,WHITE);
    }
    dbg::prof(1);
    // Store target IDs, then draw every face of that target together. This
    // bounds the stack even for SD maps with several colliders per target.
    for(uint8_t target=0;target<devices.nTargets;target++) {
        for(uint8_t i=0;i<machine.nsegs;i++) {
            const Seg &s=machine.segs[i];if(targetIndex(s.kind)!=target)continue;
            insertPaintItem(items,count,{int16_t((s.x0+s.x1)/2),int16_t((s.y0+s.y1)/2),TARGET_ITEM,target});break;
        }
    }
    for(uint8_t i=0;i<bumperCount();i++)insertPaintItem(items,count,{bumperX(i),bumperY(i),BUMPER_ITEM,i});
    for(uint8_t i=0;i<devices.nLanes;i++)insertPaintItem(items,count,{laneX(i),machine.lanesY,LANE_ITEM,i});
    if(spinnerX()>=0)insertPaintItem(items,count,{spinnerX(),machine.spinY,SPINNER_ITEM,0});
    for(uint8_t n=0;n<count;n++) {
      const PaintItem &item=items[n];uint8_t i=item.index;
      if(!screenOf(c,item.x,item.y,0,sx,sy))continue;
      if(item.kind==TARGET_ITEM) {
          if(!((g.p.targets>>i)&1))card::drawDrop(i,sx,sy,g.targetFlash);
      } else if(item.kind==BUMPER_ITEM) {
          card::drawSprite(g.bumpFlash[i]?4:3,sx,sy);
      } else if(item.kind==LANE_ITEM)rollover(c,item.x,item.y,(g.p.lanes>>i)&1);
      else spinner(c,g);
    }
    lamp(c,280,70,g.ballSave && (frame&8),WHITE);
    // Fixed base and discrete coil spacing: never scale a spring bitmap.
    int compression=(H-PLUNGER_Y+g.plunger*40/255)*256/H-243;
    const uint8_t *spring=launcherFrames[fix::clamp(compression,0,8)];
    for(int y=0;y<16;y++)for(int x=0;x<7;x++) {
        int n=y*7+x;uint8_t shade=(spring[n/4]>>((n%4)*2))&3;
        if(!shade)continue;
        int sx=120+x,sy=240+y;
        if(c.overview){sx/=2;sy/=2;}else sy-=c.top;
        gfx_pixel(sx,sy,shade==1?INK:shade==2?CHROME:WHITE);
    }
    dbg::prof(2);
}
// Play draws the ball last, keeping contact visible over the bat artwork.
void drawFlippers(const Camera &c,const Game &g) {
    for(uint8_t i=0;i<devices.nFlippers;i++)flipper(c,g,i);
}
void drawBalls(const Camera &c,const Game &g) {
    for(uint8_t i=0;i<MAXB;i++) {
        const Ball &b=g.balls[i];if(b.state==OFF)continue;
        int x,y;screenOf(c,b.x>>8,b.y>>8,0,x,y);
        if(!c.overview && (y<0 || y>127)) {
            // A tiny edge marker locates an off-screen second/third ball.
            if(x<3)x=3;if(x>124)x=124;
            int edge=y<0?1:126;
            gfx_line(x-2,edge+(y<0?2:-2),x,edge,WHITE);
            gfx_line(x+2,edge+(y<0?2:-2),x,edge,WHITE);
            continue;
        }
        card::drawSprite(0,x,y);
    }
    dbg::prof(3);
}
}
