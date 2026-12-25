"""balls: where everything lies on a ball, before anybody lights it: how it is
turned, the soccer ball's twelve patches, the golf ball's net of dents, lines
round a sphere, stitches, the figure 8, a bowling pin's profile. props.py
paints them.

turn = (yaw, pitch, roll) in degrees; P and V are unit vectors, z toward us.
"""
from __future__ import annotations

import functools
import math

import numpy as np

import toon as T

G = (1 + 5 ** 0.5) / 2
_V = np.array([(0, a, b * G) for a in (-1, 1) for b in (-1, 1)] + [(a, b * G, 0) for a in (-1, 1) for b in (-1, 1)]
              + [(b * G, 0, a) for a in (-1, 1) for b in (-1, 1)], float)
_V /= np.linalg.norm(_V, axis=1, keepdims=True)
_SIXTH = complex(0.5, 0.75 ** 0.5)                 # a sixth of a turn


def rot(turn):
    y, p, r = (math.radians(k) for k in turn)
    Ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    Rx = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]])
    Rz = np.array([[math.cos(r), -math.sin(r), 0], [math.sin(r), math.cos(r), 0], [0, 0, 1]])
    return Rz @ Rx @ Ry


def _unit(v):
    return v / np.linalg.norm(v)


def _arc(p, q, n=8):
    """Points of the great circle from p to q."""
    t = np.linspace(0, 1, n)[:, None]
    a = p * (1 - t) + q * t
    return a / np.linalg.norm(a, axis=1, keepdims=True)


def _line(cx, cy, r, P, w):
    """A line on the ball's near side as a mask (P: unit vectors)."""
    out = np.zeros((T.N, T.N), bool)
    run = []
    for v in list(P) + [None]:
        if v is not None and v[2] > 0.0:
            run.append((cx + v[0] * r, cy + v[1] * r))
        else:
            if len(run) > 1:
                out |= T.stroke(run, w, smooth=False, cap=False)
            run = []
    return out


@functools.lru_cache(maxsize=None)
def net(h, k):
    """Where a golf ball's dents lie: an icosahedron, each face ruled in
    triangles h steps one way and k the other: 10 (hh + hk + kk) + 2 points,
    every one with six neighbours but twelve."""
    w, out = h + k * _SIXTH, {}
    near = _V @ _V.T > 0.4
    for i in range(12):
        for j in range(i + 1, 12):
            for l in range(i + 1, 12):
                if j == l or not (near[i, j] and near[j, l] and near[i, l]) or np.cross(_V[i], _V[j]) @ _V[l] < 0:
                    continue
                for a in range(-h - k, h + k + 1):
                    for b in range(h + k + 1):
                        z = (a + b * _SIXTH) / w
                        v = z.imag / _SIXTH.imag
                        u = z.real - v / 2
                        if min(u, v, 1 - u - v) > -1e-9:
                            q = _unit(_V[i] * (1 - u - v) + _V[j] * u + _V[l] * v)
                            out[tuple(np.round(q, 3) + 0.0)] = q
    return np.array(list(out.values()))


# a stitch, by the way it leans: across, down to the right, upright, up to the right
STITCH = {0: ["#####", "#####"], 1: ["##...", ".##..", "..##.", "...##"], 2: ["##", "##", "##", "##", "##"], 3: ["...##", "..##.", ".##..", "##..."]}
STITCH_S = {0: ["###"], 1: ["#..", ".#.", "..#"], 2: ["#", "#", "#"], 3: ["..#", ".#.", "#.."]}

# an 8 by its width
EIGHT = {3: ["###", "#.#", "###", "#.#", "###"],
         4: [".##.", "#..#", ".##.", "#..#", ".##."],
         5: [".###.", "##.##", ".###.", "##.##", "##.##", ".###."],
         6: [".####.", "##..##", "##..##", ".####.", "##..##", "##..##", ".####."],
         7: ["..###..", ".##.##.", ".##.##.", "..###..", ".##.##.", "##...##", "##...##", ".#####."],
         8: [".######.", "###..###", "##....##", "###..###", ".######.", "###..###", "##....##", "##....##", "###..###", ".######."],
         }


def _eight(a, x, y, k, colour):
    g = EIGHT[max(3, min(8, k))]
    a.stamp(int(round(x - len(g[0]) / 2)), int(round(y - len(g) / 2)), g, {"#": colour})


# a pin: how far up it, half its width there (of its height)
PIN = [(0.00, 0.100), (0.04, 0.125), (0.14, 0.170), (0.30, 0.205), (0.44, 0.185), (0.56, 0.130), (0.66, 0.092),
       (0.74, 0.090), (0.82, 0.118), (0.90, 0.128), (0.965, 0.095), (1.00, 0.030)]

CROSS = ["##...##", "###.###", ".#####.", "..###..", ".#####.", "###.###", "##...##"]                      # a knocked out eye
