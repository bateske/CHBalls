// Full-screen SD sprite playfield and a half-size table-browser preview.
#pragma once
#include "Camera.h"
namespace board {
void topCam(Camera &c);
void clearTrails();
void sampleTrails(const pin::Game &g);
void draw(const Camera &c, const pin::Game &g, uint32_t frame);
void drawFlippers(const Camera &c, const pin::Game &g);
void drawBalls(const Camera &c, const pin::Game &g);
uint8_t modeColour(uint8_t mode);
bool screenOf(const Camera &c, int32_t x, int32_t y, int32_t z, int &sx, int &sy);
}
