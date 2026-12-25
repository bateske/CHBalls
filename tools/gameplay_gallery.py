"""Build a self-contained review gallery from every game's gameplay GIF.

Run after `chgame gif` for the games being reviewed. No network/assets server
is needed. The stills toggle uses a representative middle frame of each GIF.
"""
from pathlib import Path
from io import BytesIO
import base64
import html
import argparse
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
NAMES = {
    'BLAirHockey': 'Air Hockey', 'BLBaseball': 'Baseball',
    'BLBasket': 'Basketball', 'BLBeerPong': 'Beer Pong', 'BLBowl': 'Bowling',
    'BLDodge': 'Dodgeball', 'BLFoos': 'Foosball', 'BLFootball': 'Gridiron',
    'BLGolf': 'Golf', 'BLLawn': 'Lawn Games', 'BLMarble': 'Marble',
    'BLMiniGolf': 'Mini Golf', 'BLPachinko': 'Pachinko', 'BLPinball': 'Silver Circuit Pinball',
    'BLPong': 'Pong', 'BLPool': 'Pool', 'BLSkee': 'Skee Ball', 'BLSoccer': 'Soccer',
}


def uri(mime, data):
    return f'data:image/{mime};base64,' + base64.b64encode(data).decode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exclude', nargs='*', choices=NAMES, default=[])
    parser.add_argument('--output', type=Path, default=ROOT / 'out/gameplay-gallery.html')
    args = parser.parse_args()
    cards = []
    # Put the biggest changes first, then the rest of the collection.
    order = ['BLDodge', 'BLMiniGolf', 'BLFootball', 'BLBasket', 'BLSoccer', 'BLBaseball']
    order += [g for g in NAMES if g not in order]
    for game in order:
        if game in args.exclude:
            continue
        path = ROOT / 'games' / game / 'docs/gameplay.gif'
        raw = path.read_bytes()
        with Image.open(path) as gif:
            assert gif.n_frames > 1, f'{game} is not animated'
            gif.seek(gif.n_frames // 2)
            poster = BytesIO()
            gif.convert('RGB').save(poster, format='PNG')
        name = html.escape(NAMES[game])
        cards.append(f'<article><h2>{name}</h2><img alt="{name} gameplay" '
                     f'loading="lazy" src="{uri("gif",raw)}" '
                     f'data-still="{uri("png",poster.getvalue())}">'
                     f'<a download="{game}-gameplay.gif">Download GIF</a></article>')
    page = '''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>CHBalls — Gameplay gallery</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#101020;color:#ecf4ff;
font:16px Consolas,monospace}header{padding:28px 24px 20px;max-width:1280px;
margin:auto}h1{margin:0 0 10px;font-size:28px;color:#54edc4}p{color:#bac0d8;
line-height:1.6;margin:8px 0}button{font:inherit;color:#fff;background:#3d285e;
border:1px solid #a889e2;border-radius:6px;padding:9px 15px;margin:12px 6px 0 0;
cursor:pointer}button:hover,button:focus-visible{background:#5d398b}
a{display:inline-block;margin-top:14px;color:#54edc4}
main{max-width:1280px;margin:auto;padding:0 20px 30px;display:grid;
grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:18px}
article{background:#19162d;border:1px solid #46335d;border-radius:8px;
padding:16px;text-align:center}h2{font-size:18px;font-weight:500;margin:0 0 15px;
color:#ddd0fa}img{display:block;width:256px;height:256px;max-width:100%;
object-fit:contain;margin:auto;image-rendering:pixelated;background:#000}
</style><header><h1>GAMEPLAY</h1>
<p>GAME_COUNT games · refreshed simulator capturesEXCLUDED</p>
<p>Dodgeball's orbit and Mini Golf's isometric linework lead the gallery.
Each animation includes the title and gameplay.</p>
<button onclick="mode(true)">Animate all</button>
<button onclick="mode(false)">Show stills</button>
</header><main>''' + '\n'.join(cards) + '''</main>
<script>
const clips=[...document.querySelectorAll('img')];
for(const clip of clips){clip.dataset.animation=clip.src;clip.nextElementSibling.href=clip.src;}
function mode(play){for(const clip of clips)clip.src=play?clip.dataset.animation:clip.dataset.still;}
</script></html>'''
    excluded = ' · ' + ', '.join(NAMES[g] for g in args.exclude) + ' excluded' if args.exclude else ''
    page = page.replace('GAME_COUNT', str(len(cards))).replace('EXCLUDED', html.escape(excluded))
    out = args.output
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page, encoding='utf-8')
    print(f'{out}: {len(cards)} animated games')


if __name__ == '__main__':
    main()
