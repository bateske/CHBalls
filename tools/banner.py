"""docs/banner.gif, the README's banner: the collection's balls roll past the
8 ball under the CHBALLS sign.

    python tools/banner.py [--still out/banner.png [--frame N]]

Drawn natively at 320x104 and enlarged 4x with the covers' own kit
(tools/sdcard/art/src: toon, light, props, boss): the balls are lit, the hall
behind them stays plain. Every ball turns by as much as it rolls under a lamp
that stands still, and the picture loops. Needs a CHGame checkout.
"""
import argparse
import functools
import math
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "sdcard" / "art" / "src"))
import boss  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

W, H, SCALE, S = 320, 104, 4, 8
FRAMES, MS = 80, 50
HORIZON, FLOOR = 62, 96
STEPS = 32                                     # a ball's pictures round one turn

COL = {"black": "#000000", "night": "#1C0F30", "plum": "#5A1F5C", "violet": "#8F4DFF", "hot": "#FF2E74", "gold": "#FFCF1F",
       "mint1": "#3DFFC8", "mint2": "#DCFFF2", "cream": "#FFF4D6", "lilac": "#B9A4E8", "orange": "#FF8A1F", "rust": "#A83A1C",
       "red": "#D62020", "floor": "#2C1546", "teal": "#12A08C", "white": "#FFFFFF"}
NAMES = list(COL)
IX = {k: i for i, k in enumerate(NAMES)}
RGB = np.array([[int(COL[k][i:i + 2], 16) for i in (1, 3, 5)] for k in NAMES], np.uint8)
YY, XX = np.mgrid[0:H, 0:W]

turned = lambda d, k: (k * math.sin(math.radians(d)), -k * math.cos(math.radians(d)))
# name: how it is drawn at (cx, cy, r) turned by d degrees
KINDS = {
    "soccer": lambda a, x, y, r, d: P.soccer(a, x, y, r, turn=(36, 24, d), w=2),
    "hoop": lambda a, x, y, r, d: P.basket(a, x, y, r, turn=(24, -18, d), cuts=(-0.50, 0.10, 0.78, 0.965), soft=[0.15, 0.15, 0.10, 0.0], rim=("violet", 1.6, 50, 60), w=2),
    "base": lambda a, x, y, r, d: P.baseball(a, x, y, r, turn=d, ticks=0, w=2),
    "bowling": lambda a, x, y, r, d: P.bowling(a, x, y, r, turn=d, at=turned(d, 0.28), w=2),
    "golf": lambda a, x, y, r, d: P.golf(a, x, y, r, turn=(20, 10, d), w=2),
    "stripe": lambda a, x, y, r, d: P.pool(a, x, y, r, ("plum", "rust", "orange", "gold"), (-0.62, -0.30, 0.08), "stripe", axis=(*turned(d, 1.0), 0.35), w=2),
    "solid": lambda a, x, y, r, d: P.pool(a, x, y, r, spot=(*turned(d, 0.42), 0.34), w=2),
    "dodge": lambda a, x, y, r, d: P.orb(a, x, y, r, ["plum", "rust", "red", "hot"], [-0.60, -0.14, 0.86], soft=[0.10, 0.20, 0.0], w=2),
}
# the files: (kind, radius, where it starts 0..1 of the way round, a hop's height)
FRONT = [("bowling", 17, 0.00, 0), ("golf", 8, 0.13, 10), ("hoop", 18, 0.26, 16), ("stripe", 11, 0.40, 0), ("soccer", 17, 0.54, 0),
         ("solid", 11, 0.68, 0), ("dodge", 16, 0.81, 13), ("base", 11, 0.92, 0)]


@functools.lru_cache(None)
def sprite(kind, r, step):
    """One ball turned by step/STEPS, as (colour index, mask), 2r+8 wide."""
    n = 2 * r + 8
    a = L.Art({"lilac": COL["lilac"], "orange": COL["orange"], "rust": COL["rust"]})
    a.fill("rainbow")
    c = n / 2
    KINDS[kind](a, c, c, r, 360.0 * step / STEPS)
    rgb = np.asarray(a.image().convert("RGB")).astype(int)[:n, :n]
    return match(rgb)


