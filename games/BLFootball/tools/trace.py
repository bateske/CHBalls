"""Draw one play from the engine: python tools/trace.py "DIVE" "COVER 2" [seed] [out.png]

Builds tools/tests/test_sim (chgame test) first if needed, runs it with
--trace and draws every player's path on a field: offense aqua, defense
hot, the ball gold, the carrier's path white. Yard lines every 5 yards.
"""
import subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]


def exe():
    for c in (ROOT / "tools" / "tests" / "build").glob("test_game*"):
        if c.suffix in (".exe", ""):
            return c
    raise SystemExit("run chgame test first")


def main():
    off, dfn = sys.argv[1], sys.argv[2]
    seed = sys.argv[3] if len(sys.argv) > 3 else "1234"
    out = Path(sys.argv[4]) if len(sys.argv) > 4 else ROOT / "out" / "trace.png"
    txt = subprocess.run([str(exe()), "--trace", off, dfn, seed], capture_output=True, text=True, cwd=ROOT).stdout
    lines = txt.split("\n")
    los = [int(v) for v in lines[0].split()[1:]]
    frames = [list(map(int, l.split()[1:])) for l in lines if l.startswith("T ")]
    end = [l for l in lines if l.startswith("END")][0]
    S = 6           # px per yard
    W, top, bot = int(53.33 * S), los[0] / 16 + 45, los[0] / 16 - 15
    H = int((top - bot) * S)
    img = Image.new("RGB", (W + 40, H + 30), (40, 110, 60))
    d = ImageDraw.Draw(img)
    def P(x, y):
        return (20 + x / 16 * S, 10 + (top - y / 16) * S)
    for yd in range(int(bot) // 5 * 5, int(top) + 1, 5):
        y = 10 + (top - yd) * S
        d.line([(20, y), (20 + W, y)], fill=(90, 160, 100))
        d.text((2, y - 5), str(yd - 10 if yd <= 60 else 110 - yd), fill=(200, 230, 200))
    d.line([P(0, los[0]), P(53.33 * 16, los[0])], fill=(80, 140, 255), width=2)
    d.line([P(0, los[0] + 160), P(53.33 * 16, los[0] + 160)], fill=(255, 220, 0), width=1)
    for i in range(10):
        pts = [P(f[7 + i * 4], f[8 + i * 4]) for f in frames]
        col = (60, 255, 200) if i < 5 else (255, 60, 120)
        if len(pts) > 1:
            d.line(pts, fill=col, width=1)
        d.ellipse([pts[0][0] - 3, pts[0][1] - 3, pts[0][0] + 3, pts[0][1] + 3], outline=col)
        d.text((pts[0][0] + 3, pts[0][1] - 4), str(i), fill=col)
        d.rectangle([pts[-1][0] - 2, pts[-1][1] - 2, pts[-1][0] + 2, pts[-1][1] + 2], fill=col)
    ball = [P(f[1], f[2]) for f in frames]
    d.line(ball, fill=(255, 210, 0), width=1)
    d.text((24, H + 12), f"{off} v {dfn}: {end}  ({len(frames) * 4} ticks)", fill=(255, 255, 255))
    out.parent.mkdir(exist_ok=True)
    img.save(out)
    print(end)




def gif(off, dfn, seed="1234", out=None):
    """The play as an animated GIF (dots, 1 frame per 4 ticks): offense aqua,
    defense hot (darker when engaged), the carrier white, the ball gold."""
    out = Path(out) if out else ROOT / "out" / "trace.gif"
    txt = subprocess.run([str(exe()), "--trace", off, dfn, seed], capture_output=True, text=True, cwd=ROOT).stdout
    lines = txt.split("\n")
    los = [int(v) for v in lines[0].split()[1:]]
    frames = [list(map(int, l.split()[1:])) for l in lines if l.startswith("T ")]
    S = 5
    top = los[0] / 16 + 35
    W, H = int(53.33 * S) + 20, 50 * S
    imgs = []
    for f in frames:
        img = Image.new("RGB", (W, H), (40, 110, 60))
        d = ImageDraw.Draw(img)
        P = lambda x, y: (10 + x / 16 * S, (top - y / 16) * S)
        for yd in range(0, 121, 5):
            y = (top - yd) * S
            if 0 <= y < H:
                d.line([(10, y), (W - 10, y)], fill=(90, 160, 100))
        d.line([P(0, los[0]), P(853, los[0])], fill=(80, 140, 255))
        for i in range(10):
            x, y, pose, st = f[7 + i * 4: 11 + i * 4]
            col = (60, 255, 200) if i < 5 else (255, 60, 120)
            if st & 4:
                col = tuple(c // 2 for c in col)
            if i == f[5]:
                col = (255, 255, 255)
            px, py = P(x, y)
            r = 2 if pose != 6 else 1
            d.ellipse([px - r, py - r, px + r, py + r], fill=col)
            d.text((px + 3, py - 5), str(i), fill=col)
        bx, by = P(f[1], f[2])
        d.rectangle([bx - 1, by - 1 - f[3] / 16 * S / 3, bx + 1, by + 1 - f[3] / 16 * S / 3], fill=(255, 210, 0))
        d.text((4, 4), f"t{f[0]}", fill=(255, 255, 255))
        imgs.append(img)
    imgs[0].save(out, save_all=True, append_images=imgs[1:], duration=66, loop=0)


if __name__ == "__main__":
    if sys.argv[1] == "--gif":
        gif(*sys.argv[2:])
    else:
        main()
