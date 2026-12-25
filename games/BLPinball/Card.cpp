#pragma GCC optimize("Os")
#include "Card.h"
#include "Pin.h"
#include "Rules.h"
#include "Text.h"
#include "Sounds.h"
#include "CommonArt.h"
#include "src/kit/Fix.h"
#include "src/kit/Neon.h"
#include <CHGame.h>
#include <Fat.h>
#include <SdSpi.h>
#include <string.h>
#include <stddef.h>

namespace card {
char labels[sizeof(card::labels)];
static fat::Run runs[4];
static uint8_t nr,nc,selected,failure=1;
static const uint8_t ids[]={125,126,3,127,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39};
static constexpr uint8_t extended=1,recordBlocks=191,packVersion=10;
struct Cover { uint8_t present,width,height,codec,palette[4]; };
static Cover cover;
static_assert(sizeof(Cover)==8,"SD cover header");
struct Art {
    uint8_t present,codec,count,reserved;
    uint16_t palette[12];
    uint8_t anchor[8][2];
    uint32_t hashes[40];
    union { uint8_t occlusion[3][72]; struct { uint32_t foregroundHashes[32],previewHashes[8]; }; };
};
static Art art;
static uint8_t faces[8][16];
static uint32_t menuHashes[8];
// Tightly cropped, palette-indexed hot sprites stored at table selection.
// Reuse the verified deck/overlay checksums for the selected pop size.
static uint8_t ballPixels[55], scoopPixels[144], upper[220];
static uint8_t *popPixels() { return reinterpret_cast<uint8_t*>(&art)+offsetof(Art,hashes); }
static_assert(offsetof(Art,hashes)+2*162<=sizeof(Art),"cached pops must fit");
static uint8_t popSize() {
    int scale=pin::machine.bumpR*128*256/(pin::W*7);
    return scale*18>17*256 ? 18 : scale*18>15*256 ? 16 : 14;
}
static_assert(sizeof(Art)==420,"SD art layout with union of legacy masks / foreground hashes");
static uint16_t artBase,coverBase;
static uint16_t sectors;
static bool fail(uint8_t code) { failure=code; return false; }
bool ready() { return failure==0; }
uint8_t error() { return failure; }
uint8_t count() { return nc; }
uint8_t index() { return selected; }
uint8_t rating() { return pin::table.rating; }
uint8_t ratingKind() { return pin::table.ratingKind; }
bool hasCover() { return ready() && cover.present; }
bool hasArt() { return ready() && art.present; }
bool hasStrategy() { return ready() && packVersion>=9; }
static uint16_t u16(const uint8_t *p) { return p[0]|(uint16_t)p[1]<<8; }
static uint32_t u32(const uint8_t *p) { return u16(p)|(uint32_t)u16(p+2)<<16; }
static uint32_t hash(uint32_t h,const uint8_t *p,uint16_t n) {
    while(n--) h=(h^*p++)*16777619u;
    return h;
}
static bool block(uint16_t n) {
    if(failure) return false;
    gfx_wait();
    return n<sectors && fat::read(runs,nr,n,gfx_chunkScratch()) ? true : fail(1);
}
void drawCover(int x,int y) {
    if(!hasCover())return;
    uint32_t h=2166136261u;
    for(uint8_t sector=0;sector<2;sector++) {
        if(!block(coverBase+sector))return;
        const uint8_t *b=gfx_chunkScratch();
        h=hash(h,b,sector?508:512);
        int begin=sector?0:8,end=sector?280:512;
        for(int n=begin;n<end;n++) {
            int at=sector*512+n-8,row=at/14,col=(at%14)*4;
            for(uint8_t pixel=0;pixel<4;pixel++) {
                uint8_t colour=cover.palette[(b[n]>>(pixel*2))&3];
                if(colour!=15)gfx_pixel(x+col+pixel,y+row,colour);
            }
        }
    }
    if(h!=u32(gfx_chunkScratch()+508))fail(2);
}
void drawStrategy() {
    if(!hasStrategy())return;
    for(uint8_t half=0;half<2;half++)for(uint8_t sector=0;sector<8;sector++) {
        // Both halves are checksum-verified at selection. Keep checking
        // the strategy image on read with the retained hash table.
        if(!block(artBase+(half?88:104)+sector))return;
        const uint8_t *b=gfx_chunkScratch();
        if(!half && hash(2166136261u,b,512)!=menuHashes[sector]) {fail(2);return;}
        for(uint8_t row=0;row<16;row++)memcpy(gfx_fb+(sector*16+row)*64+32*half,b+row*32,32);
    }
}
// Validate complete sectors while copying only the defined record prefix.
static bool record(uint16_t start,void *dst,uint16_t size,uint8_t blocks) {
    uint32_t h=2166136261u;
    uint8_t *out=(uint8_t*)dst;
    for(uint8_t i=0;i<blocks;i++) {
        if(!block(start+i)) return false;
        h=hash(h,gfx_chunkScratch(),i+1==blocks?508:512);
        uint16_t n=size>512?512:size;
        memcpy(out,gfx_chunkScratch(),n);out+=n;size-=n;
    }
    return h==u32(gfx_chunkScratch()+508)?true:fail(2);
}
bool begin(uint8_t stableId) {
    gfx_wait();failure=0;nc=0;sectors=1;memset(&cover,0,sizeof cover);memset(&art,0,sizeof art);
    uint8_t *b=gfx_chunkScratch();fat::File file;
    if(!sd::init() || fat::mount(b)) return fail(1);
    if(fat::find("PNSILVERDAT",file,b)) return fail(3);
    int8_t n=fat::runs(file,runs,4,b); if(n<=0) return fail(2);nr=(uint8_t)n;
    if(!block(0)) return false;
    static_assert(sizeof(pin::Machine)==854,"SD machine layout");
    uint8_t version=b[5]-'0',capacity=version==1?32:128;
    if(version<1 || version>10 || memcmp(b,"BLPIN",5) || b[6] || b[7] || u16(b+8)!=version || !b[10] || b[10]>capacity || b[11]>1 || (version!=1 && b[11]!=1) ||
       u16(b+12)!=sizeof(pin::Machine) || u16(b+14)!=16+recordBlocks*b[10] || u16(b+48)!=sizeof labels ||
       hash(2166136261u,b,508)!=u32(b+508)) return fail(2);
    // The pocket prompts are compiled in menu order.
    if(version!=10 || b[10]!=sizeof ids || memcmp(b+64,ids,sizeof ids)) return fail(2);
    nc=b[10];sectors=u16(b+14);
    if(file.size!=(uint32_t)sectors*512) return fail(2);
    uint8_t chosen=0;
    for(uint8_t i=0;i<nc;i++)if(ids[i]==stableId)chosen=i;
    if(!record(1,labels,sizeof labels,2) || u32(gfx_chunkScratch()+508)!=LABEL_HASH ||
       !record(3,soundData,sizeof soundData,1) || !loadSounds()) return fail(2);
    return select(chosen);
}
static bool flipperHeader(const uint8_t *b,uint8_t index,uint8_t pose) {
    if(index>=pin::devices.nFlippers)return false;
    const pin::FlipperDef &d=pin::devices.flippers[index];
    int expected=d.rest+(d.up-d.rest)*pose/8;
    return b[0]==70 && b[1]==80 && b[2]==index && b[3]==pose && b[4]==40 && b[5]==48 &&
        b[6]==(d.mirror?31:8) && b[7]==24 && (int16_t)u16(b+8)==expected &&
        b[10]>=14 && b[10]<=22 && !(b[10]&1) && !b[11] && !u32(b+12);
}
bool select(uint8_t i) {
    memset(&cover,0,sizeof cover);memset(&art,0,sizeof art);
    pin::loadRefinedRoutes(nullptr);
    if(i>=nc) return fail(2);
    uint16_t start=16+i*recordBlocks;
    memset(&pin::table,0,sizeof pin::table);
    if(!record(start,&pin::table,recordBlocks==2?980:packVersion>=8?sizeof pin::table:1330,recordBlocks==2?2:3)) return false;
    if(recordBlocks==2) {
        pin::defaultDevices();
        if(!extended) {
            memset(&pin::ruleProgram,0,sizeof pin::ruleProgram);
            pin::table.rating=pin::table.ratingKind=0;
        }
    }
    if(pin::devices.rulesMode!=1 || pin::table.layout.magic!=0xB8 || !pin::validateLayoutExtra() || !pin::validateKickers() || pin::machine.id!=ids[i] || !pin::validateMachine() || !pin::validateDevices() || !pin::validateRules() || !pin::validateFeatures() ||
       pin::table.rating>100 || pin::table.ratingKind>2 || (!pin::table.ratingKind && pin::table.rating)) return fail(2);
    if(packVersion>=10 && (!block(start+190) || !pin::loadRefinedRoutes(gfx_chunkScratch())))return fail(2);
    if(recordBlocks>=5) {
        coverBase=start+3;
        if(!record(start+3,&cover,sizeof cover,2)) return false;
        if(cover.present) {
            if(cover.present!=1 || cover.width!=56 || cover.height!=56 || cover.codec!=2) return fail(2);
            for(uint8_t col:cover.palette) if(col>13 && col!=15) return fail(2);
        } else {
            for(uint8_t sector=0;sector<2;sector++) {
                if(!block(start+3+sector))return false;
                for(uint16_t n=0;n<(sector?280:512);n++)if(gfx_chunkScratch()[n])return fail(2);
            }
        }
    }
    if(recordBlocks>=46) {
        if(!record(start+5,&art,sizeof art,1)) return false;
        // Art record is one checked sector. The extension replaces the
        // unused tail with eight independently drawn two-bit drop faces.
        memcpy(faces,gfx_chunkScratch()+364,sizeof faces);
        if(art.present) {
            if(art.present!=1 || (recordBlocks>=110 ? art.codec!=2 || art.count!=40 || art.reserved!=3 : art.codec!=1 || art.count!=8 || (recordBlocks==78?art.reserved!=2:art.reserved>1))) return fail(2);
            for(uint16_t colour:art.palette) if(colour>4095) return fail(2);
            for(uint8_t slot=0;slot<8;slot++)
                if(art.anchor[slot][0]>31 || art.anchor[slot][1]>31) return fail(2);
            uint8_t total=recordBlocks>=110?104:recordBlocks==78?72:40;
            for(uint8_t n=0;n<total;n++) {
                if(!block(start+6+n)) return false;
                const uint8_t *p=gfx_chunkScratch();
                if(recordBlocks>=110 && n>=32 && n<72) {
                    uint8_t item=n-32;
                    if(p[0]!=83 || p[1]!=80 || p[2]!=item/5 || p[3]!=14+2*(item%5) ||
                       p[4]!=40 || p[5]!=24 || p[6]>=40 || p[7]>=24 ||
                       hash(2166136261u,p,508)!=u32(p+508))return fail(2);
                    if(item==2 || item==37) {
                        uint8_t *dest=item==2?ballPixels:scoopPixels;
                        int stride=item==2?5:9;
                        for(int y=0;y<(item==2?11:16);y++)
                            memcpy(dest+y*stride,p+16+y*20,stride);
                    }
                } else {
                    uint32_t wanted=n<32?art.hashes[n]:recordBlocks>=110?art.foregroundHashes[n-72]:n<40?art.hashes[n]:art.foregroundHashes[n-40];
                    if(hash(2166136261u,p,512)!=wanted)return fail(2);
                }
            }
        } else {
            return fail(2);
        }
        artBase=start+6;
        if(packVersion>=9)for(uint8_t n=0;n<8;n++) {
            if(!block(artBase+104+n))return false;
            if(hash(2166136261u,gfx_chunkScratch(),512)!=art.previewHashes[n])return fail(2);
        }
        if(packVersion>=10)for(uint8_t n=0;n<36;n++) {
            uint8_t header[16];
            if(!record(artBase+112+n*2,header,sizeof header,2))return false;
            if(art.present && n/9<pin::devices.nFlippers) {
                if(!flipperHeader(header,n/9,n%9))return fail(2);
            } else for(uint8_t value:header)if(value)return fail(2);
        }
    }
    // The cache reuses space in Art after validation.
    memcpy(menuHashes,art.previewHashes,sizeof menuHashes);
    uint8_t size=popSize();
    for(int flash=0;flash<2;flash++) {
        if(!block(artBase+32+15+flash*5+(size-14)/2))return false;
        const uint8_t *p=gfx_chunkScratch();
        if(hash(2166136261u,p,508)!=u32(p+508))return fail(2);
        for(int y=0;y<size;y++)
            memcpy(popPixels()+flash*162+y*(size/2),p+16+y*20,size/2);
    }
    if(pin::devices.nFlippers>2) {
        // Each pose was checked above. Copy the crop one sector at a time.
        int left=pin::devices.flippers[2].mirror?8:2;
        for(int part=0;part<2;part++) {
            if(!block(artBase+112+36+part))return false;
            for(int n=0;n<220;n++) {
                int at=16+(20+n/10)*20+left+n%10;
                if(at/512==part)upper[n]=gfx_chunkScratch()[at%512];
            }
        }
    }
    pin::resetLayout();selected=i;
    return true;
}
// Stream checked SD10 art in contiguous runs. DMA alternates the idle
// graphics chunks while the callback consumes the previous sector.
static void streamArt(uint16_t at,uint8_t remaining,sd::BlockFn paint,void *context) {
    gfx_wait();
    uint8_t *scratch=gfx_chunkScratch();
    for(uint8_t i=0;i<nr && remaining;i++) {
        if(at>=runs[i].blocks) { at-=runs[i].blocks;continue; }
        uint16_t take=runs[i].blocks-at;
        if(take>remaining) take=remaining;
        if(!sd::stream(runs[i].lba+at,take,scratch,scratch+512,paint,context)) { fail(1);return; }
        if(failure) return;
        remaining-=take;at=0;
    }
    if(remaining) fail(1);
}
struct Background { int top; uint8_t sector; bool overview; };
static void backgroundBlock(const uint8_t *b,void *ctx) {
    Background &c=*(Background*)ctx;
    // Every deck sector was checked at selection. This stream only
    // supplies pixels. Never interpret its bytes as device data.
    int y=c.sector++*8-c.top;
    if(!c.overview) {
        int first=y<0?-y:0, end=y>120?128-y:8;
        if(end>first)memcpy(gfx_fb+(y+first)*64,b+first*64,(end-first)*64);
    } else {
        for(int row=0;row<8;row+=2) {
            uint8_t *dest=gfx_fb+(y+row)*32;
            for(int x=0;x<32;x++) dest[x]=(b[x*2]&15)|(b[x*2+1]<<4);
            b+=128;
        }
    }
}
void drawTitle() {
    // First 16 blocks of the checked overlay plane, in native raw4 order.
    Background c={0,0,false};
    streamArt(artBase+72,16,backgroundBlock,&c);
}
void drawPlayfield(int cameraTop,bool overview) {
    if(!hasArt())return;
    int top=overview?0:fix::clamp(cameraTop,0,128);
    Background c={top,(uint8_t)(top/8),overview};
    streamArt(artBase+c.sector,overview?32:16+((top&7)!=0),backgroundBlock,&c);
}
void drawDrop(uint8_t index,int x,int y,bool flash) {
    if(index>=8)return;
    const uint8_t *p=faces[index];
    for(int n=0;n<64;n++) {
        uint8_t shade=(p[n/4]>>((n&3)*2))&3;
        if(shade)gfx_pixel(x-4+(n&7),y-4+n/8,shade==1?6:shade==2 && !flash?4:1);
    }
}

static void blit(const uint8_t *p,int x,int y,int w,int h) {
    int left=x<0?-x:0, right=x+w>128?128-x:w;
    int top=y<0?-y:0, bottom=y+h>128?128-y:h;
    for(int j=top;j<bottom;j++) for(int i=left;i<right;i++) {
        int k=j*w+i;
        uint8_t col=(p[k/2]>>((i&1)*4))&15;
        if(col!=15)gfx_pixel(x+i,y+j,col);
    }
}
void drawSprite(uint8_t slot,int x,int y) {
    if(!slot)blit(ballPixels,x-4,y-5,10,11);
    else if(slot==7)blit(scoopPixels,x-8,y-7,18,16);
    else {
        int n=popSize();
        blit(popPixels()+(slot==4?162:0),x+1-n/2,y+1-n/2,n,n);
    }
}
struct Stroke {
    int x,y;
    uint32_t hash;
    uint8_t index,pose,ax,ay,part;
    bool overview;
};
static void strokeBlock(const uint8_t *b,void *ctx) {
    if(failure)return;
    auto &s=*(Stroke*)ctx;
    s.hash=hash(s.hash,b,s.part?508:512);
    if(!s.part) {
        if(!flipperHeader(b,s.index,s.pose)) {fail(2);return;}
        s.ax=b[6];s.ay=b[7];
    } else if(s.hash!=u32(b+508)) {fail(2);return;}
    for(int at=s.part?0:16;at<(s.part?464:512);at++) {
        if(b[at]==255)continue;
        int offset=s.part*512+at-16,sy=offset/20,sx=(offset%20)*2;
        for(int nibble=0;nibble<2;nibble++) {
            int dx=sx+nibble-s.ax,dy=sy-s.ay;
            if(s.overview && ((dx&1) || (dy&1)))continue;
            uint8_t colour=(b[at]>>(nibble*4))&15;
            if(colour!=15)gfx_pixel(s.x+(s.overview?dx/2:dx),s.y+(s.overview?dy/2:dy),colour);
        }
    }
    s.part++;
}
bool drawFlipper(uint8_t index,int x,int y,int16_t angle,bool overview) {
    if(packVersion<10 || !hasArt())return false;
    if(index>=pin::devices.nFlippers)return true;
    const pin::FlipperDef &d=pin::devices.flippers[index];
    int span=d.up-d.rest;
    uint8_t pose=fix::clamp(((angle-d.rest)*8+span/2)/span,0,8);
    // The common resting and cradling poses avoid four polled SD reads
    // per frame at the flippers. All intermediate strokes retain SD art.
    if(!overview && (!pose || (index<2 && pose==8))) {
        const uint8_t *p=index==3?fourthPose[pin::machine.id==34]:
                         index==2?upper:stopPose[2*index+(pose!=0)];
        int width=index>=2?20:26;
        x-=index>=2?(d.mirror?15:4):(index?19:6);
        y-=index>=2?4:(pose?10:5);
        blit(p,x,y,width,index>=2?22:18);
        return true;
    }
    Stroke stroke={x,y,2166136261u,index,pose,0,0,0,overview};
    streamArt(artBase+112+(index*9+pose)*2,2,strokeBlock,&stroke);
    return true;
}
void palette(uint8_t variant) {
    for(uint8_t i=0;i<12;i++) {
        uint16_t c=art.palette[i];
        // High contrast dims the two print inks. Leave the moving parts,
        // white ball, lettering, goal lights and wire speculars intact.
        if(variant && (i==0 || i==1 || i==5 || i==7 || i==8 || i>=10))
            c=((c&0xEEE)>>1)+((c&0xCCC)>>2);
        pal::setFx(i+2,c);
    }
}
}
