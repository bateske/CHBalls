// Make a TAS's inputs finish a BLMarble course.
//
// The run is a list of engine pads (P_ bits), one a tick, each remembering
// which TAS frame it came from (-1: an edit). Replay; where the marble is lost
// or stalls, try edits a little before that point and keep the best:
//   - move the next switch between two inputs (-24..24 ticks)
//   - hold one input for a moment (6..40 ticks)
//   - let the autopilot drive for a while (60..240 ticks), then go back to the
//     TAS's inputs at whatever TAS frame carries on best (a re-alignment)
// Reports how much of the finished run is the TAS's own input.
//
//   tasfix COURSE PADS START OUT.bin [MAXTICKS]   (env MAXFIX, QUIET, BFSDBG)
// Out: engine pads, one a tick (Screens' replay format).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include "Course.h"
using namespace course;

static std::vector<uint8_t> tas;        // the TAS's controller bytes
static int16_t distTo[128][128];

static uint8_t mapPad(uint8_t b) {
    uint8_t p = 0;
    if (b & 1) p |= P_PX | P_NY;
    if (b & 2) p |= P_PY | P_NX;
    if (b & 4) p |= P_PX | P_PY;
    if (b & 8) p |= P_NX | P_NY;
    if (b & 128) p |= P_TURBO;
    return p;
}
static uint8_t tasPad(int f) { return f >= 0 && f < (int)tas.size() ? mapPad(tas[f]) : 0; }

static void bfs(const Game &g) {
    static int32_t H[128][128];
    static bool ok[128][128];
    std::vector<std::pair<int, int>> q;
    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++) {
            Floor f;
            distTo[y][x] = -1;
            ok[y][x] = floorAt(g, (x * 8 + 4) * 256, (y * 8 + 4) * 256, f);
            H[y][x] = ok[y][x] ? f.h >> 8 : 0;
            if (ok[y][x] && f.sp != 0xFF && (f.sp >> 5) == SP_RETRACT) {
                // a retracting segment: its raised geometry
                Slab s;
                slab(g, f.slab, s);
                H[y][x] = s.h0 + (s.sx * (x * 8 + 4 - s.x0 * 8) + s.sy * (y * 8 + 4 - s.y0 * 8)) / 8;
            }
            if (ok[y][x] && f.mat == MT_GOAL) { distTo[y][x] = 0; q.push_back({x, y}); }
        }
    std::vector<std::pair<std::pair<int, int>, std::pair<int, int>>> jumps;
    for (int w = 0; w + 1 < g.L->nroute; w++) {
        uint8_t room = (uint8_t)((g.L->route[w * 2] >> 7) | (g.L->route[w * 2 + 1] >> 7) << 1);
        if (room == 3)
            jumps.push_back({{routeX(g, w) >> 3, routeY(g, w) >> 3}, {routeX(g, w + 1) >> 3, routeY(g, w + 1) >> 3}});
    }
    for (size_t i = 0; i < q.size(); i++) {
        int x = q[i].first, y = q[i].second;
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto &d : D) {
            int px = x + d[0], py = y + d[1];
            if (px < 0 || py < 0 || px > 127 || py > 127 || !ok[py][px] || distTo[py][px] >= 0) continue;
            if (H[y][x] - H[py][px] > 8 || H[py][px] - H[y][x] > 20) continue;
            distTo[py][px] = (int16_t)(distTo[y][x] + 1);
            q.push_back({px, py});
        }
        for (auto &j : jumps)
            if (j.second.first == x && j.second.second == y) {
                int px = j.first.first, py = j.first.second;
                if (distTo[py][px] < 0) { distTo[py][px] = (int16_t)(distTo[y][x] + 1); q.push_back({px, py}); }
            }
    }
}

static int distOf(const Game &g) {
    const Marble &m = g.m[YOU];
    if (m.state != M_PLAY || !m.ground) return -1;
    int cx = px(g, YOU) >> 3, cy = py(g, YOU) >> 3;
    if (cx < 0 || cy < 0 || cx > 127 || cy > 127) return -1;
    return distTo[cy][cx];
}

// A run: pads and where each came from.
struct Run { std::vector<uint8_t> pad; std::vector<int> src; };

static uint8_t padAt(const Run &r, int t) { return t < (int)r.pad.size() ? r.pad[t] : 0; }

enum Why { W_DONE, W_LOST, W_STALL, W_END };
struct Outcome { Why why; int failTick; int best; int bestTick; int lastGround; };
static const int STALL = 300;

static bool lostNow(const Game &g) {
    for (uint8_t i = 0; i < g.nev; i++)
        if (g.ev[i].type == E_LOST && g.ev[i].who == YOU) return true;
    return false;
}

