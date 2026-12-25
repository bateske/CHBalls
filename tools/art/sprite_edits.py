"""Hand-edited, palette-indexed overrides applied after the procedural recipes.

Imported by tools/sports_sprites.py --import-atlas. Each row uses 0..e for
Neon slots and '.' for transparency. Original sprite origins/hand anchors
are retained when an edit extends a sprite to the right or bottom.
"""
import json
from pathlib import Path

PATH = Path(__file__).with_name('sprite_edits.json')


def apply(canvas, source, symbol):
    edits = json.loads(PATH.read_text(encoding='utf-8')) if PATH.exists() else {}
    rows = edits.get(source, {}).get(symbol)
    if rows is not None:
        assert rows and all(len(row) == len(rows[0]) for row in rows)
        canvas.w, canvas.h = len(rows[0]), len(rows)
        canvas.px = [[None if c == '.' else int(c, 16) for c in row] for row in rows]
    return canvas
