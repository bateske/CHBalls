"""solid: things with corners, for light.py. A scene of artkit's solids
(render3d: boxes, cylinders, lathes, turned and joined) is traced once and
handed back as what light.py paints from: for every pixel which material it
is and how the lamp falls on it. The colours stay the cover's own ramps.

    from artkit import render3d as R
    import solid as S
    s = S.trace(R.U(R.prim(R.box((1, 1, 1), 0.1), 0), ...), R.Camera(...))
    a.tone(s.where(0), s.v, ["plum", "hot", "cream"], [0.05, 0.9])
    s.lines(a)                                      # the line round it and where one part stands before another
"""
from __future__ import annotations

import numpy as np

import light as L
import toon as T
from artkit import render3d as R

N = T.N


class Solid:
    """mat: the material at each pixel (-1: none); v: the light on it, -1..1,
    with the shadows the scene throws on itself; n: normals (x right, y down,
    z at us); p: the point in the world; z: how far away."""

    def __init__(self, mat, v, n, p, z, sh):
        self.mat, self.v, self.n, self.p, self.z, self.sh = mat, v, n, p, z, sh

    def where(self, *mats):
        return np.isin(self.mat, mats)

    @property
    def on(self):
        return self.mat >= 0

    def lines(self, a, jump=0.35, dark="black", inside="black", w=1, where=None):
        """The line round the whole, and a line on what lies behind an edge."""
        on = self.on
        r = T.rim(on, w)
        z = np.where(on, self.z, 1e3)
        e = np.zeros((N, N), bool)
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = np.full((N, N), 1e3)
            q[max(dy, 0):N + min(dy, 0), max(dx, 0):N + min(dx, 0)] = z[max(-dy, 0):N + min(-dy, 0), max(-dx, 0):N + min(-dx, 0)]
            e |= on & (z - q > jump)                    # something nearer beside it: the line falls on the farther one
        if where is not None:
            r, e = r & where, e & where
        a.put(r, dark)
        a.put(e, inside)
        return r, e


def poly2d(points):
    """A polygon as a 2D distance field, for R.extrude."""
    q = np.array(points, float)
    e = np.roll(q, -1, 0) - q

    def f(x, y):
        p = np.stack([x, y], -1)
        d, s = np.full(len(p), 1e9), np.ones(len(p))
        for a, b, k in zip(q, np.roll(q, -1, 0), e):
            w = p - a
            t = np.clip((w @ k) / (k @ k), 0, 1)
            d = np.minimum(d, ((w - t[:, None] * k) ** 2).sum(-1))
            up, dn = p[:, 1] >= a[1], p[:, 1] < b[1]
            c = k[0] * w[:, 1] > k[1] * w[:, 0]
            s = np.where((up & dn & c) | (~up & ~dn & ~c), -s, s)
        return s * np.sqrt(d)
    return f


