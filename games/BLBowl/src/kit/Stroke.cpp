// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
#pragma GCC optimize("Os")
#include "Stroke.h"
#include "Fix.h"
#include "View.h"
#include <CHGame.h>

namespace stroke {
static void swap(int &a, int &b) { int t=a; a=b; b=t; }

void line(int x0, int y0, int x1, int y1, uint8_t colour, uint8_t style) {
    bool steep = fix::iabs(y1-y0) > fix::iabs(x1-x0);
    if (steep) { swap(x0,y0); swap(x1,y1); }
    if (x0>x1) { swap(x0,x1); swap(y0,y1); }
    int dx=x1-x0, dy=fix::iabs(y1-y0), sign=y1<y0 ? -1 : 1;
    int begin=x0<0 ? -x0 : 0, end=x1>127 ? 127-x0 : dx;
    if(begin>end) return;
    // Exact integer runs use a different denominator, not error diffusion.
    int den=dx ? dx : 1, rise=dy;
    if ((style&REGULAR) && dy) { den=(dx+dy/2)/dy; rise=1; }
    uint32_t acc=(uint32_t)begin*rise + den/2;
    int y=y0+sign*(int)(acc/den), error=(int)(acc%den);
    for(int i=begin;i<=end;++i) {
        int px=steep ? y : x0+i, py=steep ? x0+i : y;
        uint8_t mask=style&DOTS ? 0x11 : 0xFF;
        if(style&DEPTH) mask=py<52 ? 0x11 : py<88 ? 0x55 : 0x77;
        if(mask & (1u<<(i&7))) gfx_pixel(px,py,colour);
        error+=rise;
        if(error>=den) { error-=den; y+=sign; }
    }
}

void mark(const view::Cam &cam, const fix::V3 &a, const fix::V3 &b, uint8_t colour, uint8_t style) {
    int32_t x,y,xx,yy,d;
    if(cam.project(a,x,y,d) && cam.project(b,xx,yy,d))
        line((x+8)>>4,(y+8)>>4,(xx+8)>>4,(yy+8)>>4,colour,style);
}

void Dots::to(int32_t sx, int32_t sy, uint8_t colour) {
    int32_t dx=sx-x,dy=sy-y;
    int32_t len=fix::iabs(dx)>fix::iabs(dy) ? fix::iabs(dx) : fix::iabs(dy);
    if(!len) return;
    while(next<=len) {
        gfx_pixel((int)((x+dx*next/len+8)>>4),(int)((y+dy*next/len+8)>>4),colour);
        next+=64;
    }
    next-=len; x=sx; y=sy;
}
}
