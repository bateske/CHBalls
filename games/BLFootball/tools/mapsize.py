"""Where the flash goes: python tools/mapsize.py [N]  (reads build/release/*.map)

Lists the biggest input sections of the last device build by symbol, and
totals by object file. With LTO most of the game is one ltrans object, so
the symbol list is the useful half.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
txt = next((ROOT / "build" / "release").glob("*.map")).read_text(encoding="utf-8", errors="replace")
txt = txt[txt.index("Linker script and memory map"):]            # past the discarded sections
items = []
for m in re.finditer(r"^ (\.(?:text|rodata|srodata|data|sdata)\S*)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)", txt, re.M):
    name, _addr, size, f = m.groups()
    items.append((int(size, 16), name, re.split(r"[\\/]", f)[-1]))
items.sort(reverse=True)
tot = {}
for s, n, f in items:
    tot[f] = tot.get(f, 0) + s
for f, s in sorted(tot.items(), key=lambda x: -x[1])[:20]:
    print(f"{s:6d} {f}")
print("---")
for s, n, f in items[: int(sys.argv[1]) if len(sys.argv) > 1 else 50]:
    print(f"{s:6d} {n[:80]} {f}")
