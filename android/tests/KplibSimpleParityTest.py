"""Compare old and shared KPLIB simple decoders on synthetic padded images.
Run in Visual Studio x64 developer prompt. Legacy parsers are not hardened against arbitrary truncated files.
"""
import argparse, hashlib, subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--asan',action='store_true');a=p.parse_args()
root=Path(__file__).resolve().parents[2];out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
old=subprocess.check_output(['git','show','70a056ea492cd598bdb5b37a0a44f9c5722e116e:source/build/src/kplib.cpp'],cwd=root).decode()
start=old.index('static int32_t ktgarend');end=old.index('//==============================  DDS begins',start)
(out/'baseline_simple.inc').write_text(old[start:end])
start=old.index('static int32_t kgifrend(');end=old.index('//===============================  GIF ends',start)
(out/'baseline_gif.inc').write_text(old[start:end])
fixtures=root/'android/tests/CommonKplibSimpleParityTest.cpp';core=root/'android/app/jni/core_kplib_simple.cpp';inc=root/'source/build/include'
for mode in ('baseline','candidate'):
    cmd=['cl','/nologo','/O2','/EHsc','/std:c++17','/J','/DNOASM=1','/I'+str(inc),'/I'+str(out)]
    if a.asan:cmd+=['/fsanitize=address','/Zi']
    if mode=='baseline':cmd+=['/DKPLIB_BASELINE=1']
    cmd += [str(fixtures)]+([str(core)] if mode=='candidate' else [])+[str(root/'source/build/src'/x) for x in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')]+['/Fe:'+str(out/(mode+'.exe'))]
    subprocess.run(cmd,cwd=out,check=True)
    subprocess.run([str(out/(mode+'.exe')),str(out/(mode+'.bin'))],cwd=out,check=True)
b=(out/'baseline.bin').read_bytes();c=(out/'candidate.bin').read_bytes()
assert b==c;print('PASS exact decoder pixels, padding and caller metadata',hashlib.sha256(c).hexdigest())
