"""Pool's cover: your shot.

    python tools/cart.py [out.png]      writes docs/cart.png

The cue comes in from the corner and cracks the cue ball, which feels it; the
8 sits right in front of you, as big as the table, and the pack waits at the
far rail. One lamp hangs over the cloth, top left (docs/style-guide.md,
"Covers and the game menu").
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "sdcard" / "art" / "src"))
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402

CLOTH = {"felt": "felt0", "felt0": "night"}
EIGHT = ["...######...",
         "..########..",
         ".####..####.",
         ".###....###.",
         ".###....###.",
         ".####..####.",
         "..########..",
         "..########..",
         ".####..####.",
         "####....####",
         "####....####",
         "####....####",
         ".####..####.",
         ".##########.",
         "...######..."]


def table(a):
    """The far corner: a pool of light on the cloth, the cushions, two rails
    of wood with their diamonds, the pocket's leather and its brass."""
    cloth = T.poly([(22, 47), (128, 47), (128, 128), (0, 128), (0, 66)])
    pool = 1.12 - np.hypot((L.X - 54) / 78, (L.Y - 82) / 50)
    a.tone(cloth, pool + 0.02 * L.noise(3, 3), ["night", "felt0", "felt"], [0.02, 0.44], [0.12, 0.15], q=4)
    a.put(T.poly([(8, 34), (128, 34), (128, 43), (20, 43), (0, 60), (0, 41)]), "black")
    rail = T.poly([(8, 35), (128, 35), (128, 42), (20, 42), (0, 59), (0, 42)])
    v = L.slope(0, 42, 0, 34) + 0.10 * L.noise(3.0, 4, 7, 1)
    a.tone(rail, np.where(L.X < 14, 0.45 + 0.1 * L.noise(3.0, 6, 1, 5), v), ["plum", "wood", "gold"], [0.22, 0.86], [0.0, 0.10], least=2)
    for x in (58, 88, 118):
        a.put(T.box(x, 37, 2, 2), "cream")
    a.tone(T.poly([(20, 43), (128, 43), (128, 49), (24, 49), (0, 69), (0, 60)]), L.slope(0, 50, 0, 42), ["night", "felt0"], [0.40], 0.0)
    a.put(T.ell(16, 45, 14.5, 9.5) & (T.YY < 49), "black")
    ring = T.ell(16, 45, 13.5, 8.5) & (T.YY < 48)
    a.tone(ring, 0.5 - (L.X - 16) / 26 - (L.Y - 45) / 30, ["wood", "gold", "cream"], [0.36, 0.98], 0.0)
    hole = T.ell(16, 46, 11.5, 6.6)
    a.put(hole, "black")
    a.put(hole & ~T.shift(hole, 0, -2) & (T.YY > 47), "plum")           # the leather's near lip


def shadow(a, x, y, r):
    """A ball's shadow on the cloth, thrown to the lower right."""
    a.cast(T.ell(x + r * 0.62, y + r * 0.80, r * 1.02, r * 0.40), {"felt": "felt0", "felt0": "night"})


def cue(a, p, q, w0, w1):
    """The cue: maple, a white ferrule, blue-green chalk on the tip."""
    p, q = np.array(p, float), np.array(q, float)
    u = (q - p) / np.hypot(*(q - p))
    n, s, k = L.tube([tuple(p), tuple(q)], [w0 / 2, w1 / 2])
    m = T.stroke([p, q], w0, w1, smooth=False, cap=False) | T.ell(*q, 1.6, w1 / 2, np.degrees(np.arctan2(u[1], u[0])))
    left = (q[0] - L.X) * u[0] + (q[1] - L.Y) * u[1]                    # how far back from the tip
    a.put(T.rim(m, 1), "black")
    a.put(T.shift(m, 1, 1) & ~m, "black")
    v = L.lit(n)
    a.tone(m, v, ["plum", "wood", "gold", "cream"], [-0.52, 0.06, 0.94], [0.0, 0.14, 0.0], least=2)
    for t0, t1, d in ((14, 60, -0.30), (24, 70, 0.22)):                 # two lines of grain
        a.line([tuple(q - u * t + np.array([-u[1], u[0]]) * d * (w1 + (w0 - w1) * t / 65) / 2) for t in (t0, t1)], "wood", where=m)
    a.tone(m & (left < 9), v, *P.WHITE, 0.0)
    a.put(m & (left >= 9) & (left < 10.2), "black")
    a.tone(m & (left < 3), v, ["violet", "mint1", "mint2"], [-0.05, 0.80], 0.0)
    return T.grow(m, 1)


def draw():
    a = L.Art({"felt": "#0B9A8D", "felt0": "#05636B", "lilac": "#B9A4E8", "wood": "#C2541E"})
    a.fill("night")
    table(a)
    pack = ((42.5, 47, 9.5), (90.5, 48, 9.5), (69.5, 53, 10.5), (111.5, 60, 11.5))
    for x, y, r in pack + ((45.5, 79.5, 17.5), (96, 91, 27)):
        shadow(a, x, y, r)
    a.cast(T.stroke([(4, 143), (43, 100)], 15, 7, smooth=False, cap=False) & (T.YY > 100), CLOTH)
    P.pool(a, *pack[0], ("plum", "wood", "gold"), (-0.55, 0.02), "stripe", axis=(-0.62, -0.78, 0.16))
    P.pool(a, *pack[1], ("night", "plum", "violet"), (-0.70, -0.08), "stripe", axis=(0.80, -0.55, 0.22))
    P.pool(a, *pack[2], ("night", "plum", "hot"), (-0.72, -0.05))
    P.pool(a, *pack[3], ("plum", "wood", "gold"), (-0.60, -0.02))
    stick = cue(a, (-13, 143), (30.6, 94.6), 20, 8.5)
    m = P.pool(a, 45.5, 79.5, 18, kind="cue", rim=("mint1", 1.6, 70, 55))
    P.face(a, P.on_ball(45.5, 77.5, 18, (-2, 8, -8), 0.32), 6.4, "wince", where=m)
    P.hit(a, 30, 96, [28, 20, 12, 12, 24, 28, 20, 30, 30], 0.52, rot=-12, ramp=("hot", "gold", "cream"), shrink=(1.0, 0.76, 0.50), over=m, where=~stick)
    # the 8, black as lacquer: the lamp in it, the cloth's green along its foot
    x, y, r = 96, 91, 27
    P.pool(a, x, y, r, ("black", "night", "plum"), (0.12, 0.88), rim=("violet", 3.0, 40, 70), soft=[0.17, 0.05])
    spot = P.disc(x - 1, y + 2, 13.5)
    a.tone(spot, L.lit(L.ball(x, y, r)) + 0.10, *P.WHITE, 0.17)
    a.stamp(x - 7, y - 5, EIGHT, {"#": "black"})
    a.title(HERE / "art" / "title.txt", y=4)
    a.frame()
    return a


if __name__ == "__main__":
    a = draw()
    print(a.check())
    T.save(a, sys.argv[1] if len(sys.argv) > 1 else HERE.parent / "docs" / "cart.png")
