"""Reproduce the original-vs-shared libtess2 host parity in a fresh output dir.
Run from a Visual Studio x64 developer command prompt (cl on PATH).
Optional --asan uses the installed MSVC AddressSanitizer runtime.
"""
import argparse,hashlib,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--output',required=True,type=Path)
p.add_argument('--compiler',default='cl')
p.add_argument('--baseline',default='d56c4f3e8711c2b8cb0b30c0967a566a5f32906c')
p.add_argument('--asan',action='store_true')
a=p.parse_args();root=Path(__file__).resolve().parents[2];out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
orig=out/'original';orig.mkdir();header=subprocess.check_output(['git','show',a.baseline+':source/build/include/libtess2.h'],cwd=root);assert hashlib.sha256(header).hexdigest()=='62efeb143ecfb2528e12b2a8a32048ac7946dfa24d55e51586f8cb03132a79c4';(orig/'libtess2.h').write_bytes(header)
fixture=root/'android/tests/CommonTessParityTest.cpp';inc=root/'source/build/include';core=root/'android/app/jni/core_tess.cpp';alloc=[root/'source/build/src'/x for x in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')]
for mode in ('baseline','candidate'):
    cmd=[a.compiler,'/nologo','/std:c++17','/EHsc','/J','/DNOASM=1','/O2']
    if a.asan:cmd+=['/fsanitize=address','/Zi']
    if mode=='baseline':cmd+=['/I'+str(orig)]
    else:cmd+=['/DTESS_CLIENT=1']
    cmd+=['/I'+str(inc),str(fixture)]+([str(core)] if mode=='candidate' else [])+[str(x) for x in alloc]+['/Fe:'+str(out/(mode+'.exe'))]
    subprocess.run(cmd,cwd=out,check=True)
    subprocess.run([str(out/(mode+'.exe')),str(out/(mode+'.bin'))],cwd=out,check=True)
original=(out/'baseline.bin').read_bytes();candidate=(out/'candidate.bin').read_bytes();assert original==candidate,'tessellation/allocator parity failed';print('PASS exact baseline/candidate trace',hashlib.sha256(candidate).hexdigest())
