"""tools/sdcard/art/system/*.png: the menu's own screens (CHGame
docs/visual-menu.md; the cart's menu.about and menu.systemImages). `python
tools/sdcard/covers.py` redraws them; edit this, not the PNGs. Drawn and lit
like the covers (docs/style-guide.md, "Covers and the game menu"); behind the
small words the ground stays plain.

    about            how the menu works: the 8 ball as a trackball between
                     four arrows, the A and B keys as balls, SELECT and START
    installed        a program in flash that is not on the card: a steel ball
                     in shades, very much at home in a chip's socket
    game             a game without a picture: a striped ball whose number is
                     a question mark shrugs
    folder           a folder without a cover: the full rack of fifteen
    error-1..5       the install errors, each with somebody having a bad day:
      1 CARD ERROR      an SD card, knocked out cold
      2 FILE DAMAGED    a striped ball cracked in two, its halves staring at
                        each other; the plaster is not helping
      3 NOT A GAME      an 8 ball that is a cube
      4 INSTALL FAILED  a soccer ball gone flat, and feeling it
      5 CAN'T INSTALL   a football jammed in a basketball hoop

The words of the errors are CHGame's own (tools/art/menu/error.py), so they
say what docs/sd-menu.md says.

Lettering: ERROR n and FOLDER in the cover's face, INSTALLED in the list
menu's (bmf, freeware), HOW TO ROLL in Round9x13 by heraldod (OFL). Small
text, from CHGame's tools/art/fonts: Bitrimus by ggbot (CC0), Pizel by
surrealember (CC0), Thintel by Skeddles and Gamer by memesbruh03 (100% free).
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import balls as B  # noqa: E402
import numpy as np  # noqa: E402
import light as L  # noqa: E402
import props as P  # noqa: E402
import toon as T  # noqa: E402
from toon import N, S, XX, YY, ak  # noqa: E402

FONTS = T.TOOLS / "art" / "fonts"
BOLD, THIN = ak.Font(FONTS / "about-bitrimus.json"), ak.Font(FONTS / "about-thintel.json")
HEAD, BODY = ak.Font(FONTS / "error-key-gamer.json"), ak.Font(FONTS / "error-body-pizel.json")
# at this size one pixel tells these fonts' K from their H, and the 3 has no open side: clearer ones
BOLD.g["K"][5] = ["##.##", "##.##", "####.", "###..", "####.", "##.##", "##.##"]
BOLD.g["3"][5] = ["#####", "#####", "...##", ".####", "...##", "#####", "#####"]
HEAD.g["K"][5] = ["##.##", "##.##", "####.", "####.", "##.##", "##.##"]
BODY.g["K"][5] = ["#..#", "#.#.", "##..", "##..", "#.#.", "#..#"]

ERRORS = {
    1: ("CARD ERROR", ["THE CARD", "STOPPED", "ANSWERING.", "", "RESEAT IT AND", "TRY AGAIN."]),
    2: ("FILE DAMAGED", ["THE GAME'S FILE", "IS DAMAGED.", "NOTHING WAS", "ERASED.", "", "COPY IT AGAIN."]),
    3: ("NOT A GAME", ["THE FILE HOLDS", "A BOOTLOADER,", "NOT A GAME.", "", "NOTHING WAS", "ERASED."]),
    4: ("INSTALL FAILED", ["THE CARD FAILED", "PARTWAY. THE", "OLD GAME IS", "GONE, BUT NO", "HALF GAME RUNS.", "PICK ONE AGAIN."]),
    5: ("CAN'T INSTALL", ["DAMAGED, MADE", "FOR ANOTHER", "BOARD, OR FOR A", "NEWER MENU.", "NOTHING WAS", "ERASED."]),
}


# ---- what the pages share ------------------------------------------------------------

def say(a, font, s, x, y, colour="cream", align="left", shadow="black"):
    """A line of small text with its hard black shadow. The last pass may not
    touch it: it would fill the slits in a letter one pixel wide."""
    m = font.text(a.pic, s, x, y, colour, align=align, shadow=shadow)
    ys, xs = np.nonzero(m)
    a.glints[ys.min() - 1:ys.max() + 3, xs.min() - 1:xs.max() + 3] = True


def plate(a, x0, y0, x1, y1, line, cut=3):
    """A flat dark panel with cut corners and one solid line."""
    dx, dy = np.minimum(XX - x0, x1 - 1 - XX), np.minimum(YY - y0, y1 - 1 - YY)       # by whole pixels, so all four corners match
    P = lambda k: (dx >= k) & (dy >= k) & (dx + dy >= cut + k)
    a.put(P(-1), "black")
    a.put(P(0), line)
    a.put(P(1), "night")


_g = (np.arange(N * S) + 0.5) / S
_X, _Y = np.meshgrid(_g, _g)


def field(f):
    """A shape from a rule: f(x, y) is true inside it."""
    return f(_X, _Y).reshape(N, S, N, S).mean((1, 3)) >= 0.5


EYE = ["...####...",
       "..#oooo#..",
       ".#oooooo#.",
       ".#oooooo#.",
       "#oooooooo#",
       "#oooooooo#",
       "#oooooooo#",
       "#oooooooo#",
       ".#oooooo#.",
       ".#oooooo#.",
       "..#oooo#..",
       "...####..."]


def eye(a, x, y, look=(0, 0)):
    """A wide eye round (x, y); look: where its pupil has gone."""
    x, y = round(x) - 5, round(y) - 6
    a.stamp(x, y, EYE, {"#": "black", "o": "mint2"})
    a.put(T.box(x + 4 + look[0], y + 5 + look[1], 2, 3), "black")


def plaster(a, x, y, ang, half=7.5):
    """A sticking plaster about (x, y), its pad in the middle."""
    q = T.turned(x, y, ang)
    strip = lambda k, w: T.poly([q(-k, -w), q(k, -w), q(k, w), q(-k, w)])
    a.shape(strip(half, 3), "skin", [(strip(2.6, 9), "cream")])


# ---- 1: the card that stopped answering ----------------------------------------------

STAR = ["....#....",
        "...###...",
        "...###...",
        "#########",
        ".#######.",
        "..#####..",
        "..#####..",
        ".###.###.",
        ".##...##."]
MOUTH = ["....########....",
         ".#############..",
         "####......#####.",
         "##...........###"]


def card(a):
    q = lambda x, y: (29 + x - y / 7, 86 + y + x / 7)                   # it leans one pixel in seven, so its long sides step evenly
    body = T.poly([q(*k) for k in ((-4, -20), (16, -20), (16, 20), (-16, 20), (-16, -8))])
    a.put(T.rim(body, 2), "black")
    a.tone(body, 0.86 - L.slope(18, 64, 42, 108) + 0.03 * L.noise(5, 3), ["violet", "mint1", "mint2"], [0.06, 0.66], [0.0, 0.10])
    a.put(body & ~T.shift(body, -2, -2), "violet")                      # its thickness
    a.put(body & ~T.shift(body, -1, -1), "plum")
    for k in range(4):                                                  # gold contacts, the first cut short by the corner
        m = T.box(20, 73, 4, 5) if k == 0 else T.box(20 + 6 * k, 68 + k, 4, 9)
        a.shape(m, "gold", [(m & ~T.shift(m, -1, -1), "skin"), (m & ~T.shift(m, 0, 2), "cream")])
    a.stamp(18, 85, B.CROSS, {"#": "black"})
    a.stamp(32, 87, B.CROSS, {"#": "black"})
    tongue = T.box(29, 99, 8, 11, 3) | T.box(29, 99, 8, 4)
    a.shape(tongue, "hot", [(T.box(33, 99, 1, 6), "plum"), (tongue & ~T.shift(tongue, -1, -1), "plum")])
    a.stamp(23, 96, MOUTH, {"#": "black"})
    plaster(a, 16, 101, 45)
    for x, y in ((3, 63), (14, 56), (51, 57)):
        a.put(T.rim(T.text(STAR, x, y), 1), "black")
        a.stamp(x, y, STAR, {"#": "gold"})
        a.px([(x + 4, y), (x + 4, y + 1), (x + 3, y + 2)], "cream")


# ---- 2: the ball cracked in two ------------------------------------------------------

ZIG = np.array([(-22, 0), (-17, 3), (-10, -4), (-4, 4), (2, -4), (8, 4), (14, -4), (20, 4)], float)


def cracked(a):
    r = 19
    for side, cx, ang in ((-1, 23, -12), (1, 36, 12)):                  # each half has fallen away from the crack
        cy, c, s = 86, math.cos(math.radians(ang)), math.sin(math.radians(ang))
        u = lambda x, y: (x - cx) * c + (y - cy) * s
        v = lambda x, y: (y - cy) * c - (x - cx) * s
        m = field(lambda x, y: (np.hypot(x - cx, y - cy) <= r) & (side * (u(x, y) - np.interp(v(x, y), ZIG[:, 0], ZIG[:, 1])) >= 0))
        band = field(lambda x, y: np.abs(v(x, y)) < 8)
        a.put(T.rim(m, 2), "black")
        lit = L.lit(L.ball(cx, cy, r))
        a.tone(m, lit, *P.WHITE, 0.13, least=2)
        a.tone(m & band, lit, ["plum", "orange", "gold", "cream"], [-0.62, 0.02, 0.96], 0.11, least=2)
        edge = m & ~T.shift(m, side, 0) & (abs(XX - cx) < 16)          # the broken edge catches the light, or keeps it out
        a.put(edge, "cream" if side > 0 else "plum")
        x, y = T.turned(cx, cy, ang)(side * 11, -4)
        eye(a, x, y, (-side * 2, 0))                                    # they are looking at each other
    for q, c in (([(26, 68), (33, 64), (32, 73)], "gold"), ([(19, 60), (27, 57), (25, 65)], "cream"), ([(35, 58), (43, 59), (38, 65)], "cream")):
        a.shape(T.poly(q), c)
    plaster(a, 29, 98, -45, 8)


# ---- 3: the 8 ball that is a cube ----------------------------------------------------

EIGHT_FRONT = ["..######..",
               ".########.",
               "###....###",
               "###....###",
               "###....###",
               ".########.",
               ".########.",
               "###....###",
               "###....###",
               "###....###",
               "###....###",
               ".########.",
               "..######.."]
EIGHT_SIDE = [".####.",
              "##..##",
              "##..##",
              "##..##",
              ".####.",
              ".####.",
              "##..##",
              "##..##",
              "##..##",
              "##..##",
              ".####."]
EIGHT_TOP = ["......######..",
             "....###..###..",
             "....#######...",
             "..###..###....",
             "..######......"]


def cube(a):
    l, m, r = ((6, 68), (8, 98)), ((35, 72), (35, 107)), ((52, 64), (50, 95))          # its three upright edges, top and bottom
    back = (23, 61)
    whole = T.poly([l[0], back, r[0], r[1], m[1], l[1]])
    whole = T.dilate(T.erode(whole, 2), 2)                                              # corners a little round
    front, side, top = (T.poly(q) & whole for q in ([l[0], m[0], m[1], l[1]], [m[0], r[0], (60, 60), (60, 110), r[1], m[1]], [l[0], (0, 60), back, (60, 50), r[0], m[0]]))
    a.put(T.rim(whole, 2), "black")
    a.tone(whole, 0.80 - L.slope(8, 66, 40, 104), ["black", "night", "ink"], [0.12, 0.44], [0.08, 0.10])        # lacquer: a sheen at the lamp's corner
    a.tone(side, 1.0 - L.slope(36, 66, 48, 106), ["black", "night"], [0.60], 0.10)
    a.tone(top, 1.0 - L.slope(10, 62, 50, 70), ["ink", "slate", "lilac"], [0.22, 0.90], [0.10, 0.0])
    for p, q, c in ((l[0], m[0], "lilac"), (m[0], r[0], "slate"), (m[0], m[1], "slate")):                       # its edges catch it
        a.line([p, q], c, where=T.erode(whole, 1))
    a.put(side & ~T.shift(whole, -1, 0) & (YY > 66), "violet")
    disc = [(0.5 + 0.37 * math.cos(k), 0.5 + 0.37 * math.sin(k)) for k in np.linspace(0, 2 * math.pi, 60)]
    a.tone(T.quad_poly([l[0], m[0], m[1], l[1]], disc), 1.0 - L.slope(14, 76, 32, 100), ["lilac", "cream"], [0.24], 0.13, least=2)
    a.tone(T.quad_poly([m[0], r[0], r[1], m[1]], disc) & (YY < 97), 1.0 - L.slope(38, 76, 48, 98), ["violet", "lilac"], [0.42], 0.13, least=2)
    a.put(T.quad_poly([l[0], back, r[0], m[0]], disc), "cream")
    a.stamp(16, 79, EIGHT_FRONT, {"#": "black"})
    a.stamp(40, 80, EIGHT_SIDE, {"#": "black"})
    a.stamp(22, 64, EIGHT_TOP, {"#": "black"})
    a.put(T.ell(12, 73.5, 2.6, 1.3, 20) & front, "cream")


# ---- 4: the ball gone flat -----------------------------------------------------------

SAD_L = ["...#####...",
         "..#lllll#..",
         ".#lllllll#.",
         "#llllllll##",
         "#lllll###o#",
         "#l####oooo#",
         "##oo##oooo#",
         "#ooo###ooo#",
         ".#oo###oo#.",
         "..#ooooo#..",
         "...#####..."]
SAD_R = ["...#####...",
         "..#lllll#..",
         ".#lllllll#.",
         "##llllllll#",
         "#o###lllll#",
         "#oooo####l#",
         "#oooo###o##",
         "#ooo####oo#",
         ".#oo###oo#.",
         "..#ooooo#..",
         "...#####..."]
FROWN = ["...#####...",
         ".#########.",
         "####...####",
         "##.......##"]


def flat(a):
    pts = lambda q: [(5 + (x - 1) * 0.82, y) for x, y in q]
    # the last of its air, out through the dent
    for p, q in (((39, 85), (35, 78)), ((42, 85), (42, 76)), ((45, 85), (49, 78))):
        k = T.stroke([p, q], 2, smooth=False, cap=False)
        a.put(T.shift(k, 1, 1), "black")
        a.put(k, "gold")
    say(a, HEAD, "PFFT", 28, 65, "gold", align="centre")
    m = T.blob(pts([(5, 109), (2, 103), (4, 95), (9, 87), (17, 81.5), (25, 81), (32, 85), (38, 91), (44, 92.5), (50, 89.5), (55, 92), (58, 98), (57.5, 105),
                  (54, 109)]))
    a.put(T.rim(m, 2), "black")
    skin = L.inflate(m, 1.15)
    a.tone(m, L.lit(skin) + 0.12, *P.WHITE, 0.13, least=2)
    for q in ([(20, 84), (19, 80)], [(12, 88), (5, 92)], [(27, 88), (34, 92)], [(46, 97), (47, 106)]):          # the seams, patch to patch
        a.put(T.stroke(pts(q), 1.6, smooth=False, cap=False) & m, "violet")
    for q in ([(19.5, 84), (27, 87), (25, 92), (14.5, 92), (12, 87)], [(36, 88), (42, 92), (50, 88), (53, 94), (46, 98), (39, 95)],
              [(62, 95), (56, 95), (53, 99), (56, 103), (62, 103)]):
        patch = T.poly(pts(q)) & m                                        # the second one has gone down with the dent
        a.put(patch, "black")
        a.tone(T.erode(patch, 1), L.lit(skin), ["black", "night", "plum"], [0.10, 0.80], 0.10, least=2)
    key = {"#": "black", "l": "lilac", "o": "mint2"}
    a.stamp(10, 92, SAD_L, key)
    a.stamp(24, 93, SAD_R, key)
    a.stamp(16, 104, FROWN, key)
    a.px([(51, 105)], "lilac")


# ---- 5: the wrong ball for this board ------------------------------------------------

def jammed(a):
    board = T.box(10, 54, 41, 31)                                       # it hangs from the sign: one line for both
    a.put(T.rim(board, 2), "black")
    a.tone(board, 0.95 - L.slope(12, 54, 54, 90), ["violet", "lilac", "cream"], [0.06, 0.42], [0.0, 0.10])
    a.put(board & ~T.shift(board, -1, -1), "violet")
    a.put(T.box(17, 61, 25, 18) & ~T.box(19, 63, 21, 18), "hot")
    y0 = 95                                                             # the net: fat diamonds between two leaning sides
    bag = T.poly([(13, y0), (47, y0), (42, 110), (18, 110)])
    net = (((XX - 30 - (YY - y0)) % 8 < 2) | ((29 - XX - (YY - y0)) % 8 < 2)) & bag
    net |= (T.bar(14, y0 - 1, 19, 109, 2) | T.bar(46, y0 - 1, 41, 109, 2)) & (YY < 110)
    a.put(net & (YY > y0), "cream")
    ring = T.ell(30, 90, 21, 7) & ~T.ell(30, 90, 18, 3)
    a.shape(ring, "hot")
    P.football(a, 30, 80, 26, 15, ang=-10, ramp=("night", "brown0", "brown", "tan"), cuts=(-0.62, -0.06, 0.90), sheen=True, w=2)
    eye(a, 22, 74, (0, 2))
    eye(a, 36, 72, (0, 2))
    grin = []
    for x in range(16):                                                 # its laces are its mouth
        y = 85 - (x + 1) // 6
        grin += [(22 + x, y + k) for k in ((-2, -1, 0, 1, 2, 3) if x % 4 in (1, 2) else (0, 1))]
    a.px(grin, "cream")
    near = (YY >= 90) & (XX >= 15) & (XX < 46)                          # the near half of the ring, over the ball
    a.put(T.rim(ring & near, 1) & (XX >= 15) & (XX < 46), "black")
    a.put(ring & near, "hot")
    a.put(ring & near & ~T.shift(ring, 0, -2), "plum")
    a.put(ring & near & ~T.shift(ring, 0, 1) & (XX < 34), "cream")


EMBLEM = {      # the drawing, its own colours, its shadow on the ground
    1: (card, {"skin": "#FFB878"}, (33, 106, 24, 4)),
    2: (cracked, {"skin": "#FFB878", "orange": "#FF9A3C"}, (32, 106, 26, 4)),
    3: (cube, {"ink": "#2C1C4C", "slate": "#5B47A0"}, (34, 104, 26, 5)),
    4: (flat, {}, None),
    5: (jammed, {"brown": "#A8502A", "brown0": "#6B2A1E", "tan": "#D98A4E"}, None),
}


def error(n):
    name, lines = ERRORS[n]
    emblem, own, shadow = EMBLEM[n]
    a = L.Art({"lilac": "#B9A4E8", **own})
    a.fill("night")
    a.put(T.box(0, 45, 128, 66), "plum")
    if shadow:
        a.put(T.ell(*shadow), "night")
    emblem(a)
    plate(a, 5, 39, 123, 53, "hot")
    say(a, HEAD, name, 64, 43, align="centre")
    w = max(BODY.mask(s).shape[1] for s in lines if s)
    x, y = {4: 57, 5: 58}.get(n, 59) + (66 - w) // 2, 82 - sum(8 if s else 4 for s in lines) // 2
    for s in lines:
        if s:
            say(a, BODY, s, x, y)
        y += 8 if s else 4
    say(a, HEAD, "ANY KEY: BACK", 64, 116, "lilac", align="centre")
    word = T.load_mask(HERE / f"word_error-{n}.txt")
    if n == 3:
        word[10, 91] = word[11, 90] = False                             # a burr on the 3
    a.title(word, y=5, bands=("cream", "hot", "violet"), side="plum", under="night")
    a.frame()
    return a


# ---- a program that is not on the card -----------------------------------------------

def installed():
    a = L.Art({"lilac": "#B9A4E8", "ink": "#33215A", "slate": "#6656A8"})
    a.fill("night")
    beams = T.rays(64, 70, 12, rot=8, duty=0.5) & (YY >= 46) & ~T.box(52, 46, 24, 6)
    a.tone(beams, 1.0 - np.hypot((L.X - 64) / 84, (L.Y - 84) / 58), ["night", "plum"], [0.10], 0.14, q=4)
    # the chip: q(right, left, up) from the middle of its lid, two pixels across for one down
    q = lambda u, v, h=0: (64 + u - v, 88 + (u + v) / 2 - h)
    s, t, legs, under = 23, 7, [], np.zeros((N, N), bool)
    for side in (0, 1):
        k = (lambda u, v, h: q(u, v, h)) if side == 0 else (lambda u, v, h: q(v, u, h))
        for u in (-17, -5.5, 6, 17.5):
            w = 3.6
            pin = T.poly([k(u - w, s, -2), k(u + w, s, -2), k(u + w, s + 6, -2), k(u + w, s + 6, -9), k(u - w, s + 6, -9), k(u - w, s + 6, -2)])
            foot = T.poly([k(u - w, s + 6, -9), k(u + w, s + 6, -9), k(u + w, s + 9, -9), k(u - w, s + 9, -9)])
            legs += [(pin, "cream" if side == 0 else "lilac"), (pin & ~T.shift(pin, 1, 0), "mint2" if side == 0 else "cream"), (foot, "violet")]
            under |= pin | foot
    A, Z, C, D = q(-s, s), q(-s, -s), q(s, -s), q(s, s)
    low = lambda p: (p[0], p[1] + t)
    slab = T.poly([A, Z, C, low(C), low(D), low(A)])
    whole = T.grow(under | slab, 2)
    a.put(whole | (T.erode(T.dilate(whole, 2), 2) & (YY > 80)), "black")                # its line, and the dark between the legs
    for m, c in legs:
        a.put(m, c)
    a.put(T.grow(slab, 2), "black")
    lid = T.poly([A, Z, C, D])
    a.tone(slab, 1.0 - L.slope(24, 76, 100, 104), ["night", "ink", "slate"], [0.10, 0.84], [0.0, 0.14], q=4)       # moulded plastic, a sheen at the lamp's corner
    a.put(T.poly([A, D, low(D), low(A)]), "night")
    a.put(T.poly([D, C, low(C), low(D)]), "black")
    for p1, p2 in ((A, D), (D, C)):
        a.put(T.stroke([p1, p2], 2, smooth=False, cap=False) & slab, "slate")
    a.line([A, Z, C], "slate", where=T.erode(lid, 1))
    a.put(T.ell(*q(-s + 6, s - 6), 4, 2), "night")
    a.put(T.ell(*q(-s + 6, s - 6), 4, 2) & ~T.ell(q(-s + 6, s - 6)[0], q(-s + 6, s - 6)[1] - 1, 4, 2), "slate")
    # the socket, and the ball in it
    ring = T.ell(64, 88, 27, 13)
    a.put(T.rim(ring, 1), "black")
    a.tone(ring, 0.6 - (L.X - 64) / 46 + (L.Y - 88) / 40, ["plum", "hot", "cream"], [0.18, 1.16], 0.0)
    a.put(T.ell(64, 88, 23, 10), "black")
    x, y = 64, 72
    P.orb(a, x, y, 22, ["ink", "slate", "lilac"], [-0.60, -0.06], rim=("violet", 1.8, 50, 60), w=2)
    a.put(T.poly([(x - 17, y - 6), (x + 17, y - 6), (x + 16, y + 2), (x + 12, y + 5), (x + 6, y + 5), (x + 2, y - 1), (x - 2, y - 1), (x - 6, y + 5),
                  (x - 12, y + 5), (x - 16, y + 2)]), "black")
    for k in (-12, 5):
        a.stamp(x + k, y - 4, ["...##", "..##.", ".##..", "##..."], {"#": "mint2"})
    a.put(T.stroke([(x - 5, y + 12.5), (x + 2, y + 13.5), (x + 9, y + 9.5)], 2.2), "black")
    say(a, BOLD, "PROGRAM IN FLASH", 64, 25, align="centre")
    say(a, THIN, "NOT ON THE CARD", 64, 35, "lilac", align="centre")
    a.title(HERE / "word_installed.txt", y=5, depth=2)
    a.frame()
    return a


# ---- a game without a picture --------------------------------------------------------

GLOVE = ["..####...................",
         ".#cccc#..........####....",
         ".#cccc#.......###cccc#...",
         ".#cccc#....###ccccccc#...",
         ".#cccc#.###cccccccc##....",
         ".#cccc##cccccccc###......",
         ".#cccccccccccc##.........",
         ".#cccccccccccccc######...",
         ".#ccccccccccccccccccccc#.",
         ".#ccccccccccccccccccccc#.",
         ".#cccccccccccccc#######..",
         ".#cccccccccccccc##.......",
         ".#lccccccccccccccc###....",
         ".#llccccccccccccccccc#...",
         "..#lllllllllcccccccccc#..",
         "..############lllllll#...",
         "#ccccccc#.....#######....",
         "#ccccccc#................",
         "#lllllll#................",
         ".#######................."]


def game():
    a = L.Art({"lilac": "#B9A4E8", "orange": "#FF9A3C"})
    a.fill("night")
    wall = T.box(0, 34, 128, 77)
    a.tone(wall, 1.0 - np.hypot((L.X - 60) / 78, (L.Y - 78) / 72), ["night", "plum"], [0.10], 0.24, q=4)
    cx, cy, r = 64, 80, 32
    a.put(T.ell(cx + 6, 114, 35, 6), "black")
    for sg in (-1, 1):                                                  # it shrugs
        a.put(T.stroke([(cx + sg * (r - 4), cy + 9), (cx + sg * (r + 7), cy + 18), (cx + sg * (r + 11), cy + 4)], 4), "black")
        a.stamp(102 if sg > 0 else N - 102 - len(GLOVE[0]), cy - 15, GLOVE, {"#": "black", "c": "cream", "l": "lilac"}, flip=sg < 0)
    v = L.lit(L.ball(cx, cy, r))
    ax = T.turned(0, 0, -18)(0, 1)
    d = lambda x, y: ((x - cx) * ax[0] + (y - cy) * ax[1]) / r
    m = P.disc(cx, cy, r)
    a.put(T.rim(m, 2), "black")
    a.tone(m, v, *P.WHITE, 0.17)
    a.tone(m & field(lambda x, y: np.abs(d(x, y)) < 0.56), v, ["plum", "orange", "gold", "cream"], [-0.66, 0.02, 0.965], [0.0, 0.17, 0.0])
    a.put(P.crescent(cx, cy, r, 2.4, 46, 60) & m, "violet")
    disc = P.disc(cx, cy, 18)
    a.put(T.rim(disc, 2), "black")
    a.tone(disc, v, *P.WHITE, 0.17)
    query = T.place(T.load_mask(HERE / "word_query.txt"), cx - 7, cy - 13)
    a.put(T.rim(query, 1), "black")
    a.put(T.shift(query, 1, 1) & ~query, "black")
    a.put(query, "hot")
    a.put(query & ~T.shift(query, -1, -1), "plum")
    say(a, BOLD, "NO PICTURE", 64, 9, align="centre")
    say(a, THIN, "PRESS A TO PLAY IT ANYWAY", 64, 20, "lilac", align="centre")
    a.frame()
    return a


# ---- a folder without a cover --------------------------------------------------------

# the fifteen as they are racked, row by row down to the point (the 8 in the
# middle, a stripe and a solid in the back corners): colour, number, how its
# stripe is turned
RACK = [("gold", 9, -65), ("violet", 4, 0), ("red", 11, 35), ("blue", 2, 0), ("red", 3, 0),
        ("mint1", 6, 0), ("orange", 5, 0), ("violet", 12, 70), ("orange", 13, -20),
        ("blue", 10, 20), ("black", 8, 0), ("plum", 15, -30),
        ("plum", 7, 0), ("mint1", 14, -50),
        ("gold", 1, 0)]
DARK = {"gold": "orange", "violet": "plum", "red": "plum", "blue": "violet", "orange": "red", "mint1": "teal", "plum": "night"}
EIGHT_BALL = ["..ooo......",
              ".o###o.....",
              "oo#o#oo...v",
              "oo###oo...v",
              "oo#o#oo...v",
              ".o###o....v",
              "..ooo....vv",
              "........vv.",
              ".......vvv.",
              "vvvvvvvvv..",
              ".vvvvvv...."]


def folder():
    a = L.Art({"lilac": "#B9A4E8", "teal": "#0C8A84", "orange": "#FF9A3C", "blue": "#3C6BFF"})
    a.fill("night")
    cloth = T.box(0, 40, 128, 88)
    a.tone(cloth, 1.0 - np.hypot((L.X - 58) / 84, (L.Y - 80) / 62), ["night", "teal"], [0.10], 0.24, q=4)
    x0, y0 = 64, 60

    def rack(k, c):                                                     # its triangle, k pixels out, c off its corners
        x1, y1, y2 = 43 + k * 1.73, y0 - 8 - k, y0 + 66 + 2 * k
        return T.poly([(x0 - x1 + c, y1), (x0 + x1 - c, y1), (x0 + x1 - c / 2, y1 + c * 0.87), (x0 + c / 2, y2 - c * 0.87), (x0 - c / 2, y2 - c * 0.87),
                       (x0 - x1 + c / 2, y1 + c * 0.87)])
    wood = rack(4, 14)
    a.put(T.shift(T.grow(wood, 2), 3, 3), "night")
    a.shape(wood, "hot", w=2)
    a.put(wood & ~T.shift(wood, -1, -1), "plum")                        # lacquer: lit along the top, dark along the foot
    a.put(wood & ~T.shift(wood, 0, 1) & (YY < 60), "cream")
    a.put(T.grow(rack(0, 10), 1), "black")                              # black between the balls: no slivers of cloth
    spots = [(x0 + (i - (4 - row) / 2) * 14 + 0.5, y0 + row * 12 + 0.5) for row in range(5) for i in range(5 - row)]
    for (x, y), (c, n, turn) in zip(spots, RACK):
        if n == 8:
            a.stamp(int(x) - 4, int(y) - 4, EIGHT_BALL, {"#": "black", "o": "cream", "v": "violet"})
            a.glints[int(y) - 5:int(y) + 6, int(x) - 4:int(x) + 3] = True       # the holes of the 8 are meant
            continue
        m = T.ell(x, y, 6.5)
        low = m & ~T.ell(x - 1.6, y - 2, 6.6)
        a.put(m, c)
        a.put(low, DARK[c])
        if n < 8:
            a.stamp(int(x) - 4, int(y) - 4, ["###", "##."], {"#": "cream"})
            continue
        u, v = T.turned(0, 0, turn)(0, 1)
        for sg in (-1, 1):                                              # the white caps; one that faces away from the light is in the shade whole
            cap = m & field(lambda p, q: sg * ((p - x) * u + (q - y) * v) > 3.2)
            a.put(cap, "cream")
            a.put(cap if sg * (u * 0.6 + v * 0.8) > 0.45 else cap & low, "lilac")
    a.sign(HERE / "word_folder.txt", y=8, pad=(7, 4))
    a.frame()
    return a


# ---- how it works --------------------------------------------------------------------

LETTER = {"A": [".###.",
                "##.##",
                "##.##",
                "#####",
                "##.##",
                "##.##",
                "##.##"],
          "B": ["####.",
                "##.##",
                "##.##",
                "####.",
                "##.##",
                "##.##",
                "####."]}
UP = ["....#....",
      "...###...",
      "..#####..",
      ".#######.",
      "#########"]
SPOT = ["...#####...",
        ".#########.",
        ".#########.",
        "###########",
        "###########",
        "###########",
        "###########",
        "###########",
        ".#########.",
        ".#########.",
        "...#####..."]
EIGHT = [".#####.",
         "##...##",
         "##...##",
         ".#####.",
         "##...##",
         "##...##",
         ".#####."]


def about():
    a = L.Art({"lilac": "#B9A4E8"})
    a.fill("night")
    a.put(T.box(0, 22, 128, 43), "plum")
    a.put(T.box(0, 87, 128, 41), "plum")
    # the trackball between its four arrows
    left = ["".join(r[j] for r in UP) for j in range(9)]
    for rows, x, y in ((UP, 20, 24), (UP[::-1], 20, 58), (left, 5, 39), ([r[::-1] for r in left], 39, 39)):
        a.put(T.rim(T.text(rows, x, y), 1), "black")
        a.stamp(x, y, rows, {"#": "hot"})
    P.orb(a, 24.5, 43.5, 10.5, *P.INKY, glint=None, rim=("violet", 2.0, 46, 66))
    a.put(T.text(SPOT, 19, 38), "cream")
    a.stamp(21, 40, EIGHT, {"#": "black"})
    for ch, x, c in (("A", 13, "hot"), ("B", 73, "violet")):
        P.orb(a, x + 0.5, 76.5, 8.5, ["plum", c, "gold" if c == "hot" else "lilac"], [-0.10, 0.90], glint=None)
        a.put(T.text(SPOT, x - 5, 71), "cream")
        a.stamp(x - 2, 73, LETTER[ch], {"#": "black"})
    for s, x, y in (("GAMES", 55, 25), ("FOLDERS", 55, 45), ("PLAY", 26, 68), ("BACK", 86, 68), ("TO THE COVER", 42, 89), ("HOLD 3 SECONDS", 42, 108)):
        say(a, BOLD, s, x, y)
    for s, x, y in (("UP AND DOWN", 55, 34), ("LEFT AND RIGHT", 55, 54), ("OR OPEN", 26, 77), ("ONE STEP", 86, 77), ("THEN THIS PAGE", 42, 98),
                    ("IN A GAME: BACK HERE", 42, 117)):
        say(a, THIN, s, x, y, "lilac")
    for word, y in (("SELECT", 90), ("START", 109)):
        m = T.box(3, y, 35, 14, 6)
        a.shape(m, "cream", [(m & ~T.shift(m, -1, -3), "lilac"), (m & ~T.shift(m, 0, -1), "violet")])
        say(a, THIN, word, 20, y + 3, "black", align="centre", shadow=None)
    a.title(HERE / "word_about.txt", y=3, depth=2)
    a.frame()
    return a


# ---- the table covers.py draws from --------------------------------------------------

PAGES = {"about": about, "installed": installed, "game": game, "folder": folder, **{f"error-{n}": (lambda n=n: error(n)) for n in ERRORS}}


if __name__ == "__main__":
    for name, page in PAGES.items():
        a = page()
        print(a.check(), T.save(a, HERE.parent / "system" / f"{name}.png"))
