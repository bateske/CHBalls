#pragma once
#include <stdint.h>
enum {INK=0,WHITE=1};
extern uint8_t gfx_fb[8192];
void gfx_pixel(int,int,uint8_t);
void gfx_clear(uint8_t);
void gfx_setClip(int,int,int,int);
void gfx_resetClip();
