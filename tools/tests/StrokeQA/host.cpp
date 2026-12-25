#include <CHGame.h>
#include "Stroke.h"
#include "View.h"
#include <assert.h>
#include <string.h>
#include <initializer_list>
#include <stdio.h>
uint8_t gfx_fb[8192];
static int cx=0,cy=0,cw=128,ch=128;
void gfx_setClip(int x,int y,int w,int h){cx=x;cy=y;cw=w;ch=h;}
void gfx_resetClip(){gfx_setClip(0,0,128,128);}
void gfx_clear(uint8_t c){memset(gfx_fb,c*17,8192);}
void gfx_pixel(int x,int y,uint8_t c){
 if(x<cx||x>=cx+cw||y<cy||y>=cy+ch||x<0||x>=128||y<0||y>=128)return;
 uint8_t &p=gfx_fb[y*64+x/2];
 if(x&1)p=(p&15)|(c*16);else p=(p&240)|c;
}
bool view::Cam::project(const fix::V3&,int32_t&,int32_t&,int32_t&) const {return false;}
#include "Invariants.h"
int main(){check();puts("PASS: stroke invariants under UBSan");}
