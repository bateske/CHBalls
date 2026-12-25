"""Build the required, versioned Golf content pack from baked real courses.

Run from anywhere. sdcard/GOLF.DAT is deployed at the card's root by chcart.
All integers are little-endian. Sector layout: header0, directory1..4,
title5..20, rivals21..32, then2 sky sectors/course, 72 hole sectors/course,
16 postcard sectors/course, and one scenery sector/course (format v4).
"""
from pathlib import Path
import struct, hashlib, json
from real_courses import build_real_courses
from course_direction import build_course_art

ROOT=Path(__file__).resolve().parents[1]
ROSTER=[
 ('VEX',10,13,0,150,70,[80,130,185], ['RACK EM.','YOUR BREAK.','CLEAN.','TEXTBOOK.','HM.','SLOPPY.','PAY UP.','TOO EASY.','LUCKY ROLL.','WELL PLAYED']),
 ('BLAZE',9,6,1,240,200,[80,130,185], ['LETS BURN!','FEEL HEAT','SMOKIN!','BOOM!','ARGH!','NO WAY!','ON FIRE!','UNSTOPPABLE','REMATCH!','FLUKE!']),
 ('CHIP',13,8,2,120,90,[150,205,245], ['FORE!','NICE DAY.','PURE.','IN THE CUP.','OFF LINE.','BAD LIE.','UNDER PAR.','BIRDIE!','GOOD GAME.','WELL DONE.']),
 ('LIAM',6,10,3,200,230,[80,130,185], ['GAME ON!','PRESS START','COMBO!','1-UP!','LAG!','UGH!','HIGH SCORE!','GG EZ','CONTINUE?','NO FAIR!']),
 ('NANA',12,5,4,90,40,[110,165,215], ['HELLO DEAR.','TEA FIRST?','LOVELY.','THERE WE GO','OH DEAR.','MY HIP!','COOKIES?','SWEETIE.','GOOD FOR U','OH WELL.']),
 ('CHAZ',8,9,5,255,160,[80,130,185], ['YOU READY?','BRING IT!','YEAH!','BEAST MODE','WHAT?!','RIGGED!','CHAMP!','WHOS NEXT?','RAAAH!','BEST OF 3!']),
]
def text(s,n):
    b=s.encode('ascii'); assert len(b)<n,(s,n)
    return b.ljust(n,b'\0')
def build():
    courses=build_real_courses(); art=build_course_art(courses)
    assert 1<=len(courses)<=25
    header=bytearray(512); header[:8]=b'BLGOLF4\0'
    postcard=33+74*len(courses)
    scenery=postcard+16*len(courses)
    struct.pack_into('<HBBIIIIIII',header,8,4,len(courses),6,scenery+len(courses),5,21,33,33+2*len(courses),postcard,scenery)
    directory=bytearray(2048)
    for i,c in enumerate(courses):
        b=i*64; directory[b:b+16]=text(c['name'],16)
        assert len(c['pars'])==18 and all(3<=p<=5 for p in c['pars'])
        directory[b+16:b+34]=bytes(c['pars']); directory[b+34]=c.get('skyId',i)
        struct.pack_into('<9H',directory,b+36,*c['palette'])
    assert len(art['title'])==8192 and len(art['portraits'])==6 and len(art['skies'])==len(courses)
    parts=[header,directory,art['title']]
    for i,(name,col,accent,home,power,nerve,skill,lines) in enumerate(ROSTER):
        b=bytearray(1024); b[:8]=text(name,8); b[8:16]=bytes([col,accent,home,power,nerve,*skill])
        for j,line in enumerate(lines): b[32+j*12:44+j*12]=text(line,12)
        assert len(art['portraits'][i])==864
        b[160:]=art['portraits'][i]; parts.append(b)
    for b in art['skies']: assert len(b)==1024; parts.append(b)
    for c in courses:
        assert len(c['holes'])==18
        for b in c['holes']: assert len(b)==2048; parts.append(b)
    for c in courses:
        b=(ROOT/'content/courses'/f"{c['id']}.4bpp").read_bytes()
        assert len(b)==8192; parts.append(b)
    assert len(art['scenery'])==len(courses)
    for b in art['scenery']: assert len(b)==512; parts.append(b)
    blob=b''.join(parts); assert len(blob)==(33+91*len(courses))*512
    target=ROOT/'sdcard/GOLF.DAT'; target.parent.mkdir(exist_ok=True)
    if not target.exists() or target.read_bytes()!=blob: target.write_bytes(blob)
    credits=('GOLF WORLD 25 — SIMPLIFIED GAME DATA\n\n'
             'Derived from the supplied Golf World 25 database. Source and conversion\n'
             'provenance: CHBalls/games/BLGolf/content/courses. Original archives remain\n'
             'unchanged. Layouts are illustrated arcade interpretations: mown approaches,\n'
             'sculpted hazards, composed trees and softened relief prioritize readability.\n'
             'Terrain resolution, tees and pins are simplified.\n'
             'No course or data provider endorsement is implied.\n\n')
    credits+=(ROOT/'content/courses/LICENSES_AND_ATTRIBUTION.md').read_text(encoding='utf-8')
    (ROOT/'sdcard/GOLF.TXT').write_text(credits,encoding='utf-8',newline='\n')
    manifest={'format':4,'bytes':len(blob),'sha256':hashlib.sha256(blob).hexdigest(),
              'courses':[{'id':c['id'],'name':c['name'],'holes':18,'par':sum(c['pars'])} for c in courses],
              'opponents':[x[0] for x in ROSTER]}
    (ROOT/'out').mkdir(exist_ok=True)
    (ROOT/'out/sd-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(f'Golf SD: {len(courses)*18} holes, 6 rivals, {len(blob):,} bytes -> {target}')
    return blob
if __name__=='__main__': build()