static Outcome sim(const Game &s, int t0, int t1, const Run &R, std::vector<Game> *snaps, int best0, int bestTick0) {
    static Game g;
    g = s;
    Outcome o = {W_END, t1, best0, bestTick0, t0};
    for (int t = t0; t < t1; t++) {
        if (snaps) {
            if ((int)snaps->size() <= t) snaps->resize(t + 1);
            (*snaps)[t] = g;
        }
        tick(g, padAt(R, t));
        if (g.m[YOU].ground && g.m[YOU].state == M_PLAY) o.lastGround = t;
        int d = distOf(g);
        if (d >= 0 && d < o.best) { o.best = d; o.bestTick = t; }
        if (g.m[YOU].state == M_DONE) { o.why = W_DONE; o.failTick = t; o.best = 0; return o; }
        if (lostNow(g)) { o.why = W_LOST; o.failTick = t; return o; }
        if (t - o.bestTick > STALL) { o.why = W_STALL; o.failTick = o.bestTick; return o; }
    }
    return o;
}

// The autopilot drives from snapshot s at tick t0 for L ticks: its pads into R.
static bool autopilot(const Game &s, int t0, int L, Run &R) {
    static Game g;
    g = s;
    for (int t = t0; t < t0 + L; t++) {
        uint8_t p = aiPad(g, YOU, 255);
        if ((int)R.pad.size() <= t) { R.pad.resize(t + 1, 0); R.src.resize(t + 1, -1); }
        R.pad[t] = p;
        R.src[t] = -1;
        tick(g, p);
        if (lostNow(g)) return false;
        if (g.m[YOU].state == M_DONE) return true;
    }
    return true;
}

// From tick t on, the TAS's frames from f on.
static void tasFrom(Run &R, int t, int f, int len) {
    R.pad.resize(t + len);
    R.src.resize(t + len);
    for (int k = 0; k < len; k++) { R.pad[t + k] = tasPad(f + k); R.src[t + k] = f + k; }
}

