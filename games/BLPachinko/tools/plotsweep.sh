#!/bin/sh
# Tuning aid: plot the balls' paths at several powers into out/plots.png.
for p in "$@"; do chgame test dump $p >/dev/null 2>&1; python tools/plot.py; cp out/plot.png out/plot_$p.png; done
python -c "
import sys
from PIL import Image
ps=sys.argv[1:]
ims=[Image.open(f'out/plot_{p}.png').resize((300,330)) for p in ps]
s=Image.new('RGB',(300*len(ims),330))
for i,im in enumerate(ims): s.paste(im,(i*300,0))
s.save('out/plots.png')" "$@"
