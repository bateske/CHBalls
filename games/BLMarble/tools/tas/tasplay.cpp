// Replay pads through BLMarble's engine (the TAS's, or a repaired run's).
//
//   tasplay COURSE PADS START TICKS            one run: a summary line
//   tasplay COURSE PADS START TICKS trace      ... and a line every tick
//   tasplay COURSE PADS scan FROM TO TICKS     every start in [FROM, TO): the best ones
//
// Pads: one byte a frame, the original's layout (R1 L2 D4 U8 Start16 Select32
// B64 A128), mapped through the default (90-degree) control mode; with
// ENGINE=1, the engine's own P_ bits (tasfix's output). MODE=1: the
// alternate (45-degree) mapping. AT="x y": start the marble there.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include "Course.h"
using namespace course;

static std::vector<uint8_t> pads;
static int16_t distTo[128][128];        // cells to the goal (BFS), -1 unreachable

static int mode = 0;     // 0 the default (90-degree) mapping, 1 the alternate (45-degree)
static bool engine = getenv("ENGINE") != nullptr;   // the pads are the engine's already
static uint8_t mapPad(uint8_t b) {
    uint8_t p = 0;
    if (engine) return b & 31;
    if (mode) {
        if (b & 1) p |= P_PX;
        if (b & 2) p |= P_NX;
        if (b & 4) p |= P_PY;
        if (b & 8) p |= P_NY;
        if (b & 128) p |= P_TURBO;
        return p;
    }
    if (b & 1) p |= P_PX | P_NY;
    if (b & 2) p |= P_PY | P_NX;
    if (b & 4) p |= P_PX | P_PY;
    if (b & 8) p |= P_NX | P_NY;
    if (b & 128) p |= P_TURBO;
    return p;
}

static bool cellH(const Game &g, int cx, int cy, int32_t &h, uint8_t &mat) {
    Floor f;
    if (!floorAt(g, (cx * 8 + 4) * 256, (cy * 8 + 4) * 256, f)) return false;
    h = f.h >> 8;
    mat = f.mat;
    return true;
}

static void bfs(const Game &g) {
    static int32_t H[128][128];
    static bool ok[128][128];
    std::vector<std::pair<int, int>> q;
    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++) {
            uint8_t mat;
            distTo[y][x] = -1;
            ok[y][x] = cellH(g, x, y, H[y][x], mat);
            if (ok[y][x] && mat == MT_GOAL) { distTo[y][x] = 0; q.push_back({x, y}); }
        }
    // backwards: a cell reaches its neighbour n if n is not more than 8 above it
    for (size_t i = 0; i < q.size(); i++) {
        int x = q[i].first, y = q[i].second;
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto &d : D) {
            int px = x + d[0], py = y + d[1];
            if (px < 0 || py < 0 || px > 127 || py > 127 || !ok[py][px] || distTo[py][px] >= 0) continue;
            if (H[y][x] - H[py][px] > 8) continue;
            distTo[py][px] = (int16_t)(distTo[y][x] + 1);
            q.push_back({px, py});
        }
    }
}

struct Result { int start, best, bestTick, lost, firstLost, done, ticks; };

static Result run(int level, int start, int ticks, bool trace) {
    static Game g;
    load(g, (uint8_t)level);
    if (getenv("AT")) {        // start elsewhere: AT="x y"
        int ax = 0, ay = 0;
        sscanf(getenv("AT"), "%d %d", &ax, &ay);
        Floor f;
        floorAt(g, ax * 256, ay * 256, f);
        g.m[YOU].x = ax * 256; g.m[YOU].y = ay * 256; g.m[YOU].h = f.h;
    }
    Result r = {start, 9999, 0, 0, -1, -1, 0};
    for (int t = 0; t < ticks; t++) {
        int f = start + t;
        uint8_t b = f >= 0 && f < (int)pads.size() ? pads[f] : 0;
        tick(g, mapPad(b));
        const Marble &m = g.m[YOU];
        int cx = px(g, YOU) >> 3, cy = py(g, YOU) >> 3;
        if (m.state == M_PLAY && m.ground && cx >= 0 && cy >= 0 && cx < 128 && cy < 128 && distTo[cy][cx] >= 0 &&
            distTo[cy][cx] < r.best) {
            r.best = distTo[cy][cx];
            r.bestTick = t;
        }
        for (uint8_t i = 0; i < g.nev; i++)
            if (g.ev[i].type == E_LOST && g.ev[i].who == YOU) {
                r.lost++;
                if (r.firstLost < 0) r.firstLost = t;
                if (trace) printf("LOST %d at %d (%d,%d,%d)\n", g.ev[i].arg, t, g.ev[i].x, g.ev[i].y, g.ev[i].h);
            }
        if (trace)
            printf("%5d f%5d b%02x x%4d y%4d h%5d st%2d vx%5d vy%5d gr%d d%3d\n", t, f, b, px(g, YOU), py(g, YOU), pz(g, YOU),
                   m.state, m.vx * (m.neg & 1 ? -1 : 1), m.vy * (m.neg & 2 ? -1 : 1), m.ground,
                   cx >= 0 && cy >= 0 && cx < 128 && cy < 128 ? distTo[cy][cx] : -1);
        if (m.state == M_DONE) { r.done = t; r.best = 0; break; }
        if (!trace && r.firstLost >= 0) break;          // scans: up to the first loss
        r.ticks = t;
    }
    return r;
}

int main(int argc, char **argv) {
    int level = atoi(argv[1]);
    if (getenv("MODE")) mode = atoi(getenv("MODE"));
    FILE *fp = fopen(argv[2], "rb");
    int c;
    while ((c = fgetc(fp)) != EOF) pads.push_back((uint8_t)c);
    fclose(fp);
    static Game g0;
    load(g0, (uint8_t)level);
    bfs(g0);
    if (!strcmp(argv[3], "scan")) {
        int from = atoi(argv[4]), to = atoi(argv[5]), ticks = atoi(argv[6]);
        std::vector<Result> rs;
        for (int s = from; s < to; s++) rs.push_back(run(level, s, ticks, false));
        std::sort(rs.begin(), rs.end(), [](const Result &a, const Result &b) {
            if ((a.done >= 0) != (b.done >= 0)) return a.done >= 0;
            if (a.best != b.best) return a.best < b.best;
            return a.bestTick < b.bestTick;
        });
        for (int i = 0; i < 12 && i < (int)rs.size(); i++)
            printf("start %5d: best %3d at %4d, first loss %5d, done %5d\n", rs[i].start, rs[i].best, rs[i].bestTick,
                   rs[i].firstLost, rs[i].done);
        return 0;
    }
    int start = atoi(argv[3]), ticks = atoi(argv[4]);
    bool trace = argc > 5;
    Result r = run(level, start, ticks, trace);
    printf("course %d start %d: best %d at %d, lost %d (first %d), done %d\n", level, start, r.best, r.bestTick, r.lost,
           r.firstLost, r.done);
    return 0;
}