def match(rgb):
    """Picture colours to the banner's; the rainbow is see-through."""
    clear = (rgb[..., 0] > 240) & (rgb[..., 1] < 16) & (rgb[..., 2] > 240)
    d = ((rgb[..., None, :] - RGB[None, None].astype(int)) ** 2).sum(-1)
    return d.argmin(-1), ~clear


@functools.lru_cache(None)
def the_boss(wink, look):
    a = L.Art({"lilac": COL["lilac"]})
    a.fill("rainbow")
    boss.boss(a, 40, 40, wink=wink, look=look)
    return match(np.asarray(a.image().convert("RGB")).astype(int)[:80, :80])


def paste(idx, spr, x, y):
    c, m = spr
    h, w = m.shape
    x0, y0 = max(x, 0), max(y, 0)
    x1, y1 = min(x + w, W), min(y + h, H)
    if x1 <= x0 or y1 <= y0:
        return
    sl = (slice(y0 - y, y1 - y), slice(x0 - x, x1 - x))
    part = idx[y0:y1, x0:x1]
    part[m[sl]] = c[sl][m[sl]]


def shape(pts, clip=None):
    """A polygon on the banner, drawn 8x and kept where half a pixel is in."""
    im = Image.new("1", (W * S, H * S), 0)
    d = ImageDraw.Draw(im)
    for q in pts:
        d.polygon([(x * S, y * S) for x, y in q], fill=1)
    m = np.asarray(im, np.uint8).reshape(H, S, W, S).mean((1, 3)) >= 0.5
    return m if clip is None else m & clip


def hall(t):
    """Rays turning slowly behind the sign, a bright rail, a tiled floor that
    slides by as the balls roll."""
    idx = np.full((H, W), IX["night"])
    n, cx, cy = 16, W / 2, 72
    fans = []
    for i in range(n):
        a0 = 2 * math.pi * (i + t) / n
        a1 = a0 + math.pi / n
        fans.append([(cx, cy), (cx + 400 * math.cos(a0), cy + 400 * math.sin(a0)), (cx + 400 * math.cos(a1), cy + 400 * math.sin(a1))])
    idx[shape(fans, YY < HORIZON)] = IX["plum"]
    idx[YY >= HORIZON] = IX["night"]
    # the floor: rows of tiles, wider towards us
    rows = [HORIZON + 2, HORIZON + 8, HORIZON + 17, HORIZON + 30, H]
    tile = 26.0
    slide = (2 * tile) * ((t * 6) % 1.0)
    quads = []
    for j, (y0, y1) in enumerate(zip(rows, rows[1:])):
        k0, k1 = (0.55 + (y - HORIZON) / 24.0 for y in (y0, y1))
        for k in range(-24, 25):
            if (k + j) % 2 == 0:
                x0, x1 = k * tile + slide, (k + 1) * tile + slide
                quads.append([(cx + x0 * k0, y0), (cx + x1 * k0, y0), (cx + x1 * k1, y1), (cx + x0 * k1, y1)])
    idx[shape(quads, YY >= HORIZON)] = IX["floor"]
    idx[(YY == HORIZON) | (YY == HORIZON + 1)] = IX["hot"]
    return idx


def disc(cx, cy, rx, ry):
    return ((XX + 0.5 - cx) / rx) ** 2 + ((YY + 0.5 - cy) / ry) ** 2 < 1


def roll(idx, balls, y, t, laps, front):
    """The file of balls, `laps` widths a loop, left to right; returns where
    they are."""
    span = W + 70
    on = np.zeros((H, W), bool)
    for kind, r, at, hop in balls:
        x = ((at + laps * t) % 1.0) * span - 35
        turns = round(laps * span / (2 * math.pi * r))
        u = (t * 5 + at * 3) % 1.0
        jump = 4 * hop * u * (1 - u)
        idx[disc(x + 1, y + 1, r * (1.0 - jump * 0.018), max(2.0, r * 0.2))] = IX["black"]
        step = int(round(turns * t * STEPS + at * STEPS)) % STEPS
        n = 2 * r + 8
        at_x, at_y = int(round(x - n / 2)), int(round(y - r - jump - n / 2))
        paste(idx, sprite(kind, r, step), at_x, at_y)
        paste(on, (np.ones((n, n), bool), sprite(kind, r, step)[1]), at_x, at_y)
    return on


