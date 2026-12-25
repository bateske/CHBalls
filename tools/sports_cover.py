"""Deterministic pixel covers using the collection's own palette and player poses.
The sprite recipe stays in BLDodge/tools/art/players.py. No external assets.
"""
from pathlib import Path
import importlib.util
import math
import os
import sys
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('players', ROOT / 'games/BLDodge/tools/art/players.py')
players = importlib.util.module_from_spec(spec)
spec.loader.exec_module(players)
sys.path.insert(0, str(Path(os.environ.get('CHGAME_REPO', ROOT.parent / 'CHGame')) / 'tools'))
import boxart

# Eleven custom colours plus the menu's cream, black and cycling magenta.
INK='#000000'; WHITE='#FFF4D6'; NIGHT='#221133'; PLUM='#662255'; VIOLET='#9955FF'
AQUA='#33FFCC'; HOT='#FF3377'; GOLD='#FFDD22'; ORANGE='#FF8811'; PEACH='#FFBB88'
CHROME='#BBBBEE'; GRASS='#227744'; FIELD='#33AA55'; CYCLE='#FF00FF'
COL = {0:INK,1:WHITE,5:CHROME,6:HOT,7:PLUM,8:GOLD,9:ORANGE,10:VIOLET,11:NIGHT,12:PEACH,13:AQUA}
FONT = dict(zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ',[
'010101111101101','110101110101110','011100100100011','110101101101110','111100110100111','111100110100100',
'011100101101011','101101111101101','111010010010111','001001001101010','101101110101101','100100100100111',
'101111111101101','101111111111101','010101101101010','110101110100100','010101101111011','110101110101101',
'011100010001110','111010010010010','101101101101111','101101101101010','101101111111101','101101010101101',
'101101010010010','111001010100111']))

def title(d, word):
    scale = 3; x0 = (128 - (len(word)*4-1)*scale)//2
    for shadow,col in [(2,PLUM),(1,CYCLE),(0,AQUA)]:
        for n,ch in enumerate(word):
            for k,on in enumerate(FONT[ch]):
                if on == '1':
                    x=x0+(n*4+k%3)*scale+shadow; y=9+(k//3)*scale+shadow
                    d.rectangle((x,y,x+2,y+2),fill=WHITE if not shadow and k//3 == 0 else col)

def stamp(im, name, x0, y0, jersey, scale=3):
    canvas,_=players.named_pose(name); d=ImageDraw.Draw(im)
    for y,row in enumerate(canvas.px):
        for x,c in enumerate(row):
            if c is not None:
                d.rectangle((x0+x*scale,y0+y*scale,x0+(x+1)*scale-1,y0+(y+1)*scale-1),fill=jersey if c==6 else COL[c])

def ball(im, kind, cx, cy, radius):
    p=im.load()
    palette = [PLUM, ORANGE, GOLD] if kind in (1,3) else [VIOLET, CHROME, WHITE]
    for y in range(max(0,cy-radius),min(128,cy+radius+1)):
        for x in range(max(0,cx-radius),min(128,cx+radius+1)):
            nx=(x-cx)/radius; ny=(y-cy)/radius; rr=nx*nx+ny*ny
            if rr>1: continue
            nz=math.sqrt(1-rr); lit=-nx*.4-ny*.5+nz*.65
            col=palette[0 if lit<.1 else 1 if lit<.6 else 2]
            if kind==0 and ((nx+.2)**2+(ny+.25)**2<.12 or (nx-.65)**2+(ny-.45)**2<.08): col=PLUM
            if kind==1 and (abs(nx*nx-ny*ny-nz*.4)<.09 or abs(nx+.12)<.055): col=INK
            if kind==2 and abs(nx*nx-ny*ny-nz*.5)<.08: col=HOT
            if kind==3 and abs(ny)<.04 and abs(nx)<.55: col=WHITE
            p[x,y]=tuple(int(col[i:i+2],16) for i in (1,3,5))

def draw(kind, word):
    im=Image.new('RGB',(128,128),NIGHT); d=ImageDraw.Draw(im)
    for y in range(38,128,12): d.line((0,y,127,y),fill=PLUM)
    for x in range(-64,200,24): d.line((64,35,x,127),fill=VIOLET)
    d.polygon([(15,64),(107,54),(127,119),(1,125)],fill=PLUM if kind==1 else GRASS,outline=AQUA)
    for x in (25,48,73,98): d.line((x,64,x-10,123),fill=CHROME)
    if kind==1:
        d.rectangle((94,41,113,51),outline=WHITE); d.ellipse((92,53,110,59),outline=HOT,width=2)
    elif kind==2:
        d.polygon([(64,74),(100,93),(64,118),(29,97)],fill=ORANGE,outline=WHITE)
    elif kind==0:
        d.rectangle((91,53,118,73),outline=WHITE,width=2)
    stamp(im,'throw' if kind in (0,2,3) else 'catch',19,47,AQUA)
    stamp(im,'run1',79,66,GOLD,2)
    # Oversized foreground ball, motion streaks and a comic impact fan.
    d.polygon([(68,84),(62,65),(79,73),(94,61),(93,79),(119,83),(104,95),(121,115),(95,109),(82,124),(76,106),(53,110)],fill=HOT)
    ball(im,kind,87,96,20)
    title(d,word); d.rectangle((1,1,126,126),outline=CYCLE)
    return im

def save(kind, game, word):
    target=ROOT/'games'/game/'docs/cart.png'; target.parent.mkdir(parents=True,exist_ok=True)
    return boxart.save(draw(kind,word),target)

if __name__=='__main__':
    for kind,(game,word) in enumerate([('BLSoccer','SOCCER'),('BLBasket','HOOPS'),('BLBaseball','BASEBALL'),('BLFootball','GRIDIRON')]): print(save(kind,game,word))
    print(boxart.save(draw(0,'SPORTS'),ROOT/'tools/sdcard/art/sports.png'))
