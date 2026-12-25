// Required, versioned Golf content pack. Reads happen only at transitions.
#pragma once
#include <stdint.h>
#include "Course.h"
namespace card {
struct Opponent {
    char name[8];
    uint8_t colour, accent, home, power, nerve, skill[3], reserved[16];
};
bool begin();
bool ready();
uint8_t error();
uint8_t count();
bool select(uint8_t course);
const char *courseName();
void palette();
bool hole(course::Hole &, uint8_t course, uint8_t index, uint32_t windSeed);
const Opponent &opponent(uint8_t id);
const char *bark(uint8_t id, uint8_t moment, uint8_t variant);
void portrait(uint8_t id, int x, int y, uint8_t face, int scale=256);
bool title(uint8_t sectors = 16);       // the title picture, or its first rows (8 to a sector)
bool postcard();
void sky(int horizon, uint16_t yaw,uint32_t frame);
void tree(int x,int y,int width,int height,uint8_t variant,uint32_t frame);
}
