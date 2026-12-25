"""Finish the generated title on the device grid; ordinary SD builds need no PIL.

The saved ImageGen painting and prompt are in content/art/title-source.
This authoring step reduces it to the existing palette, adds deliberate
final-grid corrections, assigns the animated gold slot after quantizing and
puts the cover's lettering (tools/art/title.txt) in place of the painted one,
as every title of the collection has it (logos.draw(), in the repository's
tools/): white fading to aqua to violet, its tube in the slot that cycles.
Run explicitly to regenerate title.4bpp and its indexed PNG review master,
then tools/build_sd.py.
"""
from pathlib import Path
import sys
from PIL import Image
import numpy as np
from sd_art import PALETTE, NIGHT, WHITE, GOLD, PEACH, CHROME, HOT, PLUM, FXB

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'content/art'
sys.path.insert(0,str(ROOT.parents[1]/'tools'))
import logos

def build():
    palette=np.array([[(c>>8&15)*17,(c>>4&15)*17,(c&15)*17] for c in PALETTE],dtype=np.int32)
    source=Image.open(ART/'title-source/generated.png').convert('RGB')
    rgb=np.asarray(source.resize((128,128),Image.Resampling.LANCZOS)).astype(np.int32)
    delta=rgb[:,:,None,:]-palette[None,None,:14,:]
    pixels=np.sum(delta*delta*np.array([2,3,2]),axis=3).argmin(axis=2).astype('uint8')
    # The painted lettering gives way to the night sky it stood on.
    pixels[5:33,17:118]=NIGHT
    # A few placed horizon lights and the flag's warm seam, kept one pixel.
    for x,y in ((48,57),(57,56),(83,57),(89,54)):
        if pixels[y,x] in (PLUM,HOT):pixels[y,x]=PEACH
    # Broken reflection rungs widen toward the foreground. Only selected
    # existing lit water pixels animate: no rainbow slot on natural surfaces.
    glints=((65,56,4),(69,57,2),(63,60,3),(68,61,2),
            (61,63,4),(57,66,3),(61,67,2),(55,70,3),
            (50,74,2),(47,78,3),(45,82,2),(42,86,3))
    for x,y,w in glints:
        for xx in range(x,x+w):
            if pixels[y,xx] in (WHITE,GOLD,PEACH,CHROME):pixels[y,xx]=FXB
    # Separate tiny gleams on the sun and the ball; the large fills stay still.
    for x,y in ((71,36),(72,36),(69,37),(77,37),(66,39),(20,82),(21,82)):
        if pixels[y,x] in (WHITE,GOLD,PEACH,CHROME):pixels[y,x]=FXB
    # Device owns the prompt strip, so keep it entirely free of illustration.
    pixels[112:]=NIGHT
    assert not np.any(pixels==14)
    logos.draw(pixels,logos.load(ROOT/'tools/art/title.txt'),4)
    raw=(pixels[:,0::2] | (pixels[:,1::2]<<4)).tobytes()
    assert len(raw)==8192 and 8<=np.count_nonzero(pixels==FXB)<=80
    im=Image.fromarray(pixels,mode='P')
    im.putpalette(list(palette.astype('uint8').flatten())+[0]*720)
    im.save(ART/'title.png')
    im.resize((512,512),Image.Resampling.NEAREST).save(ART/'title-preview.png')
    (ART/'title.4bpp').write_bytes(raw)
    print(f'Title: 128x128, {len(raw)} bytes, {np.count_nonzero(pixels==FXB)} gold shimmer pixels')

if __name__=='__main__':build()
