// BLGolf: the course in both views (Links.h).
#pragma GCC optimize("Os")
#include "Links.h"
#include "Card.h"
#include <CHGame.h>
#include <string.h>
#include "src/kit/Neon.h"

namespace links {

using fix::V3;
using namespace course;

static const int32_t BALL_R = 19;           // the ball as drawn in 3D: 1.2 dm (Q4 dm), a little big to be seen
static const int32_t PIN_H = 34;            // flagstick, dm (tall, to be seen from the tee)
static const int32_t CUP_DRAW = 2;          // cup as drawn, dm

bool screenOf(const view::Cam &c, int32_t x, int32_t y, int32_t z, int &px, int &py) {
    int32_t sx, sy, d;
    V3 p = {x, y, z};
    if (!c.project(p, sx, sy, d)) return false;
    px = (int)(sx >> 4); py = (int)(sy >> 4);
    return true;
}

// Project a Q16 dm point with sub-decimetre precision (the balls glide).
static bool projQ(const view::Cam &c, int32_t x, int32_t y, int32_t z, int32_t &sx, int32_t &sy, int32_t &dq) {
    V3 d = {(x >> 12) - c.eye.x * 16, (y >> 12) - c.eye.y * 16, (z >> 12) - c.eye.z * 16};
    if (fix::iabs(d.x) > 120000 || fix::iabs(d.y) > 120000 || fix::iabs(d.z) > 120000) return false;
    V3 q = c.rot.apply(d);
    if (c.ortho) {
        sx = c.cx * 16 + (((q.x >> 2) * c.focal) >> 14);
        sy = c.cy * 16 + (((q.y >> 2) * c.focal) >> 14);
        dq = 16000 + q.z;
        return true;
    }
    if (q.z < view::NEAR * 16) return false;
    sx = c.cx * 16 + (q.x * c.focal * 16) / q.z;
    sy = c.cy * 16 + (q.y * c.focal * 16) / q.z;
    dq = q.z;
    return true;
}

// ------------------------------------------------------------------ cameras

void topCam(view::Cam &c, const Hole &h, int32_t x, int32_t y, uint16_t aim, int32_t range) {
    if (range < 120) range = 120;
    c.cx = 64; c.cy = 58;
    V3 centre = {x + ((fix::cos16(aim) * (range / 2)) >> 14), y + ((fix::sin16(aim) * (range / 2)) >> 14), 0};
    centre.z=height(h,centre.x,centre.y);
    c.top(centre, 92 * 65536 / range, aim);
}

void overviewCam(view::Cam &c, const Hole &h) {
    uint16_t a = ang(h.cupY-h.py[0], h.cupX-h.px[0]);
    int32_t L = hyp(h.cupX-h.px[0], h.cupY-h.py[0]),lat=0;
    for(uint8_t i=0;i<h.np;i++) {
        int32_t d=fix::iabs(((h.px[i]-h.px[0])*fix::sin16(a)-(h.py[i]-h.py[0])*fix::cos16(a))>>14);
        if(d>lat)lat=d;
    }
    int32_t w = 2 * (lat + 220), len = L + 2 * h.gr + 260;
    int32_t s = 104 * 65536 / len, s2 = 120 * 65536 / w;
    if (s2 < s) s = s2;
    c.cx = 64; c.cy = 66;
    V3 centre = {(h.cupX+h.px[0])/2, (h.cupY+h.py[0])/2, 0};
    centre.z=height(h,centre.x,centre.y);
    c.top(centre, s, a);
}

static void aboveGround(view::Cam &c,const Hole &h) {
    int32_t lift=height(h,c.eye.x,c.eye.y)+25-c.eye.z;
    if(lift>0){c.eye.z+=lift;c.target.z+=lift;}
}

void behindCam(view::Cam &c, const Hole &h, int32_t x, int32_t y, uint16_t aim, bool putting) {
    int32_t ahead = putting ? 40 : 300;
    V3 t = {x + ((fix::cos16(aim) * ahead) >> 14), y + ((fix::sin16(aim) * ahead) >> 14), 0};
    t.z=height(h,t.x,t.y);
    c.cx = 64; c.cy = 62;
    if (putting) c.orbit(t, aim, 3400, 95, 96);
    else c.orbit(t, aim, 2500, 464, 96);
    aboveGround(c,h);
}

void chaseCam(view::Cam &c, const Hole &h, int32_t x, int32_t y, int32_t z, uint16_t dir, bool putting) {
    if (putting) { behindCam(c, h, x >> 16, y >> 16, dir, true); return; }
    V3 t = {(x >> 16) + ((fix::cos16(dir) * 40) >> 14), (y >> 16) + ((fix::sin16(dir) * 40) >> 14), z >> 16};
    t.z+=height(h,x>>16,y>>16);
    c.cx = 64; c.cy = 62;
    c.orbit(t, dir, 1400, 170, 96);
    aboveGround(c,h);
}

void greenCam(view::Cam &c, const Hole &h, int32_t lx, int32_t ly, uint16_t dir) {
    V3 t = {lx, ly, height(h,lx,ly)+20};
    c.cx = 64; c.cy = 70;
    c.orbit(t, (uint16_t)(dir + 32768), 1300, 340, 96);
    aboveGround(c,h);
}

void flyCam(view::Cam &c, const Hole &h, int t) {
    int32_t s = h.len * fix::clamp(t, 0, 256) / 256, x, y;
    uint16_t dir;
    pathPoint(h, s, 0, x, y, &dir);
    // look toward the green, so the turn at the bend is smooth
    if (h.len - s > 400) dir = ang(h.cupY - y, h.cupX - x);
    V3 tg = {x, y, height(h,x,y)};
    c.cx = 64; c.cy = 60;
    c.orbit(tg, dir, 3600, 900, 96);
    aboveGround(c,h);
}

// ------------------------------------------------------------------ the ground

static int horizon(const view::Cam &c) {
    // Roll-free cameras: the pitch ratio projects infinity directly.
    if(!c.rot.m[1][2])return 0;
    return fix::clamp(c.cy-c.focal*c.rot.m[2][2]/c.rot.m[1][2],0,128);
}

static int sky(const view::Cam &c, uint32_t frame) {
    int hy=horizon(c); card::sky(hy,c.yaw,frame); return hy;
}

struct ScreenPoint { int32_t x,y; };
struct Crossings {
    uint8_t *bits;
    int y0,lo,hi,totalLo,totalHi;
};

// Each edge toggles its crossing pixel, with a half-open Y interval. All
// crossings left of the screen collapse to x=0 and cancel in pairs. Right
// crossings are omitted. Prefix parity then describes the clipped interior.
static void edge(Crossings &r,ScreenPoint a,ScreenPoint b) {
    if(a.y>b.y){ScreenPoint t=a;a=b;b=t;}
    if(a.y==b.y)return;
    int lo=(int)fix::clamp(a.y,r.y0,r.y0+64),hi=(int)fix::clamp(b.y,r.y0,r.y0+64);
    if(lo>=hi)return;
    if(lo<r.lo)r.lo=lo;if(hi>r.hi)r.hi=hi;
    int32_t dx=b.x-a.x,dy=b.y-a.y;
    for(int y=lo;y<hi;y++) {
        // Coordinates are guarded at +/-30000; this product stays within
        // int32 even when an edge runs from well behind the display.
        int32_t x=a.x+(y-a.y)*dx/dy;
        if(x>=128)continue;
        if(x<0)x=0;
        r.bits[(y-r.y0)*16+(x>>3)]^=(uint8_t)(1u<<(x&7));
    }
}

static ScreenPoint projectClipped(const view::Cam &c,const V3 &p) {
    int32_t x=c.ortho ? (p.x*c.focal)>>16 : p.x*c.focal/p.z;
    int32_t y=c.ortho ? (p.y*c.focal)>>16 : p.y*c.focal/p.z;
    return {fix::clamp(c.cx+x,-30000,30000),fix::clamp(c.cy+y,-30000,30000)};
}

static V3 cameraPoint(const view::Cam &c,const V3 &p) {
    return c.rot.apply(V3{p.x-c.eye.x,p.y-c.eye.y,p.z-c.eye.z});
}

// Stream one near-plane Sutherland-Hodgman pass. Keeping the emitted
// polygon closed is essential: merely clipping each original edge loses
// the joining edge on the near plane and fills the wrong side of the view.
__attribute__((noinline)) static void ringCrossings(const view::Cam &c,const Hole &h,uint16_t firstVertex,uint8_t count,Crossings &r,const V3 *points=nullptr) {
    if(count<3)return;
    auto point=[&](uint16_t i) {return cameraPoint(c,points?points[i]:vertex(h,firstVertex+i));};
    V3 a=point(count-1);
    ScreenPoint first={},last={};bool any=false;
    auto emit=[&](const V3 &p) {
        ScreenPoint q=projectClipped(c,p);
        if(q.y<r.totalLo)r.totalLo=q.y;if(q.y>r.totalHi)r.totalHi=q.y;
        if(any)edge(r,last,q);else{first=q;any=true;}
        last=q;
    };
    for(uint8_t i=0;i<count;i++) {
        V3 b=point(i);
        bool ia=c.ortho||a.z>=view::NEAR,ib=c.ortho||b.z>=view::NEAR;
        if(ia!=ib) {
            int32_t t=(view::NEAR-a.z)*4096/(b.z-a.z);
            V3 q={a.x+(b.x-a.x)*t/4096,a.y+(b.y-a.y)*t/4096,view::NEAR};
            emit(q);
        }
        if(ib)emit(b);
        a=b;
    }
    if(any)edge(r,last,first);
}

static void materialSpan(int x,int y,int width,uint8_t material,uint32_t frame) {
    static const uint8_t COLOR[TERRAINS]={SURF_LT,SURF,SURF_DK,PEACH,VIOLET,SURF_DK,SURF_LT,INK};
    if(material==MOWING) {
        // Accepted spans are already screen-clipped. Paint the checker with
        // one masked byte per pair of pixels, preserving the other nibble.
        int end=x+width;x+=(x+y)&1;
        uint8_t *p=gfx_fb+y*64+(x>>1);
        uint8_t mask=y&1?15:240,ink=y&1?SURF_LT<<4:SURF_LT;
        for(;x<end;x+=2,p++)*p=(*p&mask)|ink;
        return;
    }
    if(material&64) {gfx_hline(x,y,width,material&15);return;}
    gfx_hline(x,y,width,COLOR[material]);
    if((material==FAIRWAY || material==GREEN) && width>4) {
        gfx_pixel(x,y,SURF);gfx_pixel(x+width-1,y,SURF_DK);
        if(y&1)gfx_pixel(x+1,y,SURF_DK);
        if(material==FAIRWAY && (y%7)==0) {
            gfx_vline(x-1,y-2,3,SURF);
            gfx_pixel(x+width,y-1,SURF);
        }
    }
    // The sand's single-pixel dark lip is confined to the accepted surface.
    if(material==SAND && width>3) {
        gfx_pixel(x,y,ORANGE);gfx_pixel(x+width-1,y,ORANGE);
        if(y&1)gfx_pixel(x+1,y,ORANGE);
        if((y&7)==3) for(int xx=x+4+((y*3)&15);xx<x+width-3;xx+=19)
            gfx_hline(xx,y,2,ORANGE);
    }
    (void)frame;
}

// The framebuffer is also the water mask, before actors/HUD are painted.
// Highlights keep membership; offscreen/sky samples are open water, not a
// bank. This also prevents a foam border at the loaded map's outer edge.
// The mask keeps one bit a pixel for the 32 rows round the one being drawn:
// four words, between two of open water.
static const uint8_t MASK_ROWS=32,MASK_WORDS=6;

static uint32_t *maskRow(int y) {return (uint32_t *)gfx_chunkScratch()+(y&(MASK_ROWS-1))*MASK_WORDS+1;}

static void readWater(int y) {
    uint32_t *mask=maskRow(y);
    memset(mask-1,255,MASK_WORDS*4);
    if((unsigned)y>=128)return;
    const uint32_t *p=(const uint32_t *)(gfx_fb+y*64);
    static_assert(VIOLET==10 && NIGHT==11 && AQUA==13,"the test below knows their bits");
    for(uint8_t k=0;k<16;k++) {
        // eight pixels at once: 101x or 1101, then their low bits side by side
        uint32_t w=*p++,b1=w>>1,b2=w>>2;
        uint32_t b=w>>3 & ((b1&~b2)|(w&b2&~b1)) & 0x11111111;
        b=(b|b>>3)&0x03030303;b=(b|b>>6)&0x000F000F;
        ((uint8_t *)mask)[k]=(uint8_t)(b|b>>12);
    }
}

// The pixels of a mask word whose four neighbours at rx, ry are water too.
static uint32_t openWater(const uint32_t *row,const uint32_t *up,const uint32_t *down,int rx) {
    return (row[0]<<rx|row[-1]>>1>>(31-rx)) & (row[0]>>rx|row[1]<<1<<(31-rx)) & *up & *down;
}

// The wavelets along 32 pixels, one bit each: a pixel is lit where its wave
// is at the crest, within the crest's length, in a cell the wind stirs. This
// runs for every pixel of water, so it lives in RAM. Crest and length are
// shifted up to the 6 bits of a cell (<<26); wy has the phase (Q8) in it.
RAMFUNC(wavelets) static uint32_t wavelets(int wx,int wy,int dx,int dy,uint32_t crest,uint32_t length,int density,int phase) {
    uint32_t bits=0;
    for(int i=32;i;i--,wx+=dx,wy+=dy) {
        bits>>=1;
        int cu=(wx>>14)*13;
        if((uint32_t)(wy+((cu&31)<<8))<<18>=crest)continue;
        int cv=((wy-phase)>>14)*7;
        if((uint32_t)(wx+((cv&31)<<8))<<18<length && ((cu+cv)&15)<density)bits|=1u<<31;
    }
    return bits;
}

static void water(const view::Cam &c,const Hole &h,uint32_t frame,int lo,int hi) {
    // Inverse-project a local horizontal plane, one affine world step per
    // scanline. Wave positions, length and spacing then follow the camera.
    int altitude=fix::clamp(c.eye.z-height(h,c.target.x,c.target.y),25,16000);
    int phase=(frame>>(h.windMph>7?2:3))&255;
    int ready=lo-8;
    for(int y=lo;y<hi;y++) {
        int sy=y-c.cy;
        int den=-(sy*(c.rot.m[1][2]>>6)+c.focal*(c.rot.m[2][2]>>6));
        if(!c.ortho && den<=0)continue;
        int q=c.ortho?16777216/c.focal:altitude*65536/den; // Q8 dm/pixel
        if(q<1 || q>4096)continue; // distant subpixel wavelets become calm color
        int forward=c.ortho?0:c.focal;
        int wx=c.eye.x*256+(-c.cx*(c.rot.m[0][0]>>6)+sy*(c.rot.m[1][0]>>6)+forward*(c.rot.m[2][0]>>6))*q/256;
        int wy=c.eye.y*256+(-c.cx*(c.rot.m[0][1]>>6)+sy*(c.rot.m[1][1]>>6)+forward*(c.rot.m[2][1]>>6))*q/256+phase*256;
        int dx=(c.rot.m[0][0]>>6)*q/256,dy=(c.rot.m[0][1]>>6)*q/256;
        int rx=fix::clamp((2+((31-phase)&31))*256/q,1,8);
        int ry=c.ortho?rx:fix::clamp(rx*den/(c.focal*256),1,rx);
        int density=1+h.windMph*512/(q+512);
        for(;ready<=y+8;ready++)readWater(ready);
        const uint32_t *row=maskRow(y);
        for(uint8_t k=0;k<4;k++,wx+=dx*32,wy+=dy*32) {
            uint32_t wet=row[k];
            if(!wet)continue;
            uint32_t foam=wet&~openWater(row+k,maskRow(y-ry)+k,maskRow(y+ry)+k,rx);
            if(foam)foam&=openWater(row+k,maskRow(y-ry+1)+k,maskRow(y+ry-1)+k,rx-1);
            uint32_t lit=wet&(foam|wavelets(wx,wy,dx,dy,(uint32_t)(1+(q>>8))<<26,(uint32_t)(1+h.windMph*2)<<26,density,phase*256));
            for(uint8_t *p=gfx_fb+y*64+k*16;lit;p++,lit>>=2) {
                if((lit&1) && (*p&15)==VIOLET)*p^=VIOLET^AQUA;
                if((lit&2) && (*p>>4)==VIOLET)*p^=(VIOLET^AQUA)<<4;
            }
        }
    }
}

static void fillCrossings(const Crossings &r,uint8_t material,uint32_t frame) {
    for(int y=r.lo;y<r.hi;y++) {
        const uint32_t *row=(const uint32_t *)(r.bits+(y-r.y0)*16);
        int start=-1;
        for(int at=0;at<128;at+=32) {
            uint32_t bits=*row++;
            for(int x=at;bits;x++,bits>>=1) {
                while(!(bits&255)) {bits>>=8;x+=8;}
                if(!(bits&1))continue;
                if(start<0)start=x;
                else{materialSpan(start,y,x-start,material,frame);start=-1;}
            }
        }
        if(start>=0)materialSpan(start,y,128-start,material,frame);
    }
}

// Small mesh pieces use the same clipped parity rasterizer as the course.
// This avoids retaining a second polygon clipper and its two large stacks.
static void meshPoly(const view::Cam &c,const Hole &h,const V3 *points,uint8_t count,uint8_t colour) {
    for(int y=0;y<128;y+=64) {
        uint8_t *scratch=gfx_chunkScratch();memset(scratch,0,1024);
        Crossings r={scratch,y,y+64,y,30000,-30000};
        ringCrossings(c,h,0,count,r,points);
        fillCrossings(r,64|colour,0);
    }
}

// The DEM is a common 9x9 grid. Base rough follows every sampled height,
// with two triangles per cell and consistent diagonals. Cells are visited
// far to near for the current heading; vector surfaces paint on this base.
static void terrainBase(const view::Cam &c,const Hole &h,int hy) {
    if(c.ortho) {
        int32_t x1=h.x0+h.stepX*255,y1=h.y0+h.stepY*255;
        V3 q[4]={{h.x0,h.y0,0},{x1,h.y0,0},{x1,y1,0},{h.x0,y1,0}};
        meshPoly(c,h,q,4,SURF_DK);return;
    }
    bool backX=c.rot.m[2][0]>0,backY=c.rot.m[2][1]>0;
    for(int row=0;row<8;row++)for(int col=0;col<8;col++) {
        int ix=backX?7-col:col,iy=backY?7-row:row;
        int32_t x0=h.x0+h.stepX*255*ix/8,x1=h.x0+h.stepX*255*(ix+1)/8;
        int32_t y0=h.y0+h.stepY*255*iy/8,y1=h.y0+h.stepY*255*(iy+1)/8;
        const uint8_t *z=h.elevations+iy*9+ix;
        V3 q[4]={{x0,y0,h.heightBase+z[0]*h.heightStep},{x1,y0,h.heightBase+z[1]*h.heightStep},
                 {x1,y1,h.heightBase+z[10]*h.heightStep},{x0,y1,h.heightBase+z[9]*h.heightStep}};
        // Reject an entire cell before either triangle's general clipper.
        // All tests are homogeneous camera-space half-planes, so corners
        // behind the eye cannot make a visible crossing disappear.
        uint8_t common=31;
        for(uint8_t i=0;i<4;i++) {
            V3 p=cameraPoint(c,q[i]);uint8_t code=p.z<view::NEAR?1:0;
            int32_t x=p.x*c.focal,y=p.y*c.focal;
            if(x < -c.cx*p.z)code|=2;
            if(x > (128-c.cx)*p.z)code|=4;
            if(y < -c.cy*p.z)code|=8;
            // The rough-colour clear already covers everything below the
            // horizon. Only render the DEM where it can change the skyline.
            if(y >= (hy+1-c.cy)*p.z)code|=16;
            common&=code;
        }
        if(common)continue;
        uint8_t col0=SURF_DK;
        V3 tri[3]={q[0],q[1],q[2]};meshPoly(c,h,tri,3,col0);
        tri[1]=q[2];tri[2]=q[3];meshPoly(c,h,tri,3,col0);
    }
}

static void ground(const view::Cam &c,const Hole &h,uint32_t frame,int hy) {
    terrainBase(c,h,hy);
    dbg::prof(5);
    uint8_t *scratch=gfx_chunkScratch();
    int wetLo=128,wetHi=0;              // the rows with water in them
    // One feature is an exterior followed by its interior rings. XOR them
    // into one mask: holes reveal earlier surfaces, not an invented color.
    for(uint8_t first=0;first<h.nr;) {
        uint8_t end=first+1;
        while(end<h.nr && (h.rings[end].material&128))end++;
        // Material 18 is a baked point cloud of rough tufts. Positions are
        // world anchored; distant tufts disappear instead of becoming noise.
        if(h.rings[first].material==TUFTS) {
            const Ring &r=h.rings[first];
            for(uint16_t j=r.first;j<r.first+r.count;j++) {
                int32_t x,y,d;
                if(c.project(vertex(h,j),x,y,d) && c.size16(7,d)>=12) {
                    int px=x>>4,py=y>>4;
                    gfx_hline(px-1,py,3,SURF);
                    gfx_pixel(px,py-1,SURF);
                }
            }
            first=end;continue;
        }
        V3 firstPoint=cameraPoint(c,vertex(h,h.rings[first].first));
        int y0=(!c.ortho&&firstPoint.z<view::NEAR)||projectClipped(c,firstPoint).y>=64?64:0;
        for(int pass=0;pass<2;pass++) {
            memset(scratch,0,1024);
            Crossings r={scratch,y0,y0+64,y0,30000,-30000};
            for(uint8_t j=first;j<end;j++)ringCrossings(c,h,h.rings[j].first,h.rings[j].count,r);
            fillCrossings(r,h.rings[first].material&127,frame);
            if(h.rings[first].material==WATER) {
                if(r.lo<wetLo)wetLo=r.lo;
                if(r.hi>wetHi)wetHi=r.hi;
            }
            if(!(y0?r.totalLo<64:r.totalHi>64))break;
            y0=64-y0;
        }
        first=end;
    }
    water(c,h,frame,wetLo>hy?wetLo:hy,wetHi);
    // Tee markers retain their physical size; the tee surface itself comes
    // exclusively from the accepted source polygon.
    for(int side=-1;side<=1;side+=2) {
        int32_t x=h.px[0]+side*30,y=h.py[0]+20;int px,py;
        if(screenOf(c,x,y,height(h,x,y),px,py))gfx_fillRect(px,py-1,2,2,GOLD);
    }
}

// ------------------------------------------------------------------ things standing up

static void flag(const view::Cam &c, const Hole &h, uint32_t frame) {
    int cx, cy;
    int32_t z=height(h,h.cupX,h.cupY);
    if (c.ortho) {
        if (!screenOf(c, h.cupX, h.cupY, z, cx, cy)) return;
        // Off the view, the flag waits at its edge, blinking: the way to the hole.
        int ex = fix::clamp(cx, 3, 122), ey = fix::clamp(cy, 21, 104);
        if (ex != cx || ey != cy) { if (frame & 16) return; cx = ex; cy = ey; }
        else {
            int r = (int)((CUP_DRAW * c.focal) >> 16);
            gfx_fillCircle(cx, cy, r < 1 ? 1 : r, INK);
        }
        // a little pennant, always upright on screen
        gfx_vline(cx, cy - 7, 7, WHITE);
        int wv = (frame >> 3) & 1;
        gfx_fillRect(cx + 1, cy - 7, 4 - wv, 2, HOT);
        gfx_pixel(cx + 1, cy - 5, HOT);
        return;
    }
    // A crisp three-pixel cup survives the low-resolution approach view.
    bool cup=screenOf(c,h.cupX,h.cupY,z,cx,cy);
    if(cup)gfx_hline(cx-1,cy,3,INK);
    V3 top = {h.cupX, h.cupY, z+PIN_H};
    // the neon beacon above the pin: seen from the tee
    int32_t sx, sy, d;
    if (c.project(top, sx, sy, d) && d > 900) {
        int x = (int)(sx >> 4), y = (int)(sy >> 4);
        for (int k = 2; k < 40 && y - k >= 0; k += 3) gfx_pixel(x, y - k, (k / 3 + (int)(frame >> 2)) % 3 ? FX_A : WHITE);
    }
    // The cameras never stand at the pin: both ends project in front of the
    // eye. Clamping keeps gfx_line's per-pixel walk short when one is far off.
    int tx, ty;
    if (cup && screenOf(c, h.cupX, h.cupY, z + PIN_H, tx, ty))
        gfx_line(cx, fix::clamp(cy, -8, 136), tx, fix::clamp(ty, -8, 136), WHITE);
    // the flag streams with the wind
    int32_t fx = (fix::cos16(h.windDir) * 18) >> 14, fy = (fix::sin16(h.windDir) * 18) >> 14;
    int32_t wv = ((frame >> 3) & 1) ? 3 : 0;
    V3 f[3] = {{h.cupX, h.cupY, z+PIN_H}, {h.cupX + fx, h.cupY + fy, z+PIN_H - 5 - wv}, {h.cupX, h.cupY, z+PIN_H - 11}};
    meshPoly(c,h,f,3,HOT);
}

__attribute__((noinline)) static void tree3d(const view::Cam &c, const Hole &h, const Tree &t, int32_t depth,uint32_t frame) {
    int32_t sx,sy0,sy1,depth0,tx;
    int32_t z=height(h,t.x,t.y);
    if(!c.project(V3{t.x,t.y,z},sx,sy0,depth0) || !c.project(V3{t.x,t.y,z+t.h},tx,sy1,depth0)) return;
    int x=(int)(sx>>4), base=(int)(sy0>>4);
    int height=fix::clamp((sy0-sy1)>>4,2,240);
    int width=fix::clamp(c.size16(t.r,depth)>>3,2,240);
    sphere::shadow(x+width/4,base+1,width/2,width/4,INK);
    card::tree(x-width/2,base-height,width,height,t.r&1,frame);
}

static void treeTop(const view::Cam &c, const Hole &h, const Tree &t) {
    int px, py;
    if (!screenOf(c, t.x, t.y, height(h,t.x,t.y), px, py)) return;
    int r = (int)((t.r * c.focal) >> 16);
    if (px + r < 0 || px - r > 127 || py + r < 0 || py - r > 127) return;
    if (r < 2) { gfx_pixel(px, py, SURF_LT); gfx_pixel(px + 1, py + 1, INK); return; }
    gfx_fillCircle(px + 1, py + 1, r, INK);
    gfx_fillCircle(px, py, r, SURF);
    gfx_fillCircle(px - r / 3, py - r / 3, r / 2, SURF_LT);
}

static void ballDraw(const view::Cam &c, const Hole &h, const Scene::B &b, uint8_t glow) {
    int32_t sx, sy, dq, gx, gy, gd;
    int32_t z=height(h,b.x>>16,b.y>>16)*65536;
    if (!projQ(c, b.x, b.y, b.z+z, sx, sy, dq)) return;
    int32_t r16;
    if (c.ortho) r16 = 34 + fix::clamp((b.z >> 16) / 5, 0, 50);
    else r16 = fix::clamp((BALL_R * c.focal * 16) / dq, 26, 400);
    // the shadow on the ground
    if (projQ(c, b.x, b.y, z, gx, gy, gd)) {
        int rx = (int)((r16 + 8) >> 4);
        if (rx < 1) rx = 1;
        int ry = c.ortho ? rx : (rx + 1) / 2;
        if (c.ortho && b.z > 0) { gx += 8 + (b.z >> 16) / 4; gy += 8 + (b.z >> 16) / 4; }
        sphere::shadow((int)(gx >> 4), (int)(gy >> 4) + (c.ortho ? 0 : 1), rx, ry, INK);
    }
    if (sx + r16 < 0 || sy + r16 < 0 || sx - r16 > 128 * 16 || sy - r16 > 128 * 16) return;
    sphere::draw(sx, sy, r16, c.ballMatrix(b.rot), b.look, glow);
}

// The aim, the predicted flight and roll, the landing ring.
static void overlay(const view::Cam &c, const Scene &s, uint32_t frame) {
    if(c.ortho) {
        int x,y,rx,ry;
        if(screenOf(c,s.targetX,s.targetY,0,x,y) &&
           screenOf(c,s.targetX+s.spread,s.targetY,0,rx,ry)) {
            int r=(int)fix::clamp(course::hyp(rx-x,ry-y),6,24);
            // Golf Sunday's reticle: eight dashes turning slowly over a drop shadow
            for(int pass=0;pass<2;pass++) {
                uint8_t col=pass?s.ring:INK;
                int y1=y+1-pass;
                for(int k=16;k<64;k+=k==31?17:1) {      // a quarter turn, four times
                    uint16_t a=(uint16_t)(k*256+frame*160);
                    int u=fix::cos16(a)*r,v=fix::sin16(a)*r;
                    gfx_pixel(x+(u>>14),y1+(v>>14),col);
                    gfx_pixel(x+(-v>>14),y1+(u>>14),col);
                    gfx_pixel(x+(-u>>14),y1+(-v>>14),col);
                    gfx_pixel(x+(v>>14),y1+(-u>>14),col);
                }
                gfx_pixel(x,y1,col);
            }
        }
        return;
    }
    for (uint8_t i = 0; i < s.npath; i++) {
        int px, py;
        int32_t z=height(*s.h,s.px[i],s.py[i])+s.pz[i];
        if (!screenOf(c, s.px[i], s.py[i], z, px, py)) continue;
        bool air = s.pz[i] > 0;
        uint8_t col = air ? (((i + (frame >> 2)) & 3) ? WHITE : AQUA) : GOLD;
        gfx_pixel(px, py, col);
        if (air) gfx_pixel(px + 1, py, col);
    }
    if (s.land) {
        int px, py;
        if (screenOf(c, s.landX, s.landY, height(*s.h,s.landX,s.landY), px, py)) {
            gfx_circle(px, py, 3, (frame >> 3) & 1 ? GOLD : WHITE);
        }
    }
}

#if CHGAME_DEBUG
uint8_t fx;

// A: the shot tracer, TV style: the flight so far, fading back from the ball.
static void tracer(const view::Cam &c, const Scene &s) {
    int lx = 0, ly = 0;
    bool last = false;
    for (uint8_t i = 0; i <= s.npath; i++) {
        int32_t x, y, z;
        if (i < s.npath) { x = s.px[i]; y = s.py[i]; z = s.pz[i]; }
        else { const Scene::B &b = s.balls[s.active]; x = b.x >> 16; y = b.y >> 16; z = b.z >> 16; }
        int sx, sy;
        bool on = screenOf(c, x, y, height(*s.h, x, y) + (c.ortho ? 0 : z), sx, sy);
        sx = fix::clamp(sx, -64, 192); sy = fix::clamp(sy, -64, 192);
        int age = s.npath - i;
        if (on && last) {
            uint8_t col = age < 3 ? WHITE : age < 10 ? GOLD : HOT;
            gfx_line(lx, ly, sx, sy, col);
            if (age < 10) gfx_line(lx + 1, ly, sx + 1, sy, col);    // wider near the ball
        }
        lx = sx; ly = sy; last = on;
    }
}

// B: haze: the rows round the horizon glow, sparser away from it.
static void haze(int hy) {
    for (int k = -3; k < 6; k++) {
        int y = hy + k;
        if ((unsigned)y >= 128 || (k > 1 && (k & 1))) continue;
        // a checker of AQUA, one masked byte per pair of pixels (as the mowing)
        uint8_t *p = gfx_fb + y * 64, mask = y & 1 ? 15 : 240, ink = y & 1 ? AQUA << 4 : AQUA;
        for (int i = 0; i < 64; i++) p[i] = (uint8_t)((p[i] & mask) | ink);
    }
}

// C: wind you can see: streaks drift with the breeze across the view, more
// and longer as it blows (the wind relative to where the camera looks).
static void windStreaks(const view::Cam &c, const Hole &h, uint32_t frame) {
    uint16_t rel = (uint16_t)(h.windDir - c.yaw);
    int ux = -fix::sin16(rel), uy = -fix::cos16(rel) / 2, len = 4 + h.windMph;     // away from the camera: up the screen
    for (uint8_t i = 0; i < 2 + h.windMph / 2; i++) {
        uint32_t r = (i + 1) * 2654435761u;
        int life = (int)((frame + i * 37) & 127);
        if (life > 72) continue;
        int x = (int)(((r >> 8) & 255) + 352 + (life * ux * h.windMph >> 16)) % 176 - 24;
        int y = 30 + (int)((r >> 16) % 70) + (life * uy * h.windMph >> 16);
        int tx = x - (ux * len >> 14), ty = y - (uy * len >> 14);
        gfx_line(x, y, (x + tx) / 2, (y + ty) / 2, life < 8 || life > 64 ? AQUA : WHITE);
        gfx_line((x + tx) / 2, (y + ty) / 2, tx, ty, AQUA);
    }
}
#endif

void draw(const view::Cam &c, const Scene &s, uint32_t frame) {
    const Hole &h = *s.h;
    dbg::profStart();
    int hy = 0;
    if (c.ortho) gfx_fillRect(0, 0, 128, 128, NIGHT);
    else {
        hy = sky(c, frame);
        gfx_fillRect(0, hy, 128, 128 - hy, SURF_DK);
    }
    dbg::prof(0);
    ground(c, h, frame,hy);
#if CHGAME_DEBUG
    if (!c.ortho && (fx & 2)) haze(hy);
#endif
    dbg::prof(1);
    if (c.ortho) {
        for (uint8_t i = 0; i < h.nt; i++) treeTop(c, h, h.trees[i]);
        flag(c, h, frame);
        dbg::prof(2);
        for (uint8_t i = 0; i < s.nballs; i++)
            if (s.balls[i].show) ballDraw(c, h, s.balls[i], i == s.active && s.aim ? FX_A : 0);
    } else {
        // trees, the flag and the balls, far to near
        uint8_t order[MAX_TREES + 3], n = 0;
        int32_t depth[MAX_TREES + 3];
        auto add = [&](uint8_t id, int32_t d) {
            uint8_t i = n++;
            while (i > 0 && depth[i - 1] < d) { order[i] = order[i - 1]; depth[i] = depth[i - 1]; i--; }
            order[i] = id; depth[i] = d;
        };
        for (uint8_t i = 0; i < h.nt; i++) {
            int32_t sx, sy, d;
            if (!c.project(V3{h.trees[i].x, h.trees[i].y, height(h,h.trees[i].x,h.trees[i].y)}, sx, sy, d) || d > 9000) continue;
            int32_t w = c.size16(h.trees[i].r, d);
            if (sx + w < 0 || sx - w > 128 * 16 || sy < 0) continue;
            add(i, d);
        }
        {
            int32_t sx, sy, d;
            if (c.project(V3{h.cupX, h.cupY, height(h,h.cupX,h.cupY)}, sx, sy, d)) add(200, d);
        }
        for (uint8_t i = 0; i < s.nballs; i++) {
            if (!s.balls[i].show) continue;
            int32_t sx, sy, dq;
            const Scene::B &b=s.balls[i];
            int32_t z=b.z+height(h,b.x>>16,b.y>>16)*65536;
            if (projQ(c, b.x, b.y, z, sx, sy, dq)) add((uint8_t)(210 + i), dq / 16);
        }
        dbg::prof(2);
        for (uint8_t k = 0; k < n; k++) {
            uint8_t id = order[k];
            if (id < MAX_TREES) tree3d(c, h, h.trees[id], depth[k],frame);
            else if (id == 200) flag(c, h, frame);
            else ballDraw(c, h, s.balls[id - 210], (id - 210) == s.active && s.aim ? FX_A : 0);
        }
    }
    dbg::prof(3);
    if (s.aim) overlay(c, s, frame);
#if CHGAME_DEBUG
    else if (fx & 1) tracer(c, s);
    if (!c.ortho && (fx & 4)) windStreaks(c, h, frame);
#endif
    dbg::prof(4);
}

}  // namespace links
