// BLGolf: the holes (Course.h).
#pragma GCC optimize("Os")
#include "Course.h"

// Kept graphics-free so the exact physics also runs in the host harness.
namespace card { bool hole(course::Hole &, uint8_t, uint8_t, uint32_t); }

namespace course {

const char *const TERRAIN_NAME[TERRAINS] = {"TEE", "FAIRWAY", "ROUGH", "BUNKER", "WATER", "TREES", "GREEN", "OUT"};

uint8_t selected = 0;
uint8_t pars[HOLES] = {4,3,5,4,4,3,5,4,4,4,5,3,4,4,5,4,3,4};

int32_t hyp(int32_t x, int32_t y) {
    x = fix::iabs(x); y = fix::iabs(y);
    uint8_t s = 0;
    while ((x | y) >= 32768) { x >>= 1; y >>= 1; s++; }
    return (int32_t)(fix::isqrt((uint32_t)(x * x + y * y)) << s);
}

uint16_t ang(int32_t y, int32_t x) {
    if (!x && !y) return 0;
    int32_t ax = fix::iabs(x), ay = fix::iabs(y);
    bool swap = ay > ax;
    int32_t n = swap ? ax : ay, d = swap ? ay : ax;
    while (d >= 32768) { n >>= 1; d >>= 1; }
    int32_t r = d ? n * 4096 / d : 0;                       // tan, Q12, 0..1
    // atan(r) ~ r pi/4 + 0.273 r (1 - r) radians
    int32_t a = r * 2 + ((2847 * ((r * (4096 - r)) >> 12)) >> 12);
    if (swap) a = 16384 - a;
    if (x < 0) a = 32768 - a;
    if (y < 0) a = 65536 - a;
    return (uint16_t)a;
}

int16_t totalPar(uint8_t first, uint8_t count) {
    int16_t p = 0;
    for (uint8_t i = first; i < first + count && i < HOLES; i++) p += pars[i];
    return p;
}

int32_t pathDist(const Hole &h, int32_t x, int32_t y, int32_t *along) {
    int32_t best = 0x7FFFFFFF, bs = 0, base = 0;
    for (uint8_t i = 0; i + 1 < h.np; i++) {
        int32_t ax = h.px[i], ay = h.py[i], dx = h.px[i + 1] - ax, dy = h.py[i + 1] - ay, l = h.seg[i];
        int32_t t = ((x - ax) * dx + (y - ay) * dy) / l;
        if (t < 0) t = 0;
        if (t > l) t = l;
        int32_t d = hyp(x - (ax + dx * t / l), y - (ay + dy * t / l));
        if (d < best) { best = d; bs = base + t; }
        base += l;
    }
    if (along) *along = bs;
    return best;
}

void pathPoint(const Hole &h, int32_t s, int32_t lat, int32_t &x, int32_t &y, uint16_t *dir) {
    uint8_t i = 0;
    while(i + 2 < h.np && s > h.seg[i]) s -= h.seg[i++];
    int32_t ax = h.px[i], ay = h.py[i], dx = h.px[i + 1] - ax, dy = h.py[i + 1] - ay, l = h.seg[i];
    // along the segment, then `lat` along its right normal (dy, -dx)
    x = ax + (dx * s + dy * lat) / l;
    y = ay + (dy * s - dx * lat) / l;
    if (dir) *dir = ang(dy, dx);
}

uint8_t terrain(const Hole &h, int32_t x, int32_t y) {
    if(x<h.x0 || y<h.y0 || x>h.x0+255*h.stepX || y>h.y0+255*h.stepY) return OUTSIDE;
    uint8_t result=ROUGH;
    for(uint8_t k=0;k<h.nr;) {
        bool inside=false;
        uint8_t material=h.rings[k].material;
        do {
            const Ring &r=h.rings[k];
            const Vertex *v=h.vertices+r.first;
            if(!(material&16) && x>=h.x0+r.minX*h.stepX && x<=h.x0+r.maxX*h.stepX &&
               y>=h.y0+r.minY*h.stepY && y<=h.y0+r.maxY*h.stepY)
            for(uint8_t i=0,j=r.count-1;i<r.count;j=i++) {
                int32_t ax=h.x0+v[j].x*h.stepX, ay=h.y0+v[j].y*h.stepY;
                int32_t bx=h.x0+v[i].x*h.stepX, by=h.y0+v[i].y*h.stepY;
                if((ay>y)!=(by>y) && x<ax+(bx-ax)*(y-ay)/(by-ay)) inside=!inside;
            }
            ++k;
        } while(k<h.nr && (h.rings[k].material&128));
        if(inside) result=material;
    }
    return result;
}

static int32_t gridHeight(const Hole &h,int32_t u,int32_t v) {
    const uint8_t *p=h.elevations+(v>>8)*9+(u>>8);
    int32_t fx=u&255,fy=v&255;
    // Match the renderer's top-left to bottom-right cell diagonal.
    int32_t z=p[0]*256;
    if(fx>=fy) z+=(p[1]-p[0])*fx+(p[10]-p[1])*fy;
    else z+=(p[10]-p[9])*fx+(p[9]-p[0])*fy;
    return h.heightBase+z*h.heightStep/256;
}

int32_t height(const Hole &h,int32_t x,int32_t y) {
    // Clamp only elevation, not material: the stream boundary remains an
    // explicit recovery edge, never an invented cliff.
    return gridHeight(h,fix::clamp((x-h.x0)*2048/(255*h.stepX),0,2047),
                        fix::clamp((y-h.y0)*2048/(255*h.stepY),0,2047));
}

fix::V3 vertex(const Hole &h,uint16_t i) {
    int32_t x=h.x0+h.vertices[i].x*h.stepX,y=h.y0+h.vertices[i].y*h.stepY;
    // Polygon vertices already lie on the known lattice. Avoid the two
    // variable divisions needed by a general world-coordinate query.
    int32_t u=h.vertices[i].x*2048/255,v=h.vertices[i].y*2048/255;
    return fix::V3{x,y,gridHeight(h,u==2048?2047:u,v==2048?2047:v)};
}

void make(Hole &h, uint8_t index, uint32_t windSeed) {
    if (index >= HOLES) index = 0;
    card::hole(h, selected, index, windSeed);
}

}  // namespace course
