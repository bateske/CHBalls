"""Regression checks for direct solo starts, unrestricted cash-out and timed play."""
import argparse
import os
from pathlib import Path
import sys
import threading

GAME = Path(__file__).resolve().parents[1]
TOOLS = Path(os.environ.get('CHGAME_REPO', GAME.parents[2] / 'CHGame')) / 'tools'
sys.path.insert(0, str(TOOLS / 'chsim'))
from chdrivelib import Driver, SimTransport
import chsim

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', type=Path)
    args = parser.parse_args()
    os.environ['CHSD_CARD'] = str(GAME / 'sdcard/PACHINKO.DAT')
    transport = SimTransport(args.exe or chsim.build(GAME))
    timer = threading.Timer(45, transport.p.kill)
    timer.daemon = True
    timer.start()
    d = Driver(transport, 'BLPC')
    try:
        d.handshake(); d.cmd('L1'); d.frames(3)
        def state():
            return list(map(int, d.query('H', 'STATE ').split()[1:]))
        def tap(mask):
            d.buttons(mask); d.frames(2); d.buttons(0); d.frames(2)
        tap(1)
        assert state()[0] == 1, 'title must open menu'
        tap(1)
        assert state()[0] == 2, 'PLAY must bypass versus screen'
        d.query('D 500', 'NONE'); d.query('X', 'NONE'); d.frames(3)
        d.query('JP0', 'NONE'); d.frames(3)
        assert state()[0] == 2
        d.buttons(2); d.frames(46); d.buttons(0); d.frames(3)
        s = state()
        assert s[0] == 4 and s[6] == 100 and s[7] == 0, s
        d.query('JP1', 'NONE'); d.query('T 1', 'NONE'); d.frames(65)
        s = state()
        assert s[0] == 4 and s[5] == 0 and s[6] == 100, s
        d.query('JP0', 'NONE'); d.query('D 0', 'NONE'); d.frames(3)
        assert state()[0] == 4 and state()[6] == 0, 'empty tray must end session'
        assert not transport.bugs, transport.bugs
        print('PASS solo: menu, direct start, cash-out below best, time expiry, bust')
    finally:
        try:
            assert transport.close() == 0
        finally:
            timer.cancel()

if __name__ == '__main__':
    main()
