"""Exercise Golf's required SD pack through the real FAT reader.

    python tools/sd_test.py                 build simulator and check cards
    python tools/sd_test.py --exe PATH      reuse a simulator build

Each case runs in a fresh simulator process with a bounded timeout. No
test substitutes a host-file loader for the firmware's FAT/open/read path.
CHGame's synthetic single-file FAT16 card and full FAT16/FAT32 disk images
are both covered. Fixtures and results are kept under out/sd-test/.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import threading


GAME = Path(__file__).resolve().parents[1]
ROOT = GAME.parents[1]
OUT = GAME / "out" / "sd-test"


def chgame_tools():
    candidates = ([Path(os.environ["CHGAME_REPO"])] if os.environ.get("CHGAME_REPO") else [])
    candidates.append(ROOT.parent / "CHGame")
    for candidate in candidates:
        if (candidate / "tools" / "chsim" / "chsim.py").is_file():
            return candidate / "tools"
    raise SystemExit("CHGame checkout not found; set CHGAME_REPO")


def check_package(tools, data):
    """Use the production cart builder, serializer and SD-card preparation."""
    sys.path.insert(0, str(tools))
    from chcart import model, runtime, sources, zipio

    binary = GAME / "build" / "release" / "BLGolf.ino.bin"
    if not binary.is_file():
        raise RuntimeError("Build the release once before checking SD packaging")
    game = sources.from_sketch(GAME, binary.read_bytes())
    credits=(GAME/"sdcard/GOLF.TXT").read_bytes()
    assert game.sd == {"GOLF.DAT": data,"GOLF.TXT":credits}, "Golf must ship its data and attribution"
    cart = model.Cart(title="Golf SD test", games=[game])
    package = OUT / "BLGolf.chgame"
    zipio.write(cart, package)
    loaded = zipio.load(package)
    assert loaded.games[0].sd["GOLF.DAT"] == data, "Cart changed or omitted Golf's SD pack"
    assert loaded.games[0].sd["GOLF.TXT"] == credits, "Cart omitted the course attribution"
    files = runtime.prepare(loaded)
    assert files["GOLF.DAT"] == data, "Prepared card must place GOLF.DAT at its root"
    assert files["GOLF.TXT"] == credits, "Prepared card must retain attribution"
    print(f"PASS package: {len(data):,} bytes survive .chgame export and SD preparation")


def worker(args):
    tools = chgame_tools()
    sys.path.insert(0, str(tools / "chsim"))
    from chdrivelib import Driver, SimTransport

    os.environ["CHSD_CARD"] = args.card
    transport = SimTransport(args.exe)
    driver = Driver(transport, "BLGF")
    watchdog = threading.Timer(90, transport.p.kill)
    watchdog.daemon = True
    watchdog.start()
    try:
        driver.handshake()
        driver.cmd("L1")
        driver.frames(3)
        status = driver.query("D", "SD ")
        assert status, "Missing Golf SD diagnostic response"
        fields = status.split()
        ready = int(fields[1])
        assert ready == args.expect, f"ready={ready}, expected {args.expect}: {status}"
        state = driver.query("H", "STATE ")
        assert state, "Game did not remain responsive"
        if not args.expect:
            # A retry must remain a safe error screen with the same bad card.
            before = state.split()[1]
            driver.buttons(1)
            driver.frames(3)
            driver.buttons(0)
            driver.frames(3)
            status = driver.query("D", "SD ")
            assert int(status.split()[1]) == 0, f"Bad card accepted on retry: {status}"
            assert driver.query("H", "STATE ").split()[1] == before, "Retry escaped the card error screen"
        else:
            # A real round requests both course geometry and opponent artwork.
            driver.query("J P2", "NONE")
            driver.frames(24)
            status = driver.query("D", "SD ")
            assert int(status.split()[1]) == args.after, f"Unexpected readiness after hole load: {status}"
            if args.after:
                driver.buttons(1)
                driver.frames(3)
                driver.buttons(0)
                driver.frames(3)
                assert driver.query("H", "STATE ").split()[1] == "2", "Round did not enter play"
                # The plain pack exercises all 450 records through actual
                # device validation. Other card layouts cover first/last
                # holes, including the largest valid sector offset.
                for venue in range(int(fields[3])):
                    driver.query(f"J G{venue}", "NONE")
                    for hole in (range(18) if args.all_holes else (0, 17)):
                        driver.query(f"J P5{hole}", "NONE")
                        driver.frames(24)
                        status = driver.query("D", "SD ")
                        assert int(status.split()[1]) == 1 and int(status.split()[4]) == venue, status
                        state = driver.query("H", "STATE ")
                        assert int(state.split()[4]) == hole, f"Venue {venue}, requested hole {hole}: {state}"
                if args.eject:
                    driver.query("Z 1", "NONE")
                    driver.query("J T", "NONE")
                    driver.frames(3)
                    assert driver.query("D", "SD ").split()[1] == "0", "Ejected card read was accepted"
                    driver.query("Z 0", "NONE")
                    driver.buttons(1)
                    driver.frames(3)
                    driver.buttons(0)
                    driver.frames(3)
                    status = driver.query("D", "SD ")
                    assert status.split()[1] == "1", "Reinsert + A did not recover: " + status
        assert not transport.bugs, "Simulator diagnostics: " + " | ".join(transport.bugs)
        print(status)
    finally:
        try:
            assert transport.close() == 0, "Simulator exited with an error"
        finally:
            watchdog.cancel()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--worker", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--card", default="", help=argparse.SUPPRESS)
    parser.add_argument("--expect", type=int, help=argparse.SUPPRESS)
    parser.add_argument("--after", type=int, default=1, help=argparse.SUPPRESS)
    parser.add_argument("--eject", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--all-holes", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.worker:
        worker(args)
        return 0

    OUT.mkdir(parents=True, exist_ok=True)
    tools = chgame_tools()
    sys.path.insert(0, str(tools / "chsim"))
    sys.path.insert(0, str(tools.parent / "platform" / "board" / "arduino" / "CHGame" / "libraries" / "CHSd" / "tools"))
    import fatimg
    import chsim

    pack = GAME / "sdcard" / "GOLF.DAT"
    if not pack.is_file():
        subprocess.run([sys.executable, str(GAME / "tools" / "build_sd.py")], check=True)
    data = pack.read_bytes()
    assert data[:8] == b"BLGOLF4\0" and len(data) % 512 == 0, "Invalid generated Golf pack"
    assert struct.unpack_from("<I", data, 12)[0] * 512 == len(data), "Pack sector count disagrees with file length"
    check_package(tools, data)
    exe = args.exe or chsim.build(GAME)

    cases = [("single-file-fat16", str(pack), 1, 1), ("missing-card", "", 0, 0)]
    for name, filesystem, fragments in (("fat16", "fat16", 1), ("fragmented-fat16", "fat16", 4),
                                         ("fragmented-fat32", "fat32", 4)):
        path = OUT / (name + ".img")
        layout = fatimg.build_image(path, {"GOLF.DAT": data}, fs=filesystem,
                                    fragment={"GOLF.DAT": fragments}, decoys=True, seed=19)
        assert len(layout.runs("GOLF.DAT")) == fragments, "Fragmentation fixture is not fragmented as requested"
        cases.append((name, str(path), 1, 1))
    fragmented = OUT / "too-fragmented.img"
    layout = fatimg.build_image(fragmented, {"GOLF.DAT": data}, fs="fat16",
                                fragment={"GOLF.DAT": 5}, seed=19)
    assert len(layout.runs("GOLF.DAT")) == 5
    cases.append(("too-fragmented", str(fragmented), 0, 0))

    wrong = OUT / "wrong-file.img"
    fatimg.build_image(wrong, {"OTHER.DAT": data}, fs="fat16")
    cases.append(("missing-pack", str(wrong), 0, 0))
    mutations = {
        "bad-signature": (0, b"BROKEN!\0"),
        "bad-version": (8, struct.pack("<H", 255)),
        "zero-courses": (10, b"\0"),
        "too-many-courses": (10, b"\xff"),
        "wrong-rival-count": (11, b"\x01"),
        "wrong-layout": (16, struct.pack("<I", 999999)),
        "bad-directory-par": (512 + 16, b"\xff"),
        "bad-directory-sky": (512 + 34, b"\xff"),
        "bad-directory-palette": (512 + 36, b"\xff\xff"),
    }
    for name, (offset, replacement) in mutations.items():
        changed = bytearray(data)
        changed[offset:offset + len(replacement)] = replacement
        path = OUT / name / "GOLF.DAT"
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(changed)
        cases.append((name, str(path), 0, 0))
    for name, size in (("short-header", 20), ("truncated-pack", len(data) - 512),
                       ("truncated-final-byte", len(data) - 1)):
        path = OUT / name / "GOLF.DAT"
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(data[:size])
        cases.append((name, str(path), 0, 0))

    hole_start = struct.unpack_from("<I", data, 28)[0] * 512
    def checksum(changed):
        value=2166136261
        for byte in changed[hole_start:hole_start+1890]:
            value=((value^byte)*16777619)&0xffffffff
        struct.pack_into("<I",changed,hole_start+2044,value)
    for name, offset, value in (("hole-zero-segment",50,b"\0\0"),
            ("hole-path-overflow",2,b"\xff"), ("hole-tree-overflow",3,b"\xff"),
            ("hole-ring-overflow",4,b"\xff"), ("hole-zero-height-step",5,b"\0"),
            ("hole-vertex-overflow",8,struct.pack("<H",513)),
            ("hole-zero-grid-step",14,b"\0\0"),
            ("hole-cup-off-green",68,struct.pack("<h",32767)),
            ("hole-extreme-slope",72,b"\x7f"),
            ("hole-height-base-underflow",78,struct.pack("<h",-8001)),
            ("hole-height-sample-overflow",78,struct.pack("<hB",7999,255)),
            ("hole-moved-tee",18,struct.pack("<h",1)),
            ("hole-ring-outside-vertices",354,struct.pack("<H",512)),
            ("hole-ring-too-short",356,b"\x02"),
            ("hole-first-ring-interior",357,b"\x81"),
            ("hole-invalid-material",357,b"\x7f"),
            ("hole-inverted-ring-bounds",358,b"\xff\xff\0\0"),
            ("hole-vertex-outside-ring-bounds",358,b"\0\0\0\0")):
        changed=bytearray(data)
        changed[hole_start+offset:hole_start+offset+len(value)]=value
        checksum(changed)  # Exercise geometry validation beyond corruption detection.
        path=OUT/name/"GOLF.DAT"; path.parent.mkdir(exist_ok=True)
        path.write_bytes(changed); cases.append((name,str(path),1,0))
    changed=bytearray(data); changed[hole_start+866]^=1
    path=OUT/"hole-checksum"/"GOLF.DAT"; path.parent.mkdir(exist_ok=True)
    path.write_bytes(changed); cases.append(("hole-checksum",str(path),1,0))
    rival_start = struct.unpack_from("<I", data, 20)[0] * 512 + 2 * 1024
    for name, offset in (("opponent-invalid-colour", 8), ("opponent-invalid-accent", 9)):
        changed = bytearray(data)
        changed[rival_start + offset] = 255
        path = OUT / name / "GOLF.DAT"
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(changed)
        cases.append((name, str(path), 1, 0))

    results = []
    for name, path, expected, after in cases:
        command = [sys.executable, str(Path(__file__).resolve()), "--worker", "--exe", str(exe),
                   "--card", path, "--expect", str(expected), "--after", str(after)]
        if name == "single-file-fat16":
            command.extend(("--eject", "--all-holes"))
        try:
            result = subprocess.run(command, capture_output=True, text=True, timeout=105)
            passed = result.returncode == 0
            details = (result.stdout + result.stderr).strip()
        except subprocess.TimeoutExpired:
            passed, details = False, "Simulator failed to respond within 105 seconds"
        results.append(dict(case=name, passed=passed, detail=details))
        print(f"{'PASS' if passed else 'FAIL'} {name}: {details}", flush=True)
    (OUT / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    return int(any(not case["passed"] for case in results))


if __name__ == "__main__":
    raise SystemExit(main())
