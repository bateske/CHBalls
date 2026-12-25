#pragma once
#include <assert.h>
#include <string.h>
#include <initializer_list>
static uint8_t reference[8192];
static uint8_t pixel(int x,int y) { return (gfx_fb[y*64+x/2]>>((x&1)*4))&15; }
static void check() {
#if STROKE_QA_ISO
    // Walls and filled floor faces must agree whether drawn whole or split
    // at arbitrary world joints, through panning, zoom and all four headings.
    for(int yaw=8192;yaw<65536;yaw+=16384)for(int scale : {4000,4700,5101}) {
        view::Cam cam{};cam.cx=64;cam.cy=64;
        cam.pixelIso(fix::V3{1501,1733,60},scale,(uint16_t)yaw);
        gfx_clear(INK);
        view::line(cam,fix::V3{0,1700,0},fix::V3{3072,1700,0},WHITE);
        memcpy(reference,gfx_fb,8192);gfx_clear(INK);
        for(int x=0;x<3072;x+=384)
            view::line(cam,fix::V3{x,1700,0},fix::V3{x+384,1700,0},WHITE);
        assert(!memcmp(reference,gfx_fb,8192));
        gfx_clear(INK);
        fix::V3 q[4]={{0,1200,0},{3072,1200,0},{3072,2000,0},{0,2000,0}};
        view::poly(cam,q,4,WHITE);
        memcpy(reference,gfx_fb,8192);gfx_clear(INK);
        for(int x=0;x<3072;x+=384) {
            q[0].x=q[3].x=x;q[1].x=q[2].x=x+384;
            view::poly(cam,q,4,WHITE);
        }
        assert(!memcmp(reference,gfx_fb,8192));
    }
#endif
    for(uint8_t style : {stroke::SOLID,stroke::DOTS,stroke::DEPTH,stroke::REGULAR})
        for(int dy=-72;dy<=72;dy+=9) {
            gfx_clear(INK); stroke::line(-20,64-dy/2,145,64+dy/2,WHITE,style);
            memcpy(reference,gfx_fb,8192);
            gfx_clear(INK); stroke::line(145,64+dy/2,-20,64-dy/2,WHITE,style);
            assert(!memcmp(reference,gfx_fb,8192));
            gfx_clear(INK);gfx_setClip(24,24,72,72);
            stroke::line(-20,64-dy/2,145,64+dy/2,WHITE,style);
            gfx_resetClip();
            for(int y=0;y<128;++y)for(int x=0;x<128;++x) {
                uint8_t expected=x>=24&&x<96&&y>=24&&y<96 ? (reference[y*64+x/2]>>((x&1)*4))&15 : INK;
                assert(pixel(x,y)==expected);
            }
        }
    // Every interior 2px run repeats exactly, for both signs and octants.
    for(int steep=0;steep<2;++steep)for(int sign=-1;sign<=1;sign+=2) {
        gfx_clear(INK);
        stroke::line(steep?64:8,steep?8:64,steep?64+sign*45:99,steep?99:64+sign*45,WHITE,stroke::REGULAR);
        for(int i=12;i<95;++i)for(int j=10;j<116;++j)
            if(pixel(steep?j:i,steep?i:j)==WHITE)
                assert(pixel(steep?j+sign:i+2,steep?i+2:j+sign)==WHITE);
    }
    gfx_clear(INK); stroke::Dots whole(8*16,10*16);whole.to(104*16,58*16,WHITE);
    memcpy(reference,gfx_fb,8192);
    gfx_clear(INK);stroke::Dots pieces(8*16,10*16);
    for(int x=10;x<=104;x+=2)pieces.to(x*16,(10+(x-8)/2)*16,WHITE);
    assert(!memcmp(reference,gfx_fb,8192));
    for(int x=12;x<=104;x+=4)assert(pixel(x,10+(x-8)/2)==WHITE);
    // Huge offscreen spans still have a bounded dominant-axis loop.
    stroke::line(-32768,-32768,32767,32767,WHITE,stroke::DEPTH);
    stroke::line(-32768,32767,32767,-32768,WHITE,stroke::REGULAR);
}
