"""Validate 450 real-course records and SD packing; --rounds plays 2,250 holes with UBSan."""
from __future__ import annotations
import argparse, gzip, hashlib, json, math, os, shlex, struct, subprocess, sys, unittest
from pathlib import Path

GAME=Path(__file__).resolve().parents[2]
ROOT=GAME.parents[1]
BAKED=GAME/'content/courses'
sys.path.insert(0,str(GAME/'tools'))
import real_courses as c
SOURCE_SHA='c326e21fea53a83c43e00c71a1251ead154b3d35d9ae2e52171a1742c41081bb'

def evidence(course):
    return json.loads(gzip.decompress((BAKED/(course['id']+'.json.gz')).read_bytes()))

def fnv(data):
    value=2166136261
    for byte in data:
        value=((value^byte)*16777619)&0xffffffff
    return value

class CourseTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.courses=c.build_real_courses()
        cls.index=json.loads((BAKED/'index.json').read_text(encoding='utf-8'))

    def test_catalog_and_evidence(self):
        self.assertEqual(len(self.courses),25)
        self.assertEqual({x['id'] for x in self.courses},set(c.SCORECARDS))
        self.assertEqual([x['id'] for x in self.courses],list(c.SCORECARDS),
                         'Venue indices are save identities; preserve the source-ranking order')
        self.assertEqual(self.index['source_database_sha256'],SOURCE_SHA)
        self.assertEqual(self.index['format_version'],4)
        self.assertEqual(self.index['hole_bytes'],2048)
        self.assertEqual(len({x['name'] for x in self.courses}),25)
        self.assertTrue((BAKED/'LICENSES_AND_ATTRIBUTION.md').is_file())
        for course in self.courses:
            with self.subTest(course=course['id']):
                self.assertLessEqual(len(course['name'].encode('ascii')),15)
                report=evidence(course)
                self.assertEqual(report['source_database_sha256'],SOURCE_SHA)
                self.assertEqual(report['scorecard']['scorecard_id'],c.SCORECARDS[course['id']])
                self.assertEqual([h['number'] for h in report['holes']],list(range(1,19)))
                for hole in report['holes']:
                    self.assertTrue(hole['source_feature_ids'] and hole['terrain_source'])
                    self.assertEqual(hole['source_card_id'],c.SCORECARDS[course['id']])
                    self.assertTrue(hole['game_tee_note'] and hole['game_cup_note'])
                    self.assertTrue(0<=hole['missing_height_samples_filled']<=81)
                    frame=hole['inverse_transform']
                    self.assertAlmostEqual(sum(x*x for x in frame['right']),1,places=8)
                    self.assertAlmostEqual(sum(x*x for x in frame['forward']),1,places=8)
                    self.assertAlmostEqual(sum(a*b for a,b in zip(frame['right'],frame['forward'])),0,places=8)

    def test_all_records_and_boundaries(self):
        interiors=0
        for course in self.courses:
            self.assertEqual(len(course['holes']),18)
            self.assertEqual(len(course['palette']),9)
            self.assertTrue(all(0<=p<=0xfff for p in course['palette']))
            self.assertIn(course['skyId'],range(25))
            for i,data in enumerate(course['holes']):
                with self.subTest(course=course['id'],hole=i+1):
                    self.assertEqual(len(data),2048)
                    self.assertEqual(data[:2],bytes((i,course['pars'][i])))
                    self.assertIn(data[1],(3,4,5))
                    np,nt,nr,height_step=data[2:6]
                    nv,x0,y0,sx,sy=struct.unpack_from('<H4h',data,8)
                    self.assertTrue(2<=np<=8 and nt<=32 and 1<=nr<=64 and nv<=512)
                    self.assertTrue(1<=sx<=64 and 1<=sy<=64 and height_step>0)
                    height_base=struct.unpack_from('<h',data,78)[0]
                    self.assertGreaterEqual(height_base,-8000)
                    self.assertLessEqual(height_base+max(data[80:161])*height_step,8000)
                    self.assertTrue(-16000<=x0<=x0+255*sx<=16000)
                    self.assertTrue(-16000<=y0<=y0+255*sy<=16000)
                    px=struct.unpack_from('<8h',data,18)[:np]
                    py=struct.unpack_from('<8h',data,34)[:np]
                    seg=struct.unpack_from('<7h',data,50)[:np-1]
                    self.assertEqual((px[0],py[0]),(0,0))
                    self.assertEqual(sum(seg),struct.unpack_from('<h',data,64)[0])
                    for j,length in enumerate(seg):
                        self.assertGreater(length,0)
                        self.assertEqual(length,math.isqrt((px[j+1]-px[j])**2+(py[j+1]-py[j])**2))
                    for x,y in zip(px,py):
                        self.assertTrue(x0<=x<=x0+255*sx and y0<=y<=y0+255*sy)
                    for j in range(nr):
                        first,count,material,ax,ay,bx,by=struct.unpack_from('<H6B',data,354+j*8)
                        self.assertTrue(3<=count<=255 and first+count<=nv)
                        self.assertTrue(((material&127)<8 or (material&127)==17 or material==18) and (j or not material&128))
                        points=[struct.unpack_from('<BB',data,866+k*2) for k in range(first,first+count)]
                        self.assertGreaterEqual(len(set(points)),3)
                        self.assertEqual((ax,ay,bx,by),(min(p[0] for p in points),min(p[1] for p in points),
                                                       max(p[0] for p in points),max(p[1] for p in points)))
                        interiors+=bool(material&128)
                    self.assertEqual(data[1890:2044],bytes(154))
                    self.assertEqual(struct.unpack_from('<I',data,2044)[0],fnv(data[:1890]))
        self.assertGreater(interiors,0,'Real polygon interiors were lost during conversion')

    def test_source_route_transforms_when_source_cache_is_available(self):
        cache=ROOT/'out/golf-real-courses/source'
        if not cache.is_dir():
            self.skipTest('Optional original source cache absent; baked provenance still checked')
        for course in self.courses:
            source=json.loads(gzip.decompress((cache/(course['id']+'.json.gz')).read_bytes()))
            for data,hole,report in zip(course['holes'],source['holes'],evidence(course)['holes']):
                with self.subTest(course=course['id'],hole=hole['number']):
                    frame=report['inverse_transform']
                    px=struct.unpack_from('<8h',data,18)[:data[2]]
                    py=struct.unpack_from('<8h',data,34)[:data[2]]
                    expected=[]
                    for point in hole['route_xy']:
                        delta=[a-b for a,b in zip(point,frame['tee_xy'])]
                        expected.append(tuple(round(10*sum(a*b for a,b in zip(delta,frame[axis])))
                                              for axis in ('right','forward')))
                    self.assertEqual(list(zip(px,py)),expected,'Mapped route changed beyond rigid transform/rounding')
                    self.assertEqual(data[1],hole['par'],'Selected published scorecard par changed')

    def test_arrival_maps(self):
        manifest=json.loads((BAKED/'maps-manifest.json').read_text())
        self.assertEqual({m['id'] for m in manifest['courses']},set(c.SCORECARDS))
        for item in manifest['courses']:
            raw=(BAKED/(item['id']+'.4bpp')).read_bytes()
            self.assertEqual(len(raw),8192)
            self.assertEqual(hashlib.sha256(raw).hexdigest(),item['pixel_sha256'])
            self.assertEqual(item['source_database_sha256'],SOURCE_SHA)
            self.assertGreater(len(set(raw[:104*64])),8,'Arrival map has lost its course detail')
            self.assertEqual(len(set(raw[104*64:])),1,'Arrival text footer is noisy')

    def test_pack_matches_every_baked_record(self):
        data=(GAME/'sdcard/GOLF.DAT').read_bytes()
        self.assertEqual(data[:8],b'BLGOLF4\0')
        self.assertEqual(struct.unpack_from('<HBB',data,8),(4,25,6))
        self.assertEqual(struct.unpack_from('<7I',data,12),(33+25*91,5,21,33,83,33+25*74,33+25*90))
        self.assertEqual(len(data),(33+25*91)*512)
        self.assertEqual(len({x for course in self.courses for x in course['holes']}),450)
        for ci,course in enumerate(self.courses):
            record=data[512+ci*64:512+(ci+1)*64]
            self.assertEqual(record[:16].split(b'\0')[0].decode(),course['name'])
            self.assertEqual(record[16:34],bytes(course['pars']))
            self.assertEqual(record[34],course['skyId'])
            self.assertEqual(struct.unpack_from('<9H',record,36),tuple(course['palette']))
            for i,hole in enumerate(course['holes']):
                start=(83+(ci*18+i)*4)*512
                self.assertEqual(data[start:start+2048],hole)
            start=(33+25*74+ci*16)*512
            self.assertEqual(data[start:start+8192],(BAKED/(course['id']+'.4bpp')).read_bytes())

    def test_art_direction_and_decorations(self):
        self.assertEqual(len({tuple(c['palette']) for c in self.courses}),25)
        self.assertEqual({c['skyId'] for c in self.courses},set(range(25)))
        for course in self.courses:
            for data,report in zip(course['holes'],evidence(course)['holes']):
                with self.subTest(course=course['id'],hole=data[0]+1):
                    types=[data[357+i*8]&127 for i in range(data[4])]
                    self.assertIn(17,types,'Mown route disappeared')
                    self.assertEqual(types.count(18),1)
                    self.assertEqual(data[356],80,'Grass cloud lost its point budget')
                    self.assertNotIn(5,types,'Opaque woodland masses must not return')
                    self.assertIn(report['art_direction']['beat'],'OGSWCHP')
                    self.assertLessEqual(report['art_direction']['relief'],.42)

