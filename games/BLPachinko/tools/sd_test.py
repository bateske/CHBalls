"""Exercise real FAT-backed machine loading, validation and switching in the simulator."""
from __future__ import annotations
import argparse
import copy
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import threading
from build_sd import build,fnv

GAME=Path(__file__).resolve().parents[1]
TOOLS=Path(os.environ.get('CHGAME_REPO',GAME.parents[2]/'CHGame'))/'tools'
OUT=GAME/'out/sd-test'
def worker(a):
    sys.path.insert(0,str(TOOLS/'chsim'))
    from chdrivelib import Driver,SimTransport
    os.environ['CHSD_CARD']=a.card
    t=SimTransport(a.exe);d=Driver(t,'BLPC')
    timer=threading.Timer(45,t.p.kill);timer.daemon=True;timer.start()
    try:
        d.handshake();d.cmd('L1');d.frames(3)
        def status():return [int(x) for x in d.query('U','SD ').split()[1:]]
        def screen():return int(d.query('H','STATE ').split()[1])
        def tap(mask):d.buttons(mask);d.frames(3);d.buttons(0);d.frames(3)
        s=status();assert s[0]==a.expect,s
        if a.why:assert s[1]==a.why,s
        assert screen()==0
        if not a.expect:
            # the title plays on the built-in machine; A asks for the card, B goes back
            assert s[4:6]==[1,142],s
            d.frames(700);assert int(d.query('H','STATE ').split()[12])>0,'no FEVER on the title'
            tap(1);assert status()[0]==0 and screen()==1,'title accepted broken card'
            tap(1);assert status()[0]==0 and screen()==1,'retry accepted broken card'
            tap(2);assert screen()==0 and status()[4:6]==[1,142]
            d.query('J G0','NONE');d.frames(3)
            assert status()[0]==0,'debug jump escaped invalid card'
        else:
            assert s[4:]==[1,142,2],s
            if a.catalog:
                assert s[2]==32,s
                d.query('M 31','NONE');d.frames(3);s=status()
                assert s[:5]==[1,0,32,31,32],s
                d.query('M 0','NONE');d.frames(3)
            if a.multi:
                d.query('M 1','NONE');d.frames(3);s=status()
                assert s[0]==(0 if a.second_bad else 1),s
                if a.second_bad:
                    assert not t.bugs,t.bugs
                    print('SD',*s);return
                assert s[3:]==[1,60000,141,7],s
                d.query('J G0','NONE');d.query('C 40','NONE');d.frames(1200)
                assert status()[0]==1
                d.query('M 0','NONE');d.frames(3);s=status()
                assert s[3:]==[0,1,142,2],s
            if a.eject:
                d.query('J G0','NONE');d.query('C 40','NONE');d.query('Z 1','NONE');d.frames(600)
                assert status()[0]==1,'physics read SD while balls live'
                assert int(d.query('H','STATE ').split()[11])>0,'no balls launched during ejection'
                d.query('M 0','NONE');d.frames(3);assert status()[0]==0,'machine reload accepted ejected card'
                d.query('Z 0','NONE');d.buttons(1);d.frames(3);d.buttons(0);d.frames(3)
                assert status()[0]==1,'reinsert+A did not recover'
        assert not t.bugs,t.bugs
        print('SD',*status())
    finally:
        try:assert t.close()==0
        finally:timer.cancel()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path)
    p.add_argument('--worker',action='store_true');p.add_argument('--card',default='');p.add_argument('--expect',type=int);p.add_argument('--why',type=int,default=0)
    p.add_argument('--multi',action='store_true');p.add_argument('--second-bad',action='store_true');p.add_argument('--eject',action='store_true');p.add_argument('--catalog',action='store_true')
    a=p.parse_args()
    if a.worker:worker(a);return 0
    sys.path.insert(0,str(TOOLS/'chsim'))
    sys.path.insert(0,str(TOOLS.parent/'platform/board/arduino/CHGame/libraries/CHSd/tools'))
    import chsim,fatimg
    OUT.mkdir(parents=True,exist_ok=True)
    exe=a.exe or chsim.build(GAME)
    source=json.loads((GAME/'content/machines.json').read_text(encoding='utf-8'))
    data=build(source);assert data==(GAME/'sdcard/PACHINKO.DAT').read_bytes()
    extra=copy.deepcopy(source['machines'][0]);extra.update(id=60000,name='SD TEST BOARD',palette=['034','077','3CB'])
    extra['pins'].pop();extra['pockets'][0][5]=7;extra['extra_walls']=[[80,80,120,95]]
    multi=build({'format':1,'machines':[source['machines'][0],extra]})
    cases=[]
    def case(name,data,expected=0,flags=()):
        f=OUT/name/'PACHINKO.DAT';f.parent.mkdir(exist_ok=True);f.write_bytes(data)
        if not expected:flags=('--why','2')
        cases.append((name,str(f),expected,flags))
    case('original',data,1,('--eject',));case('two-machines',multi,1,('--multi',))
    catalog=[copy.deepcopy(source['machines'][0]) for i in range(32)]
    for i,m in enumerate(catalog):m['id']=i+1
    case('full-32-catalog',build({'format':1,'machines':catalog}),1,('--catalog',))
    cases.append(('missing-card','',0,('--why','1')))
    for name,fs,frags in [('fat16','fat16',1),('fragmented-fat16','fat16',4),('fragmented-fat32','fat32',4),('too-fragmented','fat16',5)]:
        f=OUT/(name+'.img');layout=fatimg.build_image(f,{'PACHINKO.DAT':multi},fs=fs,spc=1,fragment={'PACHINKO.DAT':frags},decoys=True)
        assert len(layout.runs('PACHINKO.DAT'))==frags
        cases.append((name,str(f),int(frags<=4),('--multi',) if frags<=4 else ()))
    f=OUT/'wrong-file.img';fatimg.build_image(f,{'OTHER.DAT':data},fs='fat16');cases.append(('missing-pack',str(f),0,('--why','3')))
    for name,off,val in [('signature',0,b'BROKEN!!'),('version',8,b'\x02'),('empty-catalog',10,b'\0'),('count-overflow',10,b'\x21'),
                         ('record-size',11,b'\x04'),('sector-count',12,b'\x01'),('zero-id',32,b'\0\0')]:
        b=bytearray(data);b[off:off+len(val)]=val;struct.pack_into('<I',b,508,fnv(b[:508]));case(name,b)
    b=bytearray(multi);b[34:36]=b[32:34];struct.pack_into('<I',b,508,fnv(b[:508]));case('duplicate-id',b)
    for name,size in [('short-header',20),('truncated',len(data)-512),('truncated-byte',len(data)-1)]:case(name,data[:size])
    for name,off,val in [('name-unbounded',15,b'X'),('id-mismatch',16,b'\x02'),('palette',18,b'\xff\xff'),
                         ('zero-stash',24,b'\0\0'),('fever-odds',28,b'\xff\xff'),('short-round',32,b'\0\0'),
                         ('zero-rounds',36,b'\0'),('launch-too-fast',38,b'\x01'),('pins-overflow',40,b'\xff'),
                         ('walls-overflow',41,b'\xff'),('aim-zones',44,b'\xff'),('pocket-outside',48,b'\xff\x7f'),
                         ('wrong-pocket-role',52,b'\x03'),('payout-overflow',55,b'\xff'),('nail-outside',512,b'\xff\x7f'),
                         ('nails-unsorted',1024,b'\x80\x01')]:
        b=bytearray(data);b[512+off:512+off+len(val)]=val;struct.pack_into('<I',b,2044,fnv(b[512:2044]));case(name,b)
    b=bytearray(data);b[1026:1028]=b[1024:1026];b[1538:1540]=b[1536:1538];struct.pack_into('<I',b,2044,fnv(b[512:2044]));case('duplicate-nails',b)
    for name,wall in [('zero-wall',[80,80,80,80]),('outside-wall',[-1,80,120,95])]:
        b=bytearray(data);b[512+41]=1;struct.pack_into('<4h',b,512+118,*wall);struct.pack_into('<I',b,2044,fnv(b[512:2044]));case(name,b)
    b=bytearray(data);b[1024]^=1;case('record-checksum',b)
    b=bytearray(data);b[32]^=1;case('header-checksum',b)
    b=bytearray(multi);b[2048+40]=255;struct.pack_into('<I',b,3580,fnv(b[2048:3580]));case('invalid-second-machine',b,1,('--multi','--second-bad'))
    # Validate authoring constraints independently of firmware corruption tests.
    for key,val in [('id',0),('pins',[[200,100],[200,100]]),('extra_walls',[[80,80,80,80]]),('name','TOO LONG FOR A NAME')]:
        bad=copy.deepcopy(source);bad['machines'][0][key]=val
        try:build(bad)
        except (AssertionError,ValueError):pass
        else:raise AssertionError(f'builder accepted invalid {key}')
    results=[]
    for name,card,expect,flags in cases:
        cmd=[sys.executable,str(Path(__file__).resolve()),'--worker','--exe',str(exe),'--card',card,'--expect',str(expect),*flags]
        r=subprocess.run(cmd,capture_output=True,text=True,timeout=60)
        results.append(dict(case=name,passed=r.returncode==0,detail=(r.stdout+r.stderr).strip()))
        print(('PASS' if not r.returncode else 'FAIL')+' '+name+': '+results[-1]['detail'],flush=True)
    (OUT/'results.json').write_text(json.dumps(results,indent=2)+'\n',encoding='utf-8')
    return int(any(not r['passed'] for r in results))
if __name__=='__main__':raise SystemExit(main())
