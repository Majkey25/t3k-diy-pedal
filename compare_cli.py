import numpy as np
print('NumPy', np.__version__)
import gc, random, struct, pathlib, os, sys, tempfile, subprocess, statistics as stats, time, tracemalloc
from pathlib import Path
import platform
BASE='4ab84dfea8fbb4399c83f6ecb81f89c542e2fb91'
def module(src):
    space={'__name__':'measurement'}
    exec(compile(src,'source','exec'),space)
    return space
def test_case(label, fn, loops, runs=25, mem=True):
    assert fn(0)==fn(1),label
    peak=[]
    if mem:
        for i in [0,1]:
            gc.collect()
            tracemalloc.start()
            out=fn(i)
            peak.append(tracemalloc.get_traced_memory()[1])
            tracemalloc.stop()
            del out
    t=[[],[]]
    for j in range(-2,runs):
        for i in (j%2,1-j%2):
            start=time.perf_counter_ns()
            for _ in range(loops): fn(i)
            end=time.perf_counter_ns()
            if j>=0: t[i].append((end-start)/loops/1000)
    ratio=[a/b for a,b in zip(*t)]
    print('CASE',label,runs,loops,*(round(stats.median(a),3) for a in (*t,ratio)),round(sorted(ratio)[len(ratio)//10],3),round(sorted(ratio)[-1-len(ratio)//10],3),*peak,flush=True)
def wave(path,ch,length,ext=False,tail=0):
    frame=3*ch
    fmt=struct.pack('<HHIIHH',65534 if ext else 1,ch,48000,48000*frame,frame,24)
    if ext: fmt+=struct.pack('<HHII',22,24,3,1)+bytes.fromhex('00001000800000aa00389b71')
    data=bytearray(rng.randbytes(length*frame+tail))
    for k,x in enumerate([-8388608,-8388607,-65537,-256,-1,0,1,255,65535,8388607][:length]):
        data[frame*k:frame*k+3]=x.to_bytes(3,'little',signed=True)
    riff=b'WAVEfmt '+struct.pack('<I',len(fmt))+fmt+b'JUNK\x01\x00\x00\x00x\x00data'+struct.pack('<I',len(data))+data
    path.write_bytes(b'RIFF'+struct.pack('<I',len(riff))+riff)
    return [int.from_bytes(data[i:i+3],'little',signed=True)/8388608 for i in range(0,length*frame,frame)]
rng=random.Random(27)
print(platform.system(),platform.machine(),sys.version.replace('\n',' '))
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'t.wav'
    for tool in ['convert_ir','pack_models']:
        name=tool+'.py'
        old=subprocess.check_output(['git','show',BASE+':'+name])
        new=Path(name).read_bytes()
        funcs=[module(s) for s in (old,new)]
        for i,s in enumerate([old,new]): (Path(tmp)/(tool+str(i)+'.py')).write_bytes(s)
        read=[m['read_wav_mono_f32'] for m in funcs]
        checks=0
        for n in (0,1,10,113,4096):
            for channels in (1,2,3,6):
                for ext in (False, True):
                    for tail in (0,1,channels*3-1):
                        expected=wave(path,channels,n,ext,tail)
                        assert read[0](path)==read[1](path)==(expected,48000)
                        checks+=1
        print('DECODER',tool,checks,'exact')
        for n in [4096,48000]:
            for ch in [1,2]:
                wave(path,ch,n)
                test_case(f'{tool}-{ch}ch-{n}',lambda v: read[v](path), max(1,24000//n))
    NAMB=struct.pack('<I',funcs[0]['NAMB_MAGIC'])+rng.randbytes(7976)
    (Path(tmp)/'m.namb').write_bytes(NAMB)
    pack=[m['build_bank'] for m in funcs]
    for k in range(500):
        rows=[('nøté'*rng.randrange(12),rng.randbytes(rng.randrange(150)),rng.randbytes(rng.randrange(27)) if j%2 else None,None if j%2 else rng.randbytes(4*rng.randrange(32)),j-4,k**4) for j in range(k%17)]
        assert pack[0](rows)==pack[1](rows)
    print("BANK",500,"exact")
    for n in [1,4,16]:
        for tag in ['two','cab']:
            rows=[('a2',NAMB,NAMB if tag=='two' else None,bytes(16384) if tag=='cab' else None,i,i+1) for i in range(n)]
            test_case(f'bank-{tag}-{n}',lambda i:pack[i](rows),max(10,400//n))
    for mode in ('minimal','numpy'):
        for channels,n,slots in [(1,9600,1),(2,48000,4)]:
            wave(path,channels,n)
            expected_size=64+slots*(64+len(NAMB)+4*4096)
            def run_cli(i):
                flags=['-S'] if mode=='minimal' else []
                bank=Path(tmp)/f'bank-{mode}-{n}-{i}.bin'
                if bank.exists():
                    bank.unlink()
                out=subprocess.run([sys.executable,*flags,'pack_models'+str(i)+'.py','-o',bank.name]+[f'p{k}:m.namb@{k}:t.wav@{40+k}' for k in range(slots)],cwd=tmp,check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
                expected=b'min-phase: skipped' if mode=='minimal' else b'min-phase: applied'
                assert out.stdout.count(expected)==slots and bank.stat().st_size==expected_size
            test_case(f'{mode}-{channels}ch-{n}-{slots}presets',run_cli,1,13,False)
            a,b=[(Path(tmp)/f'bank-{mode}-{n}-{i}.bin').read_bytes() for i in [0,1]]
            assert a==b
            print('OUTPUT',mode,n,len(a),'exact')
