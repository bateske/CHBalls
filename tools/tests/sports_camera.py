"""Exercise the real four-game cameras through deterministic simulator play.

Requires the sibling CHGame checkout (or CHGAME_REPO) and CHSIM_CXX.
Writes near/far captures and a measured camera range per game.
"""
import json
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHGAME = Path(os.environ.get('CHGAME_REPO', ROOT.parent / 'CHGame'))
sys.path.insert(0, str(CHGAME / 'tools/chsim'))
from chsim import build
from chdrivelib import Driver, SimTransport
from fbimage import to_image


def check(game, ident):
    out = ROOT / 'games' / game / 'out/camera-tracking'
    out.mkdir(parents=True, exist_ok=True)
    transport = SimTransport(build(ROOT / 'games' / game))
    d = Driver(transport, ident)
    samples = []
    low, high = 10000, -10000
    try:
        d.handshake()
        d.cmd('JP')
        d.cmd('JG')
        d.cmd('C 1')
        for _ in range(180):
            d.frames(12)
            x, y, scale = map(int, d.query('I', 'CAM').split()[1:])
            samples.append((x, y, scale))
            if y < low or y > high:
                im = to_image(d.shot())
                if y < low:
                    im.save(out / 'near.png')
                    low = y
                if y > high:
                    im.save(out / 'far.png')
                    high = y
        assert high - low > 400, (game, 'no meaningful vertical follow', low, high)
        assert max(s[2] for s in samples) >= 2900, (game, 'action camera did not zoom in')
        assert all(1150 <= s[2] <= 3250 for s in samples), (game, 'zoom outside safe range')
        # Reading/rendering screenshots must never advance camera smoothing.
        before = d.query('I', 'CAM')
        d.shot()
        d.shot()
        assert d.query('I', 'CAM') == before, (game, 'redraw moved camera')
    finally:
        transport.close()
    result = dict(game=game, vertical_range=[low, high],
                  scale_range=[min(s[2] for s in samples), max(s[2] for s in samples)],
                  frames=2160)
    (out / 'measurements.json').write_text(json.dumps(result, indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    for game, ident in [('BLBasket', 'BLBK'), ('BLSoccer', 'BLSC'),
                        ('BLBaseball', 'BLBB')]:
        check(game, ident)