def crumbs(m, most=5):
    """The parts of `m` of `most` pixels or fewer, corners touching or not."""
    left, out = m.copy(), np.zeros_like(m)
    for y0, x0 in zip(*np.nonzero(m)):
        if not left[y0, x0]:
            continue
        left[y0, x0] = False
        part = [(y0, x0)]
        for y, x in part:
            for v in range(max(y - 1, 0), min(y + 2, H)):
                for u in range(max(x - 1, 0), min(x + 2, W)):
                    if left[v, u]:
                        left[v, u] = False
                        part.append((v, u))
        if len(part) <= most:
            for y, x in part:
                out[y, x] = True
    return out


@functools.lru_cache(None)
def letters():
    return [p for p in T._parts(T.place(T.load_mask(ROOT / "tools/sdcard/art/src/title_chballs.txt"), 6, 10))]


def sign(idx, frame):
    """CHBALLS: each letter hops as the wave goes by, and a shine crosses it."""
    parts = letters()
    top = min(np.nonzero(p.any(1))[0][0] for p in parts)
    h = max(np.nonzero(p.any(1))[0][-1] for p in parts) - top + 1
    ox, oy = (W - 111 - 3) // 2 - 6, 7 - top
    wave = frame / FRAMES * 40 - 6
    for i, p in enumerate(parts):
        d = wave - i * 1.3
        up = int(round(4 * math.sin(math.pi * d / 5))) if 0 < d < 5 else 0
        acc = p.copy()
        for k in range(1, 4):
            acc |= T.shift(p, k, k)
        E = acc & ~p
        und, src = np.zeros_like(p), p.copy()
        for _ in range(4):
            src = T.shift(src, 0, 1) & E
            und |= src
        ly, lx = np.mgrid[0:T.N, 0:T.N]
        shine = (lx - (ly - top) * -0.6 - (frame / FRAMES * 40 - 22) * 9)
        fill = T.blend(top, h)                                          # white over mint over violet, as on the covers
        for m, c in ((T.grow(acc, 2), "black"), (E, "hot"), (E & und, "plum"), (p & (fill == 0), "mint2"), (p & (fill == 1), "mint1"), (p & (fill == 2), "violet"),
                     (p & (abs(shine) < 5), "white"), (p & (abs(shine - 11) < 2), "white")):
            ys, xs = np.nonzero(m)
            ys, xs = ys + oy - up, xs + ox
            ok = (ys >= 0) & (ys < H) & (xs >= 0) & (xs < W)
            idx[ys[ok], xs[ok]] = IX[c]


def picture(frame):
    t = frame / FRAMES
    idx = hall(t)
    balls = roll(idx, FRONT, FLOOR, t, 1, True)
    sign(idx, frame)
    # the boss watches them go by, and winks
    bob = 1 if (frame // 10) % 2 else 0
    look = [-1, 0, 1, 2, 1, 0, -1, -1][(frame // 10) % 8]
    idx[disc(W / 2 + 1, 102, 25, 4)] = IX["black"]
    him = the_boss(52 <= frame < 62, look)
    paste(idx, him, W // 2 - 40, 73 - 40 + bob)
    paste(balls, (np.zeros((80, 80), bool), him[1]), W // 2 - 40, 73 - 40 + bob)
    idx[crumbs(balls & (idx != IX["black"]))] = IX["black"]     # no lone pixels of a ball that slips behind him
    return idx


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--still", type=Path, help="only one frame, as a PNG here")
    ap.add_argument("--frame", type=int, default=0)
    a = ap.parse_args()

    def image(f):
        im = Image.fromarray(picture(f).astype(np.uint8), "P")
        im.putpalette(RGB.flatten().tolist() + [0] * (768 - RGB.size))
        return im.resize((W * SCALE, H * SCALE), Image.NEAREST)
    if a.still:
        image(a.frame).save(a.still)
        return
    with ThreadPoolExecutor(4) as ex:
        frames = list(ex.map(image, range(FRAMES)))
    out = ROOT / "docs" / "banner.gif"
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=MS, loop=0, optimize=False, disposal=1)
    print(out, f"{out.stat().st_size / 1e6:.2f} MB")


if __name__ == "__main__":
    main()
