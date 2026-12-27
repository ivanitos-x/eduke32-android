"""Exact original-vs-shared JPEG IDCT and YCbCr raster arithmetic.
Run from Visual Studio x64 developer prompt; no external image assets."""
import argparse,hashlib,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--asan',action='store_true');a=p.parse_args()
root=Path(__file__).resolve().parents[2];out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
old=subprocess.check_output(['git','show','70a056ea492cd598bdb5b37a0a44f9c5722e116e:source/build/src/kplib.cpp'],cwd=root).decode()
a0=old.index('static void invdct8x8(');a1=old.index('static void yrbrend(',a0);(out/'baseline_jpeg_math.inc').write_text(old[a0:a1])
fixture=root/'android/tests/CommonKplibJpegMathParityTest.cpp';core=root/'android/app/jni/core_kplib_jpeg.cpp';inc=root/'source/build/include'
alloc=[str(root/'source/build/src'/x) for x in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')]
for mode in ('baseline','candidate'):
    cmd=['cl','/nologo','/O2','/EHsc','/std:c++17','/J','/DNOASM=1','/I'+str(inc),'/I'+str(out)]
    if a.asan:cmd+=['/fsanitize=address','/Zi']
    if mode=='baseline':cmd+=['/DKPLIB_BASELINE=1']
    cmd += [str(fixture)]+([str(core)] if mode=='candidate' else [])+alloc+['/Fe:'+str(out/(mode+'.exe'))]
    subprocess.run(cmd,cwd=out,check=True)
    subprocess.run([str(out/(mode+'.exe')),str(out/(mode+'.bin'))],cwd=out,check=True,timeout=60)
b=(out/'baseline.bin').read_bytes();c=(out/'candidate.bin').read_bytes();assert b==c
print('PASS exact JPEG arithmetic trace',hashlib.sha256(c).hexdigest())
