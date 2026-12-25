"""Check the kit's fast painting, pixel for pixel, against plain versions.

    python tools/tests/pixels.py

view::fill() must paint exactly what CHGame's fillConvex() does (random
polygons: tiny, huge, folded, off the screen, under any clip rectangle, solid
and dithered), and hud::logo() the lettering, its ink edge, tube and shadow as
a pixel-by-pixel version of the same rules does, for every game's Logo.h.
Builds for the PC with the simulator's framebuffer, under UBSan (`python -m
ziglang c++`, or $CXX); shifts are left out, for fillConvex()'s own.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHGAME = Path(os.environ.get("CHGAME_REPO", ROOT.parent / "CHGame"))
LIB = CHGAME / "platform/board/arduino/CHGame/libraries"
KIT = Path(os.environ.get("CHBALLS_KIT", ROOT / "libraries/CHBalls/src"))
GAMES = Path(os.environ.get("CHBALLS_LOGOS", ROOT / "games"))
TEST = r'''
#include <CHGame.h>
#include <stdio.h>
#include <string.h>
#include "View.h"
#include "Hud.h"
#include "Neon.h"
#include "logos.h"
void setup() {}
void loop() {}
static uint64_t s = 88172645463325252ull;
static uint32_t rnd() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
static int in(int a, int b) { return a + (int)(rnd() % (uint32_t)(b - a + 1)); }
static uint8_t was[GFX_FB_BYTES], want[GFX_FB_BYTES];
static void noise() { for (auto &b : was) b = (uint8_t)rnd(); }
static void put(int x, int y, int c) {
    if ((unsigned)x > 127 || (unsigned)y > 127) return;
    uint8_t &q = want[y * 64 + (x >> 1)];
    q = x & 1 ? (uint8_t)((q & 15) | c << 4) : (uint8_t)((q & 240) | c);
}
static bool face(const uint8_t *full, int w, int h, int x, int y) {
    return x >= 0 && y >= 0 && x < w && y < h && (full[y * 16 + (x >> 3)] >> (x & 7) & 1);
}

int main() {
    long bad = 0, n = 0;
    for (long i = 0; i < 400000; i++) {
        int16_t xy[32];
        uint8_t k = (uint8_t)in(3, i % 9 ? 8 : 16);
        int kind = in(0, 5), cx = in(-300, 2350), cy = in(-300, 2350), r = kind == 0 ? 20 : kind == 1 ? 120 : kind == 2 ? 600 : kind == 3 ? 2500 : 12000;
        for (int j = 0; j < k; j++) {
            xy[j * 2] = (int16_t)(cx + in(-r, r)); xy[j * 2 + 1] = (int16_t)(cy + in(-r, r));
            if (kind == 5 && j && in(0, 2) == 0) { xy[j * 2 + 1] = xy[j * 2 - 1]; }        // level edges
        }
        uint8_t c = (uint8_t)in(0, 15);
        int d = in(-1, 1);
        if (in(0, 3) == 0) gfx_setClip(in(-20, 120), in(-20, 120), in(0, 140), in(0, 140)); else gfx_resetClip();
        if (i % 50 == 0) noise();
        memcpy(gfx_fb, was, sizeof was); fillConvex(xy, k, c, d); memcpy(want, gfx_fb, sizeof want);
        memcpy(gfx_fb, was, sizeof was); view::fill(xy, k, c, d);
        n++;
        if (memcmp(want, gfx_fb, sizeof want) && bad++ < 5) printf("fill: case %ld differs (%d corners, dither %d)\n", i, k, d);
    }
    gfx_resetClip();
    printf("view::fill: %ld polygons, %ld wrong\n", n, bad);
    long lbad = 0, ln = 0;
    for (const uint8_t *art : LOGOS) {
        const uint8_t *p = art;
        int w = *p++, h = *p++;
        uint8_t full[40 * 16] = {0};
        for (int y = 0; y < h; y++) {
            if (y) memcpy(full + y * 16, full + y * 16 - 16, 16);
            int map = p[0] << 8 | p[1]; p += 2;
            for (int b = 0; b < 16; b++) if (map & 0x8000 >> b) full[y * 16 + b] = *p++;
        }
        for (int i = 0; i < 400; i++) {
            int cx = i < 100 ? 64 : in(-10, 138), y0 = i < 100 ? i : in(-45, 140), x0 = cx - w / 2;
            noise(); memcpy(want, was, sizeof was);
            for (int y = -3; y < h + 4; y++) for (int x = -3; x < w + 4; x++) {
                bool ink = false, tube = false, shade = false;
                for (int v = -2; v <= 2; v++) for (int u = -2; u <= 2; u++) {
                    bool f = face(full, w, h, x + u, y + v);
                    if (u >= -1 && u <= 1 && v >= -1 && v <= 1) ink |= f;
                    tube |= f; shade |= face(full, w, h, x + u - 1, y + v - 1);
                }
                if (face(full, w, h, x, y)) put(x0 + x, y0 + y, y * 5 < h ? WHITE : y * 10 < h * 7 ? AQUA : VIOLET);
                else if (ink) put(x0 + x, y0 + y, INK);
                else if (tube) put(x0 + x, y0 + y, FX_A);
                else if (shade) put(x0 + x, y0 + y, INK);
            }
            memcpy(gfx_fb, was, sizeof was); hud::logo(art, cx, y0);
            ln++;
            if (memcmp(want, gfx_fb, sizeof want) && lbad++ < 5) printf("logo %dx%d at %d, %d differs\n", w, h, cx, y0);
        }
    }
    printf("hud::logo: %ld drawings, %ld wrong\n", ln, lbad);
    return bad || lbad ? 1 : 0;
}
'''


def main():
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / "pixels.cpp").write_text(TEST, encoding="utf-8")
        names, text = [], "#include <stdint.h>\n"
        for i, path in enumerate(sorted(GAMES.glob("*/Logo.h"))):
            body = re.sub(r"^#.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
            text += f"namespace g{i} {{ {body} }}\n"
            names += [f"g{i}::{n}" for n in re.findall(r"uint8_t (LOGO\w*)\[", body)]
        (tmp / "logos.h").write_text(text + f"static const uint8_t *const LOGOS[] = {{ {', '.join(names)} }};\n", encoding="utf-8")
        host = CHGAME / "tools/chsim/host"
        src = [tmp / "pixels.cpp", *KIT.glob("*.cpp"), *(LIB / "CHGame/src").rglob("*.cpp"), host / "chgfx_host.cpp", host / "main.cpp"]
        src += [p for p in (LIB / "CHGfx/src").glob("*.cpp") if p.name != "CHGfx.cpp"]
        inc = [tmp, KIT, host, LIB / "CHGfx/src", LIB / "CHGame/src"]
        cxx = [os.environ["CXX"]] if os.environ.get("CXX") else [sys.executable, "-m", "ziglang", "c++"]
        flags = ["-std=c++17", "-O1", "-w", "-fsanitize=undefined", "-fno-sanitize=alignment,shift", "-fno-sanitize-recover=undefined",
                 "-DCHSIM", "-DCH32X035", "-DARDUINO=10800", *[f"-I{d}" for d in inc]]
        objs = []
        jobs = []
        for i, p in enumerate(src):
            o = tmp / f"{i}.o"
            objs.append(o)
            extra = ["-Dmain=sim_main"] if p.name == "main.cpp" else []
            jobs.append(subprocess.Popen([*cxx, *flags, *extra, "-c", str(p), "-o", str(o)]))
            if len(jobs) == 8:
                if any(j.wait() for j in jobs):
                    return 1
                jobs = []
        if any(j.wait() for j in jobs):
            return 1
        exe = tmp / "pixels.exe"
        subprocess.run([*cxx, "-fsanitize=undefined", *map(str, objs), "-o", str(exe)], check=True)
        return subprocess.run([str(exe)]).returncode


if __name__ == "__main__":
    sys.exit(main())
