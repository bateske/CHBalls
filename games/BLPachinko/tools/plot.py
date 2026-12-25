"""Plot out/dump.txt (from `chgame test dump POWER`): the nails and a heat
map of where the balls went, to out/plot.png. A tuning aid."""
from PIL import Image, ImageDraw

S = 2
W, H = 400, 440
img = Image.new("RGB", (W * S, H * S), (20, 10, 40))
heat = [[0] * W for _ in range(H)]
nails = []
for line in open("out/dump.txt"):
    k, x, y = line.split()
    x, y = int(x), int(y)
    if k == "N":
        nails.append((x, y))
    elif 0 <= x < W and 0 <= y < H:
        heat[y][x] += 1
px = img.load()
m = max(max(r) for r in heat) or 1
for y in range(H):
    for x in range(W):
        v = heat[y][x]
        if v:
            c = min(255, 40 + int(215 * (v / m) ** 0.35))
            for dy in range(S):
                for dx in range(S):
                    px[x * S + dx, (H - 1 - y) * S + dy] = (c, c // 2, 0)
d = ImageDraw.Draw(img)
for x, y in nails:
    d.ellipse([x * S - 2 * S, (H - 1 - y) * S - 2 * S, x * S + 2 * S, (H - 1 - y) * S + 2 * S], fill=(200, 200, 230))
img.save("out/plot.png")
