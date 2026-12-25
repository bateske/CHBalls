"""Generate a reproducible all-hole simulator script and contact sheets.

Run once to write tools/scripts/landscapes.txt, then use chgame run with
out/landscapes and run this again to compose the 25 review sheets.
"""
from pathlib import Path
import json
from PIL import Image, ImageDraw

GAME=Path(__file__).resolve().parents[1]
courses=json.loads((GAME/'content/courses/index.json').read_text())['courses']
lines=['wait 30','tap A']
for ci,c in enumerate(courses):
    for hi in range(18):
        name=f'{ci:02}_{hi+1:02}'
        lines += [f'say JG{ci}',f'say JPS{hi}','wait 24','tap A','idle 5',
                  f'snap {name}_tee','hold B','wait 4',f'snap {name}_map','release','wait 1']
(GAME/'tools/scripts/landscapes.txt').write_text('\n'.join(lines)+'\n')
out=GAME/'out/landscapes'
if (out/'00_01_tee.png').exists():
    for ci,c in enumerate(courses):
        sheet=Image.new('RGB',(6*256,3*280),(20,15,25));draw=ImageDraw.Draw(sheet)
        for hi in range(18):
            x,y=(hi%6)*256,(hi//6)*280
            draw.text((x+4,y+4),f"{c['name']} / {hi+1}",fill='white')
            for vi,view in enumerate(('tee','map')):
                im=Image.open(out/f'{ci:02}_{hi+1:02}_{view}.png')
                im=im.resize((256,256),Image.Resampling.NEAREST) if view=='tee' else im.resize((96,96),Image.Resampling.NEAREST)
                sheet.paste(im,(x,y+20) if vi==0 else (x+160,y+180))
        sheet.save(out/f"sheet_{ci:02}_{c['id']}.png")
    # A compact first-hole comparison for all venues.
    sheet=Image.new('RGB',(5*256,5*280),(20,15,25));draw=ImageDraw.Draw(sheet)
    for ci,c in enumerate(courses):
        x,y=(ci%5)*256,(ci//5)*280
        draw.text((x+4,y+4),c['name'],fill='white')
        im=Image.open(out/f'{ci:02}_01_tee.png').resize((256,256),Image.Resampling.NEAREST)
        sheet.paste(im,(x,y+20))
    sheet.save(out/'all_courses.png')
    print(f'Wrote 25 eighteen-hole review sheets to {out}')
