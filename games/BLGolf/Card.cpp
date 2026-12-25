#pragma GCC optimize("Os")
#include "Card.h"
#include <CHGame.h>
#include <Fat.h>
#include <SdSpi.h>
#include <string.h>
#include <stddef.h>
#include "src/kit/Neon.h"

// GOLF.DAT v4: header0, directory1..4, title5..20, rivals21..32,
// then 2 sky, 72 hole, 16 postcard and 1 scenery sectors per course.
// tools/build_sd.py is the writer; no native pointers are stored in the file.
namespace card {
static fat::Run runs[4];
static uint8_t nr, nc, failure=1, cachedRival=255, cachedFace;
static uint32_t sectors;
// Metadata/barks (160 B) plus one active expression (288 B). Expressions
// change only at game moments, so the other two faces remain on the card.
alignas(4) static uint8_t rival[448], panorama[1024];
alignas(4) static uint8_t scenery[512];      // tree() reads whole words
static uint8_t directory[64];
static uint16_t previousYaw;
static uint32_t cloudAngle;
static bool fail(uint8_t e) { failure=e; return false; }
bool ready() { return failure==0; }
uint8_t error() { return failure; }
uint8_t count() { return nc; }
static uint16_t u16(const uint8_t *p) { return p[0] | (uint16_t)p[1]<<8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t)u16(p+2)<<16; }
static bool block(uint32_t n, uint8_t *to) {
    if(failure) return false;
    if(n>=sectors) return fail(3);
    gfx_wait();
    if(!fat::read(runs,nr,n,gfx_chunkScratch())) return fail(1);
    if(to!=gfx_chunkScratch()) memcpy(to,gfx_chunkScratch(),512);
    return true;
}
bool begin() {
    gfx_wait(); failure=0; cachedRival=255; nc=0; sectors=1;
    fat::File file;
    uint8_t *scratch=gfx_chunkScratch();
    if(!sd::init() || fat::mount(scratch) || fat::find("GOLF    DAT",file,scratch)) return fail(1);
    int8_t n=fat::runs(file,runs,4,scratch);
    if(n<=0) return fail(2);
    nr=(uint8_t)n;
    if(!block(0,scratch)) return false;
    const uint8_t *b=gfx_chunkScratch();
    if(memcmp(b,"BLGOLF4",8) || u16(b+8)!=4 || b[10]<1 || b[10]>25 || b[11]!=6 ||
       u32(b+16)!=5 || u32(b+20)!=21 || u32(b+24)!=33 || u32(b+28)!=33u+b[10]*2u ||
       u32(b+32)!=33u+b[10]*74u || u32(b+36)!=33u+b[10]*90u ||
       u32(b+12)!=33u+b[10]*91u) return fail(2);
    nc=b[10]; sectors=u32(b+12);
    if(file.size!=sectors*512) return fail(2);
    return select(0);
}
bool select(uint8_t id) {
    if(id>=nc) return fail(2);
    if(!block(1+id/8,gfx_chunkScratch())) return false;
    memcpy(directory,gfx_chunkScratch()+(id%8)*64,64);
    directory[15]=0;
    if(directory[34]>=nc) return fail(2);
    for(uint8_t i=0;i<18;i++) {
        if(directory[16+i]<3 || directory[16+i]>5) return fail(2);
        course::pars[i]=directory[16+i];
    }
    for(uint8_t i=0;i<9;i++) if(u16(directory+36+i*2)>0xFFF) return fail(2);
    if(!block(33+directory[34]*2,panorama) || !block(34+directory[34]*2,panorama+512)) return false;
    if(!block(33+nc*90+directory[34],scenery)) return false;
    course::selected=id;
    return true;
}
const char *courseName() { return (const char*)directory; }
void palette() {
    static const uint8_t slot[9]={SURF_DK,SURF,SURF_LT,PLUM,NIGHT,VIOLET,AQUA,PEACH,ORANGE};
    for(uint8_t i=0;i<9;i++) pal::setFx(slot[i],u16(directory+36+i*2));
}
bool hole(course::Hole &h,uint8_t c,uint8_t index,uint32_t seed) {
    if(c>=nc || index>=18) return fail(2);
    uint8_t *dst=(uint8_t*)&h;
    uint32_t checksum=2166136261u;
    for(uint16_t off=0;off<sizeof h;off+=512) {
        if(!block(33+nc*2+(c*18+index)*4+off/512,gfx_chunkScratch())) return false;
        uint16_t n=sizeof h-off; if(n>512) n=512;
        memcpy(dst+off,gfx_chunkScratch(),n);
        for(uint16_t j=0;j<n;j++) checksum=(checksum^dst[off+j])*16777619u;
    }
    if(checksum!=u32(gfx_chunkScratch()+508)) return fail(2);
    const course::Hole &v=h;
    if(v.index!=index || v.par!=course::pars[index] || v.np<2 || v.np>course::MAX_PATH ||
       !v.nr || v.nr>course::MAX_RINGS || v.nv>course::MAX_VERTICES || v.nt>course::MAX_TREES ||
       v.stepX<1 || v.stepY<1 || v.stepX>64 || v.stepY>64 || !v.heightStep ||
       v.x0 < -16000 || v.y0 < -16000 || v.x0+255*v.stepX>16000 || v.y0+255*v.stepY>16000 ||
       v.gr<10 || v.gr>2000 || v.px[0] || v.py[0] || v.len>16000 ||
       course::hyp(v.slopeX,v.slopeY)>36) return fail(2);
    if(v.heightBase < -8000) return fail(2);
    for(uint8_t i=0;i<81;i++) if(v.heightBase+v.elevations[i]*v.heightStep>8000) return fail(2);
    auto position=[&](int16_t x,int16_t y) {
        return x>=v.x0 && y>=v.y0 && x<=v.x0+255*v.stepX && y<=v.y0+255*v.stepY;
    };
    int32_t length=0;
    for(uint8_t i=0;i<v.np;i++) {
        if(!position(v.px[i],v.py[i])) return fail(2);
        if(i+1<v.np) {
            if(v.seg[i]<1 || course::hyp(v.px[i+1]-v.px[i],v.py[i+1]-v.py[i])!=v.seg[i]) return fail(2);
            length+=v.seg[i];
        }
    }
    if(length!=v.len || !position(v.cupX,v.cupY)) return fail(2);
    for(uint8_t i=0;i<v.nr;i++) {
        const course::Ring &r=v.rings[i];
        if(r.count<3 || r.first+r.count>v.nv || ((r.material&127)>=course::TERRAINS && (r.material&127)!=course::MOWING && r.material!=course::TUFTS) ||
           (!i && (r.material&128)) || r.minX>r.maxX || r.minY>r.maxY) return fail(2);
        for(uint16_t j=r.first;j<r.first+r.count;j++) {
            const course::Vertex &p=v.vertices[j];
            if(p.x<r.minX || p.x>r.maxX || p.y<r.minY || p.y>r.maxY) return fail(2);
        }
    }
    for(uint8_t i=0;i<v.nt;i++) {
        const course::Tree &t=v.trees[i];
        if(!position(t.x,t.y) || t.h<16 || t.h>240 || t.r<2 || t.r>100) return fail(2);
    }
    if(course::terrain(v,0,0)!=course::TEE || course::terrain(v,v.cupX,v.cupY)!=course::GREEN) return fail(2);
    uint32_t rng=seed*2654435761u+index*977u+1;
    rng=rng*1103515245u+12345u; h.windMph=(rng>>16)%15;
    rng=rng*1103515245u+12345u; h.windDir=(uint16_t)(rng>>16);
    return true;
}
const Opponent &opponent(uint8_t id) {
    static_assert(sizeof(Opponent)==32,"opponent layout");
    if(id<6 && id!=cachedRival && block(21+id*2,gfx_chunkScratch())) {
        memcpy(rival,gfx_chunkScratch(),sizeof rival);
        rival[7]=0;
        for(uint8_t i=0;i<10;i++) rival[32+i*12+11]=0;
        if(rival[8]>15 || rival[9]>15) fail(2);
        else { cachedRival=id; cachedFace=0; }
    }
    return *(const Opponent*)rival;
}
const char *bark(uint8_t id,uint8_t moment,uint8_t variant) {
    opponent(id);
    return moment<5 ? (const char*)rival+32+(moment*2+(variant&1))*12 : "";
}
void portrait(uint8_t id,int x,int y,uint8_t face,int scale) {
    opponent(id);
    if(!ready()) return;
    face%=3;
    if(face!=cachedFace) {
        uint16_t at=160+face*288, n=512-(at&511);
        if(n>288) n=288;
        uint32_t sector=21+id*2+(at>>9);
        if(!block(sector,gfx_chunkScratch())) return;
        memcpy(rival+160,gfx_chunkScratch()+(at&511),n);
        if(n<288) {
            if(!block(sector+1,gfx_chunkScratch())) return;
            memcpy(rival+160+n,gfx_chunkScratch(),288-n);
        }
        cachedFace=face;
    }
    const uint8_t *p=rival+160;
    int z=scale>=512?2:1;
    if(z==1) { gfx_blit(p,x,y,24,24,-1); return; }
    for(int yy=0;yy<24;yy++) for(int xx=0;xx<24;xx++) {
        uint8_t col=(p[yy*12+xx/2]>>((xx&1)*4))&15;
        gfx_fillRect(x+xx*2,y+yy*2,2,2,col);
    }
}
bool title(uint8_t sectors) {
    for(uint8_t i=0;i<sectors;i++) if(!block(5+i,gfx_fb+i*512)) return false;
    return true;
}
bool postcard() {
    uint32_t start=33+nc*74+course::selected*16;
    for(uint8_t i=0;i<16;i++) if(!block(start+i,gfx_fb+i*512)) return false;
    return true;
}
void sky(int hy,uint16_t yaw,uint32_t frame) {
    gfx_fillRect(0,0,128,hy,NIGHT);
    // Unwrap headings before halving their speed. Direct yaw/2 would jump
    // half a panorama when the camera crosses north (65535 -> 0).
    cloudAngle=(cloudAngle+(int16_t)(uint16_t)(yaw-previousYaw))&131071u;
    previousYaw=yaw;
    // Two independently wrapped playfields in the same 1 KB art cache.
    // Clouds drift slowly; the distant landscape tracks the camera faster.
    for(int layer=0;layer<2;layer++) {
        int y=layer?6:0,h=layer?10:6;
        int x=layer?(yaw>>9):((cloudAngle>>10)+(frame>>5));x&=127;
        const uint8_t *src=panorama+y*64;
        gfx_blit(src,-x,hy-16+y,128,h,-1);
        gfx_blit(src,128-x,hy-16+y,128,h,-1);
    }
}
// Nearest-neighbour billboard, clipped before sampling. Merge same-colour
// source pixels into spans so large foreground trees stay inexpensive.
void tree(int x,int y,int w,int h,uint8_t variant,uint32_t frame) {
    const uint8_t *src=scenery+(variant&1)*256;
    int wind=((frame>>3)+x)&31;
    if(wind>15)wind=31-wind;
    int amplitude=w>>4;if(amplitude>3)amplitude=3;
    // Invert nearest-neighbour sampling: decode each source row once,
    // then paint its whole destination band. Identical pixels at any scale.
    for(int j=0;j<32;j++) {
        int yy=y+((j*h+31)>>5),end=y+(((j+1)*h+31)>>5);
        if(yy<0)yy=0;if(end>128)end=128;if(yy>=end)continue;
        // A tiny triangular-wave row shear: roots stay planted, the upper
        // boughs sway, and distant sprites remain pixel-still.
        int sway=j<24?(wind-8)*(24-j)*amplitude/256:0;
        const uint32_t *row=(const uint32_t *)(src+j*8);
        uint32_t dots=row[0];
        for(int i=0;i<16;) {
            int a=i; uint8_t col=dots&15;
            do { ++i; dots=i==8?row[1]:dots>>4; } while(i<16 && (dots&15)==col);
            if(col) gfx_fillRect(x+sway+((a*w)>>4),yy,((i*w)>>4)-((a*w)>>4),end-yy,col);
        }
    }
}
}
