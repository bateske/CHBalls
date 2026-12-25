// GENERATED from libraries/CHBalls/src by tools/kit.py: edit the library, then `python tools/kit.py sync`.
// CHBalls: venue depth, adapted from CHProcGen's layered scenery practice.
#pragma GCC optimize("Os")
#include "Stage.h"
#include "Neon.h"
#include "BallFeatures.h"

namespace stage {

int backdrop(const view::Cam &c, uint32_t frame) {
    // At infinity, camera pitch alone determines the horizon. Avoid a far
    // world point and its 64-bit divisions in this once-per-frame backdrop.
    int32_t sn = fix::sin16(c.pitch), cs = fix::cos16(c.pitch);
    int hy = c.ortho || cs <= 0 ? 0 :
        (int)fix::clamp(c.cy - sn * c.focal / cs, 0, 128);
    gfx_fillRect(0, 0, 128, 128, INK);

    // This is a finite room: its wall meets the floor below the optical
    // horizon, even in the low cue cameras where infinity is offscreen.
    if (!c.ortho && hy < 40) hy = 40;

    // Solid tonal masses with short checker transitions, never a shimmering
    // noise wash. The near floor falls back to ink so the table keeps focus.
    int y = hy > 22 ? hy - 22 : 0;
    dither(0, y, 128, hy - y, NIGHT, 0);
    y = hy > 14 ? hy - 14 : 0;
    gfx_fillRect(0, y, 128, hy - y, NIGHT);
    gfx_fillRect(0, hy, 128, 8, NIGHT);
    dither(0, hy + 8, 128, 24, NIGHT, 0);
    return hy;
}

void fadeGrid(int hy) {
#if CHBALLS_GRID_FADE
    // The backdrop owns the full framebuffer. Visit packed pairs only in
    // the fade bands, skipping the solid centre; no per-pixel API calls.
    int top, rows;                          // rows a game keeps out of the clip are covered later
    gfx_getClip(nullptr, &top, nullptr, &rows);
    for(int y=hy;y<top+rows;++y) for(int b=0;b<64;++b) {
        if(b==12 && y>=hy+24)b=52;
        uint8_t &p=gfx_fb[y*64+b];
        if((p&15)!=PLUM && (p>>4)!=PLUM)continue;
        int edge=b<32 ? b : 63-b;
        if((y-hy)/2<edge)edge=(y-hy)/2;
        int level=edge/4;
        if(level>=3)continue;
        int phase=(2*b+3*y)&3;
        if((p&15)==PLUM && phase>level) {
            uint8_t bg=y<hy+8 || (y<hy+32 && !(y&1)) ? NIGHT : INK;
            p=(p&240)|bg;
        }
        if((p>>4)==PLUM && ((phase+1)&3)>level) {
            uint8_t bg=y<hy+8 || (y<hy+32 && (y&1)) ? NIGHT : INK;
            p=(p&15)|(bg*16);
        }
    }
#endif
}

void walls(const view::Cam &c, uint32_t frame, int hy) {
    fadeGrid(hy);
    // A colonnade rather than isolated marks: deep pillar reveals support
    // a continuous lintel. Light spills out in broad, quiet floor wedges.
    // The room rotates with the view; its texture never scrolls with time.
    if (hy > 8) {
        // Paint after the floor grid so its far lines disappear behind the
        // wall. This avoids linking a second raster clipping implementation.
        gfx_fillRect(0, 0, 128, hy, NIGHT);
        int phase = (c.yaw >> 8) & 63;
        for (int x = -64 + phase; x < 128; x += 64) {
            int16_t beam[6] = {(int16_t)(x + 24), (int16_t)(hy - 20),
                (int16_t)(x - 12), (int16_t)(hy + 56),
                (int16_t)(x + 60), (int16_t)(hy + 56)};
            for (auto &v : beam) v *= 16;   // fill takes 1/16-pixel vertices
            view::fill(beam, 3, NIGHT, 0);
            gfx_fillRect(x, hy - 34, 10, 34, PLUM);
            gfx_fillRect(x + 3, hy - 32, 7, 32, INK);
            gfx_hline(x + 10, hy - 26, 46, PLUM);
            gfx_line(x + 10, hy - 24, x + 54, hy - 5, NIGHT);
            gfx_hline(x + 18, hy - 21, 25, PLUM);
            gfx_hline(x + 19, hy - 20, 23, VIOLET);
            // One slow indicator per fixture; the architecture stays still.
            gfx_hline(x + 20 + ((frame / 32) & 3) * 5, hy - 20, 3, CHROME);
            gfx_hline(x + 13, hy - 3, 41, PLUM);
        }
        gfx_hline(0, hy - 1, 128, PLUM);
    }
}

} // namespace stage
