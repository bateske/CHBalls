#pragma once
#include <stdint.h>
namespace card {
bool begin(uint8_t stableId=1);
bool select(uint8_t index);
bool ready();
uint8_t error(); // 1 no card or a read failed, 2 a damaged or different pack, 3 no PNSILVER.DAT
uint8_t count();
uint8_t index();
uint8_t rating(); // tenths out of ten; consult ratingKind() for unrated zero
uint8_t ratingKind(); // 0 unreviewed, 1 reviewed, 2 test fixture
bool hasCover();
void drawCover(int x,int y); // 56x56 pixels, streamed through graphics scratch
bool hasStrategy();
void drawTitle();
void drawStrategy(); // host-antialiased 64x128 map, streamed from SD9
bool hasArt();
// Full view: 128x128 window into 128x256 pixels; top is clamped to 0..128.
// Overview: 64x128 at (0,0). Reads checked SD sectors into graphics scratch.
void drawPlayfield(int cameraTop,bool overview=false);
void drawForeground(int cameraTop,bool overview=false);
// Stored pixels only. Anchor and dimensions come from the validated atlas.
void drawSprite(uint8_t slot,int x,int y);
void drawDrop(uint8_t index,int x,int y,bool flash);
// SD10 native animation poses. False only when an older pack needs its legacy renderer.
bool drawFlipper(uint8_t index,int x,int y,int16_t angle,bool overview=false);
void palette(uint8_t variant);
}