int main(int argc, char **argv) {
    int level = atoi(argv[1]);
    FILE *fp = fopen(argv[2], "rb");
    for (int c; (c = fgetc(fp)) != EOF;) tas.push_back((uint8_t)c);
    fclose(fp);
    int start = atoi(argv[3]);
    const char *out = argv[4];
    int maxTicks = argc > 5 ? atoi(argv[5]) : 7000;
    int maxFix = getenv("MAXFIX") ? atoi(getenv("MAXFIX")) : 400;
    bool verbose = !getenv("QUIET");
    static Game g0;
    load(g0, (uint8_t)level);
    bfs(g0);
    if (getenv("BFSDBG")) {
        for (int w = 0; w < g0.L->nroute; w++) {
            int x = routeX(g0, w), y = routeY(g0, w);
            uint8_t room = (uint8_t)((g0.L->route[w * 2] >> 7) | (g0.L->route[w * 2 + 1] >> 7) << 1);
            Floor f;
            bool on = floorAt(g0, x * 256, y * 256, f);
            printf("%2d (%3d,%3d) h %4d room %d dist %d\n", w, x, y, on ? (int)(f.h >> 8) : -999, room, distTo[y >> 3][x >> 3]);
        }
        return 0;
    }
    Run R;
    tasFrom(R, 0, start, maxTicks);
    std::vector<Game> snaps;
    std::vector<int> bestAt(maxTicks + 1, 9999), bestTickAt(maxTicks + 1, 0);
    int fixes = 0, from = 0, rawFail = -1, aiTicks = 0, lastTf = -1, repeats = 0;
    Outcome o;
    for (;;) {
        o = sim(from ? snaps[from] : g0, from, maxTicks, R, &snaps, from ? bestAt[from] : 9999,
                from ? bestTickAt[from] : 0);
        {
            int b = from ? bestAt[from] : 9999, bt = from ? bestTickAt[from] : 0;
            for (int t = from; t < (int)snaps.size() && t <= o.failTick; t++) {
                bestAt[t] = b; bestTickAt[t] = bt;
                int d = distOf(snaps[t]);
                if (d >= 0 && d < b) { b = d; bt = t; }
            }
        }
        if (rawFail < 0) rawFail = o.why == W_DONE ? -2 : o.failTick;
        if (o.why == W_DONE || o.why == W_END || fixes >= maxFix) break;
        int tf = o.why == W_LOST ? o.lastGround : o.failTick;
        if (verbose) printf("  fail (%s) at %d (dist %d): ", o.why == W_LOST ? "lost" : "stall", o.failTick, o.best);
        struct Cand { long long score; int ws; Run R; int changed; bool ai; };
        Cand best = {-(1LL << 62), 0, {}, 0, false};
        const int H = 240;
        auto consider = [&](const Run &e, int ws, int changed, bool ai) {
            Outcome c = sim(snaps[ws], ws, std::min(maxTicks, tf + H), e, nullptr, bestAt[ws], bestTickAt[ws]);
            long long score;
            if (c.why == W_DONE) score = (1LL << 40) - c.failTick * 64LL - changed;
            else if (c.why == W_END && (o.why != W_STALL || c.best < o.best))
                score = (1LL << 30) - (long long)c.best * 4096 - changed;
            else if (c.why == W_END) score = -(1LL << 30) + (long long)(tf + H) * 4096 - changed;
            else score = -((1LL << 30) - (long long)c.failTick * 4096) - (long long)c.best * 16 - changed;
            if (c.why != W_DONE && c.why != W_END && c.failTick <= tf + 20) score -= 1LL << 40;
            if (score > best.score) best = {score, ws, e, changed, ai};
        };
        for (int W = 120; W <= 480 && best.score < (1LL << 29); W *= 2) {
            for (int ws = tf - 4; ws >= tf - W && ws >= 0; ws -= 4) {
                // move the next switch
                int j = ws;
                while (j < maxTicks - 1 && R.pad[j] == R.pad[ws]) j++;
                for (int dl = -24; dl <= 24; dl += 3) {
                    if (!dl) continue;
                    Run e = R;
                    int ch = 0;
                    if (dl > 0) for (int k = j; k < j + dl && k < maxTicks; k++) { e.pad[k] = R.pad[ws]; e.src[k] = -1; ch++; }
                    else for (int k = j + dl; k < j; k++) if (k >= ws) { e.pad[k] = R.pad[j]; e.src[k] = -1; ch++; }
                    consider(e, ws, ch, false);
                }
                // hold an input
                static const uint8_t IN[10] = {0x81, 0x82, 0x84, 0x88, 0x85, 0x89, 0x86, 0x8A, 0x80, 0x00};
                for (int L : {6, 12, 24, 40})
                    for (uint8_t c : IN) {
                        Run e = R;
                        for (int k = ws; k < ws + L && k < maxTicks; k++) { e.pad[k] = mapPad(c); e.src[k] = -1; }
                        consider(e, ws, L, false);
                    }
            }
        }
        // nudges that carry the run well past the failure are kept; else
        // (or when this failure came back) the autopilot may take a turn
        bool again = tf == lastTf;
        repeats = again ? repeats + 1 : 0;
        lastTf = tf;
        if (repeats > 8) { if (verbose) printf("stuck\n"); break; }
        long long pastIt = -((1LL << 30) - (long long)(tf + 60) * 4096);
        if (again) best = {-(1LL << 62), 0, {}, 0, false};
        if (best.score < pastIt || again) {
            // the autopilot for a while, then the TAS again, re-aligned
            for (int ws = tf - 8; ws >= tf - 240 * (1 + repeats) && ws >= 0; ws -= 16)
                for (int L : {60, 120, 240, 480}) {
                    Run e = R;
                    if (!autopilot(snaps[ws], ws, L, e)) continue;
                    int f0 = R.src[std::min(ws + L, (int)R.src.size() - 1)];
                    if (f0 < 0) f0 = start + ws + L;
                    for (int k = -240; k <= 240; k += 8) {
                        Run e2 = e;
                        tasFrom(e2, ws + L, f0 + k, maxTicks - (ws + L));
                        consider(e2, ws, L + 1000, true);
                    }
                }
        }
        if (best.R.pad.empty()) { if (verbose) printf("no fix\n"); break; }
        if (verbose) printf("%s at %d (%d, score %lld)\n", best.ai ? "autopilot" : "nudged", best.ws, best.changed, best.score);
        if (best.ai) aiTicks += best.changed - 1000;
        R = best.R;
        from = best.ws;
        snaps.resize(from + 1);
        fixes++;
    }
    int end = o.why == W_DONE ? o.failTick + 1 : (int)snaps.size();
    int same = 0;
    for (int t = 0; t < end; t++) same += R.src[t] >= 0 && R.pad[t] == tasPad(R.src[t]);
    printf("course %d start %d: %s at tick %d, dist %d, raw TAS first failure %d, %d fixes, %d autopilot ticks, "
           "%d of %d ticks the TAS's (%.1f%%)\n",
           level, start, o.why == W_DONE ? "DONE" : "NOT DONE", o.failTick, o.best, rawFail, fixes, aiTicks, same, end,
           100.0 * same / (end ? end : 1));
    if (o.why == W_DONE) {
        FILE *fo = fopen(out, "wb");
        fwrite(R.pad.data(), 1, end, fo);
        fclose(fo);
    }
    return o.why == W_DONE ? 0 : 1;
}
