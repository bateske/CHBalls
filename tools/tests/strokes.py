"""Native line invariants, pixel study and actual CHGfx/stroke microbenchmark.

Run with the same CHSIM_CXX as the games. Timing is host-only, not MCU timing.
"""
from pathlib import Path
import os
import shlex
import shutil
import subprocess
import sys

root=Path(__file__).resolve().parents[2]
game=root/'out/lines-qa/StrokeQA'
kit=game/'src/kit'
kit.mkdir(parents=True,exist_ok=True)
(game/'tools/chsim').mkdir(parents=True,exist_ok=True)
shutil.copyfile(Path(__file__).with_name('StrokeQA')/'StrokeQA.ino',game/'StrokeQA.ino')
shutil.copyfile(Path(__file__).with_name('StrokeQA')/'Invariants.h',game/'Invariants.h')
for name in ('Neon','Fix','Stroke','View','Sphere'):
    for ext in ('.h','.cpp'):
        shutil.copyfile(root/'libraries/CHBalls/src'/(name+ext),kit/(name+ext))
shutil.copyfile(root/'libraries/CHBalls/src/BallFeatures.h',kit/'BallFeatures.h')
log=root/'out/lines-qa/benchmark.txt'
(game/'config.h').write_text(f'#define STROKE_QA_LOG "{log.as_posix()}"\n#define CHBALLS_PIXEL_ISO 1\n#define STROKE_QA_ISO 1\n',encoding='utf-8')
chgame=Path(os.environ.get('CHGAME_REPO',root.parent/'CHGame'))
subprocess.run([sys.executable,str(chgame/'tools/chgame.py'),'--sketch',str(game),
                'run',str(Path(__file__).with_name('StrokeQA')/'look.txt'),str(root/'out/lines-qa/study')],check=True)
print(log.read_text())

if '--sanitize' in sys.argv:
    # Isolate the new renderer from existing CHGfx signed-shift UB. The native
    # run above checks against the real framebuffer; this checks arithmetic.
    source=Path(__file__).with_name('StrokeQA')
    compiler=shlex.split(os.environ.get('CHSIM_CXX','c++'))
    exe=root/'out/lines-qa/stroke-host.exe'
    subprocess.run(compiler+['-std=c++17','-O2','-fsanitize=undefined',
        '-fno-sanitize-recover=undefined','-I',str(source/'host'),
        '-I',str(root/'libraries/CHBalls/src'),str(source/'host.cpp'),
        str(root/'libraries/CHBalls/src/Stroke.cpp'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
