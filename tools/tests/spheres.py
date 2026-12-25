"""Check sphere symmetry/clipping and render a material study with CHGame.

    python tools/tests/spheres.py
    python tools/tests/spheres.py --features   # compare every game's shader preset

Uses CHGAME_REPO or the sibling CHGame checkout, and its usual CHSIM_CXX.
Outputs live in out/art-qa/spheres; the temporary sketch is inside out/ too.
"""
from pathlib import Path
import os
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
CHGAME = Path(os.environ.get('CHGAME_REPO', ROOT.parent / 'CHGame'))
SOURCE = Path(__file__).with_name('SphereQA')
SKETCH = ROOT / 'out/art-qa/SphereQA'
KIT = SKETCH / 'src/kit'
OUTPUT = ROOT / 'out/art-qa/spheres'


def render(name, mask=0x3ff, numbers=1, sample_numbers=1):
    (SKETCH / 'config.h').write_text(
        f'#define CHBALLS_TEXTURE_MASK {mask}\n'
        f'#define CHBALLS_BALL_NUMBERS {numbers}\n'
        f'#define SPHERE_QA_NUMBERS {sample_numbers}\n', encoding='utf-8')
    dest = OUTPUT if name == 'full' else OUTPUT / name
    subprocess.run([
        sys.executable, str(CHGAME / 'tools/chgame.py'), '--sketch', str(SKETCH),
        'run', str(SOURCE / 'look.txt'), str(dest),
    ], check=True)
    return dest / 'materials.png'


def main():
    KIT.mkdir(parents=True, exist_ok=True)
    (SKETCH / 'tools/chsim').mkdir(parents=True, exist_ok=True)
    shutil.copyfile(SOURCE / 'SphereQA.ino', SKETCH / 'SphereQA.ino')
    for name in ('Neon', 'Fix', 'Sphere'):
        for ext in ('.h', '.cpp'):
            shutil.copyfile(ROOT / 'libraries/CHBalls/src' / (name + ext), KIT / (name + ext))
    shutil.copyfile(ROOT / 'libraries/CHBalls/src/BallFeatures.h', KIT / 'BallFeatures.h')
    full = render('full')
    if '--features' not in sys.argv:
        return

    from PIL import Image, ImageChops
    sys.path.insert(0, str(ROOT / 'tools'))
    import kit
    baselines = {1: Image.open(full).convert('RGB'),
                 0: Image.open(render('unnumbered', sample_numbers=0)).convert('RGB')}
    presets = sorted(set(kit.shader_config(game) for game in kit.games()))
    for mask, numbers in presets:
        candidate = Image.open(render(f'{mask:03x}-{numbers}', mask, numbers, numbers)).convert('RGB')
        baseline = baselines[numbers]
        assert candidate.size == baseline.size
        scale = candidate.width // 128
        for kind, name in enumerate(kit.KINDS):
            if not mask & (1 << kind):
                continue
            x, y = kind % 4 * 31, kind // 4 * 34
            bounds = tuple(v * scale for v in (x + 3, y + 4, x + 31, y + 34))
            assert ImageChops.difference(candidate.crop(bounds), baseline.crop(bounds)).getbbox() is None, \
                f'{mask:03x}/{numbers}: {name} differs from the full renderer'
        print(f'PASS {mask:03x}/{numbers}: enabled materials match the full renderer', flush=True)
    print(f'PASS {len(presets)} shader presets; silhouette and clipping checks in every build')


if __name__ == '__main__':
    main()