def trace(scene, cam, key=L.KEY, ss=3, region=None, shadow=0.75, ao=0.55, soft=14.0, steps=140, tmax=60.0):
    """The scene as the camera sees it, lit by the same lamp as the rest of
    the picture. shadow: how much light a cast shadow takes away; ao: how
    much a crease does."""
    x0, y0, x1, y1 = region or (0, 0, N, N)
    ys, xs = np.mgrid[y0 * ss:y1 * ss, x0 * ss:x1 * ss]
    X, Y = (xs.ravel() + 0.5) / ss, (ys.ravel() + 0.5) / ss
    o, d = cam.rays(X, Y)
    t, hit, mat = R._march(scene, o, d, steps, tmax, 4e-4)
    j = np.nonzero(hit)[0]
    p = o[j] + d[j] * t[j, None]
    n = R._normal(scene, p)
    lamp = cam.r * key[0] - cam.u * key[1] - cam.f * key[2]
    v = n @ lamp
    s = R._shadow(scene, p + n * 4e-3, lamp, k=soft, steps=48, tmax=14.0) if shadow else np.ones(len(p))
    occ = R._ao(scene, p, n) if ao else np.ones(len(p))
    v = v - shadow * (1 - s) * np.clip(v + 0.35, 0, 1.1) - ao * (1 - occ)
    scr = np.stack([n @ cam.r, -(n @ cam.u), -(n @ cam.f)], -1)
    # samples to pixels: the material most of them hold, and the mean over those
    px = (ys.ravel()[j] // ss) * N + xs.ravel()[j] // ss
    m = mat[j]
    kinds = int(m.max(initial=0)) + 1
    count = np.zeros((N * N, kinds + 1))
    np.add.at(count, (px, m), 1)
    count[:, kinds] = ss * ss - count[:, :kinds].sum(1)              # empty
    top = count.argmax(1)
    full = count[:, :kinds].sum(1) * 2 >= ss * ss
    top = np.where(full, count[:, :kinds].argmax(1), -1)
    use = m == top[px]
    def mean(q):
        out = np.zeros((N * N,) + q.shape[1:])
        np.add.at(out, px[use], q[use])
        k = np.maximum(np.bincount(px[use], minlength=N * N), 1)
        return out / k.reshape((-1,) + (1,) * (q.ndim - 1))
    V, S_, Z = mean(v), mean(s), mean(t[j])
    NN, PP = mean(scr), mean(p)
    NN /= np.maximum(np.linalg.norm(NN, axis=1, keepdims=True), 1e-9)
    g = lambda q: q.reshape((N, N) + q.shape[1:])
    return Solid(g(top), g(V), g(NN), g(PP), g(Z), g(S_))


def floor_shadow(scene, cam, y, key=L.KEY, k=10.0):
    """Where the scene keeps the lamp off a floor at height y: 0..1 per pixel."""
    X, Y = L.X.ravel(), L.Y.ravel()
    o, d = cam.rays(X, Y)
    t = (y - o[:, 1]) / np.where(np.abs(d[:, 1]) < 1e-9, 1e-9, d[:, 1])
    ok = t > 0
    p = o + d * np.where(ok, t, 0)[:, None]
    lamp = cam.r * key[0] - cam.u * key[1] - cam.f * key[2]
    s = R._shadow(scene, p + np.array([0, 4e-3, 0]), lamp, k=k, steps=64, tmax=16.0)
    return np.where(ok, 1 - s, 0).reshape(N, N), p.reshape(N, N, 3), ok.reshape(N, N)


def mirror(scene, cam, ball, rad, m, floor=0.0, key=L.KEY, ss=8):
    """What a polished ball shows of the scene around it, on the round mask
    `m` of the picture: every glance that meets the ball goes on from there.
    A Solid (mat -1: the floor, -2: the open air), whose p is where the glance
    ends; how near each one passes the lamp (1: into it); and where that is."""
    ys, xs = np.nonzero(m)
    x0, y0, d = xs.min(), ys.min(), xs.max() - xs.min() + 1
    c = np.array(ball, float)
    at = np.array(cam.project(c)[:2])
    r = cam.project(c + cam.r * rad)[0] - at[0]
    v, u = np.mgrid[0:d * ss, 0:d * ss]
    u, v = (u.ravel() + 0.5) / (d * ss) * 2 - 1, (v.ravel() + 0.5) / (d * ss) * 2 - 1
    k = 0.999 / np.maximum(np.hypot(u, v), 0.999)
    o, e = cam.rays(at[0] + u * k * r, at[1] + v * k * r)
    b = ((o - c) * e).sum(1)
    p = o + e * (-b - np.sqrt(np.maximum(b * b - ((o - c) ** 2).sum(1) + rad * rad, 0)))[:, None]
    n = (p - c) / np.linalg.norm(p - c, axis=1, keepdims=True)
    go = e - 2 * (e * n).sum(1)[:, None] * n
    p = p + n * 2e-3
    t, hit, mat = R._march(scene, p, go, 160, 40.0, 4e-4)
    down = np.where(go[:, 1] < -1e-6, (floor - p[:, 1]) / np.minimum(go[:, 1], -1e-6), 1e9)
    mat = np.where(hit & (t < down), mat, np.where(down < 1e9, -1, -2))
    end = p + go * np.minimum(np.where(mat == -1, down, t), 1e3)[:, None]
    lamp = cam.r * key[0] - cam.u * key[1] - cam.f * key[2]
    lit = np.zeros(len(p))
    lit[mat >= 0] = R._normal(scene, end[mat >= 0]) @ lamp
    # samples to pixels: what most of them see, and the mean over those
    cell = lambda q: q.reshape(d, ss, d, ss, -1).swapaxes(1, 2).reshape(d * d, ss * ss, -1)
    M = cell(mat)[..., 0]
    kinds = np.unique(M)
    top = kinds[(M[..., None] == kinds).sum(1).argmax(1)]
    w = (M == top[:, None])[..., None]

    def mean(q, empty):
        q = (cell(q) * w).sum(1) / w.sum(1)
        out = np.full((N, N, q.shape[1]), float(empty))
        out[y0:y0 + d, x0:x0 + d] = q.reshape(d, d, -1)
        return out
    out = np.full((N, N), -3)
    out[y0:y0 + d, x0:x0 + d] = top.reshape(d, d)
    out[~m] = -3
    see = Solid(out, mean(lit, 0)[..., 0], None, mean(end, 0), None, None)
    return see, mean(go @ lamp, 0)[..., 0], lamp