ROUND_HARNESS=r'''
#define main original_tests_main
#include "TEST_SOURCE"
#undef main
int main() {
    static const uint8_t skills[5]={250,245,205,165,110};
    for(uint8_t ci=0;ci<Settings::VENUES;ci++) {
        course::selected=ci;
        for(int pass=0;pass<5;pass++) {
            int total=0,par=0,worst=0,pickups=0;
            for(uint8_t i=0;i<18;i++) {
                Hole h; course::make(h,i,3+pass);
                int strokes=playHole(h,skills[pass],pass>0,1000+i);
                total+=strokes;par+=h.par;
                if(strokes-h.par>worst)worst=strokes-h.par;
                if(strokes>=12)pickups++;
            }
            printf("Course %u skill %u: %d (%+d), worst %+d, pickups %d\n",ci,skills[pass],total,total-par,worst,pickups);
            fflush(stdout);
            CHECK(total<=par+50,"course %u skill %u could not complete a reasonable round",ci,skills[pass]);
            if(pass==0)CHECK(total<=par+6 && pickups==0,"course %u strong AI could not navigate mapped layout",ci);
            if(pass==2)CHECK(total<=par+20,"course %u club player could not recover",ci);
        }
    }
    return fails ? 1 : 0;
}
'''

def rounds(compiler):
    out=ROOT/'out/golf-courses'; out.mkdir(parents=True,exist_ok=True)
    source=out/'rounds.cpp'
    source.write_text(ROUND_HARNESS.replace('TEST_SOURCE',(GAME/'tools/tests/test_golf.cpp').as_posix()))
    exe=out/('rounds.exe' if os.name=='nt' else 'rounds')
    command=shlex.split(compiler)+['-std=c++17','-O1','-g','-DCHTEST',
        '-fsanitize=undefined','-fno-sanitize-recover=all',str(source),str(GAME/'Golf.cpp'),
        str(GAME/'Course.cpp'),str(GAME/'src/kit/Fix.cpp'),str(GAME/'tools/tests/card_host.cpp'),'-o',str(exe)]
    subprocess.run(command,check=True,cwd=GAME)
    subprocess.run([str(exe)],check=True,cwd=GAME)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rounds',action='store_true')
    parser.add_argument('--cxx',default=os.environ.get('CHSIM_CXX','zig c++'))
    args=parser.parse_args()
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(CourseTests)
    if not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful():
        raise SystemExit(1)
    if args.rounds:
        rounds(args.cxx)
