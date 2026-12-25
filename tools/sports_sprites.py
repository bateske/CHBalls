"""Export the sprite4 assets actually drawn by the four team sports.

Run python tools/sports_sprites.py. Decodes the checked-in RLE bytes, so
the atlas is an exact export, not a repaint of the source recipes.
Run with --import-atlas to apply edited atlas.png to the source recipes,
regenerate both art libraries, and sync every game. Existing atlas.png is
never overwritten; --export-atlas explicitly replaces it from packed data.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'docs/sports-sprites'
GAMES = ['BLBasket', 'BLSoccer', 'BLBaseball']
KIT_GAMES = sorted(p.name for p in (ROOT / 'games').iterdir() if (p / (p.name + '.ino')).exists())
PORTRAIT_GAMES = [g for g in KIT_GAMES if g not in ('BLDodge', 'BLGolf', 'BLPinball')]
PALETTE = [0x000, 0xFFF, 0x034, 0x077, 0x3CB, 0xBBE, 0xF37, 0x625,
           0xFD2, 0xF81, 0x95F, 0x213, 0xFB8, 0x3FC, 0x95F, 0xFD2]
POSES = ['STAND', 'RUN1', 'RUN2', 'WIND', 'THROW', 'CATCH', 'DODGE', 'HIT', 'CHEER']
RIVALS = ['VEX', 'BLAZE', 'BIRDIE', 'PIXEL', 'NANA', 'BRICK']
DISPLAY_NAMES = {'BIRDIE': 'CHIP', 'PIXEL': 'LIAM', 'BRICK': 'CHAZ'}


def arrays(path):
    text = (ROOT / path).read_text(encoding='utf-8')
    return {name: [int(n) for n in re.findall(r'\d+', body)]
            for name, body in re.findall(
                r'static const uint8_t (\w+)\[\d+\]\s*=\s*\{([^}]+)\}', text)}


def decode(data):
    w, h = data[:2]
    im = Image.new('RGBA', (w, h))
    pos = 2
    for y in range(h):
        count = data[pos]
        pos += 1
        x = 0
        for run in data[pos:pos + count]:
            length, colour = (run >> 4) + 1, run & 15
            assert x + length <= w
            if colour != 15:
                rgb = PALETTE[colour]
                rgba = ((rgb >> 8) * 17, ((rgb >> 4) & 15) * 17, (rgb & 15) * 17, 255)
                for xx in range(x, x + length):
                    im.putpixel((xx, y), rgba)
            x += length
        pos += count
    assert pos == len(data)
    return im


def import_atlas():
    manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
    edited = Image.open(OUT / 'atlas.png').convert('RGBA')
    if edited.size != (320, 96):
        raise ValueError('Keep atlas.png at its native 320x96 size.')
    rgb = [((c >> 8) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17) for c in PALETTE[:15]]
    path = ROOT / 'tools/art/sprite_edits.json'
    edits = json.loads(path.read_text(encoding='utf-8')) if path.exists() else {}
    covered = Image.new('1', edited.size)
    changed = []
    for asset in manifest['assets']:
        x, y, w, h = asset['rect']
        cell = edited.crop((x, y, x + 32, y + 32))
        bounds = cell.getchannel('A').getbbox()
        if bounds:
            w, h = max(w, bounds[2]), max(h, bounds[3])
        covered.paste(1, (x, y, x + 32, y + 32))
        old_data = arrays(asset['source'])[asset['symbol']]
        old = decode(old_data)
        # Recover original indices too: slots 10 and 14 have the same base RGB.
        old_rows, pos = [], 2
        for _ in range(old_data[1]):
            count = old_data[pos]
            row = []
            for run in old_data[pos + 1:pos + 1 + count]:
                row.extend([run & 15] * ((run >> 4) + 1))
            old_rows.append(row + [15] * (old.width - len(row)))
            pos += count + 1
        rows, differs = [], (w, h) != old.size
        for yy in range(h):
            row = ''
            for xx in range(w):
                pixel = cell.getpixel((xx, yy))
                previous = old.getpixel((xx, yy)) if xx < old.width and yy < old.height else (0, 0, 0, 0)
                differs |= (pixel[3] != previous[3] or (pixel[3] and pixel[:3] != previous[:3]))
                if pixel[3] == 0:
                    row += '.'
                elif pixel[3] != 255 or pixel[:3] not in rgb:
                    raise ValueError(f"{asset['name']} ({xx},{yy}): use opaque Neon palette colours or full transparency, got {pixel}")
                else:
                    index = old_rows[yy][xx] if pixel == previous else rgb.index(pixel[:3])
                    row += format(index, 'x')
            rows.append(row)
        if differs:
            edits.setdefault(asset['source'], {})[asset['symbol']] = rows
            changed.append(asset['name'])
    for y in range(edited.height):
        for x in range(edited.width):
            if edited.getpixel((x, y))[3] and not covered.getpixel((x, y)):
                raise ValueError(f'Pixel ({x},{y}) is outside the named atlas cells.')
    # Validate every cell before writing anything. Keep the user's PNG intact.
    path.write_text(json.dumps(edits, indent=2) + '\n', encoding='utf-8')
    for script in ['games/BLDodge/tools/art/players.py', 'tools/art/rivals.py',
                   'tools/sports.py', 'tools/kit.py']:
        subprocess.run([sys.executable, str(ROOT / script)], check=True, cwd=ROOT)
    print('Imported: ' + (', '.join(changed) if changed else 'already up to date'))
    # The packed output must reproduce every imported cell, including overhangs.
    for asset in manifest['assets']:
        actual = decode(arrays(asset['source'])[asset['symbol']])
        x, y = asset['rect'][:2]
        expected = edited.crop((x, y, x + actual.width, y + actual.height))
        for yy in range(actual.height):
            for xx in range(actual.width):
                a, b = actual.getpixel((xx, yy)), expected.getpixel((xx, yy))
                assert a[3] == b[3] and (not a[3] or a[:3] == b[:3]), asset['name']


def main():
    if '--import-atlas' in sys.argv:
        import_atlas()
    OUT.mkdir(parents=True, exist_ok=True)
    player_source = 'games/BLDodge/Art.cpp'
    rival_source = 'libraries/CHBalls/src/RivalArt.cpp'
    players, rivals = arrays(player_source), arrays(rival_source)
    groups = [
        ('PLAYER POSES / 13 x 18 / shared Dodgeball source',
         [(name, 'P_' + name, player_source, players) for name in POSES]),
        ('RIVAL PORTRAITS / 24 x 24 / shared CHBalls kit',
         [(DISPLAY_NAMES.get(name, name), 'P_' + name, rival_source, rivals) for name in RIVALS]),
        ('EXPRESSION PATCHES / shared CHBalls kit / eyes are painted in the portraits',
         [(name, name, rival_source, rivals) for name in ['MOUTH_SMILE', 'MOUTH_GRIN', 'MOUTH_FROWN']]),
    ]
    atlas = Image.new('RGBA', (320, 96))
    sheet = Image.new('RGB', (1120, 688), '#171326')
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype('C:/Windows/Fonts/consola.ttf', 15)
        title = ImageFont.truetype('C:/Windows/Fonts/consolab.ttf', 25)
    except OSError:
        font = ImageFont.load_default(size=15)
        title = ImageFont.load_default(size=25)
    draw.text((24, 20), 'CHBALLS / SPORTS SPRITE ASSETS', font=title, fill='#ffffff')
    draw.text((24, 56), 'Basketball  /  Soccer  /  Football  /  Baseball', font=font, fill='#33ffcc')
    draw.text((24, 81), '18 source sprites. Exact exported pixels.', font=font, fill='#bbbbee')
    records = []
    for row, (heading, entries) in enumerate(groups):
        top = 124 + row * 154
        draw.text((24, top), heading, font=font, fill='#ffdd22')
        for col, (label, symbol, source, collection) in enumerate(entries):
            im = decode(collection[symbol])
            x, y = col * 32, row * 32
            atlas.paste(im, (x, y))
            used_by = ['BLBasket', 'BLSoccer'] if label == 'WIND' else [] if label == 'DODGE' else GAMES
            shared_by = GAMES + ['BLDodge'] if row == 0 else KIT_GAMES
            used_by = used_by + ['BLDodge'] if row == 0 else PORTRAIT_GAMES
            records.append(dict(name=label, symbol=symbol, source=source,
                                rect=[x, y, *im.size], source_shared_by=shared_by, used_by=used_by))
            left = 24 + col * 109
            draw.rectangle((left, top + 30, left + 99, top + 131), fill='#302b42')
            preview = im.resize((im.width * 4, im.height * 4), Image.Resampling.NEAREST)
            sheet.paste(preview, (left + (100 - preview.width) // 2, top + 33), preview)
            draw.text((left, top + 135), label, font=font, fill='#ffffff')
    draw.text((24, 601), 'WIND: basketball/soccer. DODGE: football. Others: all four.', font=font, fill='#33ffcc')
    draw.text((24, 627), 'Balls, crowds, caps, helmets, bats, arrows, fields and effects are drawn in code.', font=font, fill='#bbbbee')
    draw.text((24, 653), 'Poses also used by Dodgeball; small portraits by 15 games. Full usage: manifest.json.', font=font, fill='#bbbbee')
    if not (OUT / 'atlas.png').exists() or '--export-atlas' in sys.argv:
        atlas.save(OUT / 'atlas.png')
    preview_path = OUT / 'sprite-sheet.tmp.png'
    sheet.save(preview_path)
    preview_path.replace(OUT / 'sprite-sheet.png')
    manifest = dict(
        atlas='atlas.png', preview='sprite-sheet.png', cell_size=[32, 32],
        palette_rgb444=[f'{c:03x}' for c in PALETTE], transparent_index=15,
        assets=records,
        sharing={
            'players': 'All four sports carry the same BLDodge pose table. Seven poses are used by every sport, WIND by basketball/soccer, and DODGE by football. SIT is unused. Team, hair and shorts colours are remapped at runtime.',
            'portraits': 'The six rivals and mouth patches come from the common CHBalls kit, also used elsewhere in the collection.',
            'sport_specific_sprites': 'None. Soccer kick legs, football helmets, baseball caps/bats and jersey highlights are procedural overlays in Arena.cpp::player.',
        },
        procedural={
            'balls': 'Sphere.cpp shades and rotates the balls per pixel; soccer uses SOCCER, the other three use SEAM with different colours. No stored ball sprite.',
            'venue': 'Arena.cpp draws crowds, benches, goals, hoops, uprights, bases and fields with geometry primitives.',
            'effects_and_ui': 'Selection arrows, shadows, trails, impact rings, fire, pops and text are drawn at runtime, not packed sprites.',
        },
        excluded_unused=['Art.cpp P_SIT is in the shared pose table but never selected by these four games.',
                         'Art.cpp BIG portraits and BIG expression patches are copied but never drawn by these four games.',
                         'RivalArt.cpp MOUTH_FLAT and MOUTH_O are not selected by rivals::portrait.',
                         'Cart cover PNGs are launcher artwork, not in-game sprites.'],
    )
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(f'Exported {len(records)} sprites with per-game usage to {OUT}')


if __name__ == '__main__':
    main()
