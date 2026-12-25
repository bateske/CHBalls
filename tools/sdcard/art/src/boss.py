"""boss: the 8 ball with the gold tooth, who runs the hall. The splash and the
README's banner draw him from here.

    boss(a, 64, 90)                 a: light.Art; radius 27, the size his face is drawn for
    boss(a, 64, 90, wink=True, look=2)

Black lacquer under the hall's lamp: a sheen at the upper left, violet light
from the floor along his foot. His face is a few cuts in the paint.
"""
from __future__ import annotations

import light as L
import props as P
import toon as T

R = 27


def boss(a, cx, cy, wink=False, look=0):
    """look: -2..2, which way he is looking. Black line two pixels round."""
    ox, oy = cx - 64, cy - 90
    q = lambda pts: [(x + ox, y + oy) for x, y in pts]
    m, n = P.disc(cx, cy, R), L.ball(cx, cy, R)
    v = L.lit(n)
    a.put(T.rim(m, 2), "black")
    a.tone(m, v, ["black", "night", "plum"], [0.16, 0.86], [0.17, 0.06])
    a.put(P.crescent(cx, cy, R, 3.0, 44, 74) & m, "violet")
    a.put(P.crescent(cx, cy, R, 1.4, 44, 40) & m, "lilac")
    a.put(T.ell(cx - 15.5, cy - 15.5, 5.0, 2.2, -45) & m, "cream")
    a.put(T.box(round(cx - 22), round(cy - 10), 2, 2) & m, "cream")
    a.tone(T.ell(65 + ox, 71.5 + oy, 7.6, 6.8), v, *P.WHITE, 0.0)
    a.stamp(63 + ox, 68 + oy, ["####", "#..#", ".##.", "#..#", "#..#", "####"], {"#": "black"})
    # sly eyes, a lid's shadow across the top of each
    eyes = (([(47, 81), (61, 87), (60, 92), (55, 94), (49, 91)], (54, 87)), ([(82, 79.5), (68, 86), (69, 91), (74, 93), (80, 90)], (71, 86)))
    for i, (pts, px) in enumerate(eyes):
        if wink and i == 1:
            a.put(T.stroke(q([(68, 90), (75, 86.5), (82, 87.5)]), 2.4), "mint2")
            continue
        e = T.poly(q(pts))
        a.put(e, "mint2")
        a.put(e & ~T.shift(e, 0, 1), "lilac")
        a.put(T.box(px[0] + ox + look, px[1] + oy, 4, 5, 1) & e, "black")
    # the grin: a row of teeth, shaded at the corner of the mouth, one of them gold
    grin = T.blob(q([(48, 97), (56, 100.5), (65, 101), (74, 98.5), (81, 93.5), (79.5, 100), (73, 105.5), (64, 107.5), (55, 106), (50, 102)]))
    a.tone(grin, v, *P.WHITE, 0.0)
    a.put(grin & ~T.shift(grin, 0, -2), "lilac")
    tooth = grin & T.box(71 + ox, 90 + oy, 5, 24)
    a.put(tooth, "gold")
    a.put(tooth & ~T.shift(tooth, 0, 2), "cream")
    for x in (53, 59, 65, 70, 76):
        a.put(T.box(x + ox, 90 + oy, 1, 24) & grin, "black")
    return m
