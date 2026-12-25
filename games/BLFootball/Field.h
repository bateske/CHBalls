// BLFootball: the field, the players, the cues and the camera.
//
// Flat top-down over the play's coordinates (Game.h): the offense attacks
// up the screen. The action view is 6.4 px a yard (20 yards across: big
// helmets, lots of grass).
#pragma once
#include <stdint.h>
#include "Game.h"

namespace field {

struct Look {
    uint8_t colour[2][3];          // helmet, jersey, trim: offense, defense
    uint8_t endColour[2];          // the offense's end zone (bottom), the far one
    const char *endName[2];
    int32_t los, toGain;           // lines to paint (0: none)
};

// A hit as the screens stage it: set at contact, played out by draw(). The
// flashes, the spark and the smash count rendered frames (a render can cover
// three ticks); the victim's shiver counts logic ticks (the hitstop).
struct Impact {
    int32_t x, y;                   // the spark: the two men's midpoint (world)
    int8_t v, h;                    // the victim and the hitter (-1: none)
    uint8_t flashV, hotV, flashH;   // WHITE frames on each, then HOT on a victim of ours
    uint8_t spark, r, c;            // spark frames left (3, 2, 1), its radius and colour
    uint8_t smash;                  // smash frames: 2 INVERT then NEG, 1 NEG
    uint8_t vib;                    // ticks the victim shivers along the knock,
    int8_t dx, dy;                  // a pixel along its main axis
};
extern Impact imp;

// The field remembers the play's slides until the next snap: two scuffs from
// where each began to about where it stops (a ring of the last 8; Screens
// clears it at setPlay).
struct Decal { int32_t x, y, ex, ey; };
extern Decal dec[8];
void decal(const fb::Man &m, int back);   // a slide through here at his velocity
// The TD spike: ticks since the scorer slammed the ball down (0: none); it
// bounces at his feet. Screens sets it at the touchdown, clears it at setPlay.
extern uint8_t spike;
// Ticks the end-zone walls strobe white after a scorer slams into one (Screens: 8).
extern uint8_t wallHit;

// The screen row the camera's aim sits on: 72 in play, lower on the title
// (the play under the title's band). Screens sets it in go().
extern uint8_t focus;
// The view turned 180 degrees about the camera (1: the human defends or
// receives a kick, so his side is always at the bottom). Screens sets it at
// setPlay. sx() and sy() and everything drawn are turned; the camera, its aim,
// lead and kick stay in the world (the kick: the unturned picture's axes).
extern uint8_t flip;
void aim(int32_t x, int32_t y, bool cut = false);
// Keep a man steady to the pixel against the screen (after aim(): it anchors on
// its own point); lead() also leads the camera by his velocity.
void anchor(const fb::Man &m);
void lead(const fb::Man &m);
// The camera's kick: an impulse (1/16 px a tick, screen axes, the picture
// moves that way) on a spring that thuds and wobbles back. It halves the lead.
void kick(int dx16, int dy16);
// Once a tick; glide: false on the play's frozen ticks (the camera holds with it).
void update(bool glide);
int sx(int32_t x);
int sy(int32_t y);
// The ball in the air: a tick's place on its trail (Screens' camera(), each
// tick of a pass or a kick; it restarts with the flight).
void track(const fb::Ball &b);
void draw(const fb::Play &p, const Look &look, uint32_t frame, bool live);
// A pose (Sprites.h, fr::) with its feet at (x, y), through a remap; flip: 0 or
// SPR_FLIP_H (left-facing: the _R pose mirrored about the feet). The upside-down
// tumble frames are poses of their own (fr::RECOIL_RV, fr::FLY_RV).
void pose(int x, int y, uint8_t id, const uint8_t *remap, uint8_t flip = 0, int scale = 256);
// A team's look: helmet, jersey and trim colours (and the skin) for the role colours.
const uint8_t *remap(const uint8_t *colours, uint8_t skin);
// Every colour to c (the flashes, ghosts and strobes); the result is shared scratch.
const uint8_t *solid(uint8_t c);
}
