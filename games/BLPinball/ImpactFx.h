// World-anchored impact waves, independent of particles and SD sprite layers.
#pragma once
#include "Board.h"
namespace impactfx {
struct Effect { uint8_t age,index,kind; }; // kind: 0 round, 1/2 line normal
struct State {
    Effect effects[6] = {};
    void clear() { for(auto &e:effects)e.age=0; }
    void update() { for(auto &e:effects)if(e.age && ++e.age>20)e.age=0; }
    void hit(const pin::Ev &event) {
        uint8_t kind=0,index=event.arg;
        if(event.type!=pin::E_BUMPER) {
            if(event.type!=pin::E_SLING && event.type!=pin::E_TARGET)return;
            int32_t best=0x7fffffff;index=255;
            for(uint8_t i=0;i<pin::machine.nsegs;i++) {
                const pin::Seg &s=pin::machine.segs[i];
                if(event.type==pin::E_SLING ? s.kind!=pin::SLING_L+event.arg : pin::targetIndex(s.kind)!=event.arg)continue;
                int32_t dx=event.x-(s.x0+s.x1)/2,dy=event.y-(s.y0+s.y1)/2;
                int32_t dist=dx*dx+dy*dy;
                if(dist<best) { best=dist;index=i;
                    kind=((s.x1-s.x0)*dy-(s.y1-s.y0)*dx>=0)?1:2; }
            }
            if(index==255)return;
        }
        Effect *slot=&effects[0];
        for(auto &e:effects) {
            if(!e.age || (e.kind==kind && e.index==index)) {slot=&e;break;}
            if(e.age>slot->age)slot=&e;
        }
        *slot={1,index,kind};
    }
    void draw(const board::Camera &camera,uint32_t frame) const {
        if(camera.overview)return;
        for(const auto &e:effects)if(e.age) {
            int x,y;
            uint8_t colour=(frame&1)?SURF_LT:WHITE;
            if(!e.kind) {
                board::screenOf(camera,pin::bumperX(e.index),pin::bumperY(e.index),0,x,y);
                int r=pin::machine.bumpR*128/pin::W+2+e.age/4;
                gfx_circle(x,y,r,colour);
            } else {
                const pin::Seg &s=pin::machine.segs[e.index];int tx,ty;
                board::screenOf(camera,s.x0,s.y0,0,x,y);
                board::screenOf(camera,s.x1,s.y1,0,tx,ty);
                int dx=tx-x,dy=ty-y,len=fix::hypot(dx,dy);if(!len)continue;
                int sign=e.kind==1?1:-1,travel=2+e.age/4;
                // World Y is reversed on the LCD. Move toward the incoming ball.
                int nx=sign*dy,ny=-sign*dx;
                int ox=nx*travel/len,oy=ny*travel/len;
                gfx_line(x+ox,y+oy,tx+ox,ty+oy,colour);
            }
        }
    }
};
static_assert(sizeof(State)==18,"Keep impact waves within the fixed RAM budget");
}
