// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls: a layered arcade hall behind the playing surface.
#pragma once
#include "View.h"

namespace stage {
// Paint before the world's floor grid and scene. Dither stays on the final
// pixel grid. Returns the finite wall/floor junction (0 in the overhead view).
int backdrop(const view::Cam &camera, uint32_t frame);
// Full-frame pass after a PLUM floor grid, before scenery. Thin toward edges
// and wall junction, restoring the backdrop beneath the skipped pixels.
void fadeGrid(int floorRow);
// Paint after the floor grid, before the game scene. Columns, lintels and
// light pools turn with the camera; only fixture indicators animate.
void walls(const view::Cam &camera, uint32_t frame, int floorRow);
}
