"""Check that both SD machines and Golf coexist in one deployable cart.

Build BLPinball, BLPachinko and BLGolf releases and their SD packs first,
then run: python tools/tests/machine_cards.py

Uses CHGame's actual sketch importer, .chgame serializer, validator and
card-preparation path. Writes only out/machine-cards/; never touches a device.
"""
from __future__ import annotations

import hashlib
import argparse
import os
from pathlib import Path
import subprocess
import sys
import threading

ROOT = Path(__file__).resolve().parents[2]
CHGAME = Path(os.environ.get("CHGAME_REPO", ROOT.parent / "CHGame"))
OUT = ROOT / "out" / "machine-cards"
GAMES = (
    ("BLPinball", "PNSILVER.DAT", "ARCADE"),
    ("BLPachinko", "PACHINKO.DAT", "ARCADE"),
    ("BLGolf", "GOLF.DAT", "GOLF"),
)


def smoke_worker(name, card):
    sys.path.insert(0, str(CHGAME / "tools" / "chsim"))
    from chdrivelib import Driver, SimTransport
    ident, diagnostic, jump = {
        "BLPinball": ("BLPB", "U", "J P"),
        "BLPachinko": ("BLPC", "U", "J G0"),
        "BLGolf": ("BLGF", "D", "J P2"),
    }[name]
    os.environ["CHSD_CARD"] = str(card)
    exe = ROOT / "games" / name / "tools/chsim/build" / name / "sim.exe"
    transport = SimTransport(exe)
    driver = Driver(transport, ident)
    timer = threading.Timer(40, transport.p.kill)
    timer.daemon = True
    timer.start()
    try:
        driver.handshake()
        driver.cmd("L1")
        driver.frames(3)
        status = driver.query(diagnostic, "SD ")
        assert status and status.split()[1] == "1", f"{name}: {status}"
        if name == "BLPinball":
            assert status.split()[3] == "19", status
            driver.query("I 18", "NONE")
            driver.frames(3)
            assert driver.query("U", "SD ").endswith("39 TIDAL VAULT")
        driver.query(jump, "NONE")
        driver.frames(180)
        status = driver.query(diagnostic, "SD ")
        assert status and status.split()[1] == "1", f"{name} after starting: {status}"
        assert driver.query("H", "STATE "), f"{name}: no live state"
        assert not transport.bugs, f"{name}: {transport.bugs}"
        print(f"PASS {card.stem} {name}: {status}")
    finally:
        try:
            assert transport.close() == 0, f"{name}: simulator failed"
        finally:
            timer.cancel()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sim", action="store_true", help="also boot all three existing simulator builds on shared FAT16/FAT32 cards")
    parser.add_argument("--worker", nargs=2, metavar=("GAME", "CARD"), help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.worker:
        smoke_worker(args.worker[0], Path(args.worker[1]))
        return
    sys.path.insert(0, str(CHGAME / "tools"))
    from chcart import model, runtime, sources, zipio

    OUT.mkdir(parents=True, exist_ok=True)
    games, expected = [], {}
    for name, pack, folder in GAMES:
        sketch = ROOT / "games" / name
        # The current CHGame exporter places a release under each board.
        # Accept earlier single-image builds on an older checkout as well.
        if (sketch / "build/rev0/release" / f"{name}.ino.bin").is_file():
            game = sources.sketch_game(sketch, boards=["rev0", "rev1"], build=False)
        else:
            image = (sketch / "build/release" / f"{name}.ino.bin").read_bytes()
            game = sources.from_sketch(sketch, image)
        assert all(0 < len(image) <= 50432 for image in game.binaries.values()), name
        if name == "BLPinball":
            assert game.id == "silver-circuit" and set(game.sd) == {pack}
            assert game.sd[pack][10] == 19
        assert pack in game.sd, f"{name}: {pack} omitted from sketch packaging"
        assert game.sd[pack] == (sketch / "sdcard" / pack).read_bytes()
        for path, data in game.sd.items():
            assert path not in expected, f"SD path collision: {path}"
            expected[path] = data

        package = OUT / f"{name}.chgame"
        zipio.write(model.Cart(title=game.title, games=[game]), package)
        restored = zipio.load(package)
        assert restored.games[0].sd == game.sd, f"{name}: export changed SD content"
        assert restored.games[0].binaries == game.binaries, f"{name}: export changed firmware"
        prepared = runtime.prepare(restored)
        for path, data in game.sd.items():
            assert prepared[path] == data, f"{name}: card placement changed {path}"
        game.folder = folder
        games.append(game)
        digest = hashlib.sha256(game.sd[pack]).hexdigest()[:16]
        print(f"PASS {name}: rev0 firmware {len(game.binary()):,} B, {pack} {len(game.sd[pack]):,} B, sha256 {digest}")

    combined = OUT / "CHBalls-SD.chgame"
    zipio.write(model.Cart(title="CHBalls SD Games", author="bateske", games=games), combined)
    restored = zipio.load(combined)
    assert len(restored.games) == 3
    for device in sorted(set.intersection(*(set(g.binaries) for g in games)), reverse=True):
        prepared = runtime.prepare(restored, device=device)
        for path, data in expected.items():
            assert prepared[path] == data, f"Combined cart lost {path} on {device}"
        assert "GAMES/ARCADE/MENU.IDX" in prepared
        assert "GAMES/GOLF/MENU.IDX" in prepared
        assert sum(path.endswith(".CHG") for path in prepared) == 3
    print(f"PASS combined cart: {len(expected)} independent SD files and three games; {combined}")
    if args.sim:
        sys.path.insert(0, str(CHGAME / "platform/board/arduino/CHGame/libraries/CHSd/tools"))
        import fatimg
        for fs in ("fat16", "fat32"):
            card = OUT / f"shared-{fs}.img"
            layout = fatimg.build_image(card, prepared, fs=fs, spc=1,
                                        fragment={pack: 3 for _, pack, _ in GAMES}, decoys=True, seed=29)
            for name, pack, _ in GAMES:
                assert len(layout.runs(pack)) == 3, f"{pack}: expected three fragments"
                subprocess.run([sys.executable, str(Path(__file__).resolve()), "--worker", name, str(card)],
                               check=True, timeout=45)


if __name__ == "__main__":
    main()
