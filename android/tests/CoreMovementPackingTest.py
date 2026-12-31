"""Compile real shared movement implementation with both exact pre-refactor callers.
Run with VS Developer environment: python android/tests/CoreMovementPackingTest.py [cl.exe].
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
root=Path(__file__).resolve().parents[2];here=Path(__file__).resolve().parent
base='ba6f74c09ecd8ab0e5377bc0198b6a65dc12f276'
old_core=subprocess.check_output(['git','-C',str(root),'show',base+':android/app/jni/core_input.cpp']).decode()
old_rr=subprocess.check_output(['git','-C',str(root),'show',base+':android/migration-0.12/redneck-shared-input.cpp']).decode()
new_rr=(root/'android/migration-0.12/redneck-shared-input.cpp').read_text()
def body(text,name):
    m=re.search(r'(?m)^void '+name+r'\([^;{}]*\)\s*\{',text);assert m,name
    p=m.end();n=1
    while n:
        c=text[p];n+=(c=='{')-(c=='}');p+=1
    return text[m.start():p]+'\n'
def ns(name,member,source,methods):
    return 'namespace '+name+' {\nstd::atomic<uint32_t> '+member+'{0};\n'+''.join(body(source,m) for m in methods)+'}\n'
assert 'androidMoveAxes.store(0, std::memory_order_relaxed);' in old_rr and 'androidMoveAxes.store(0, std::memory_order_relaxed);' in new_rr
assert 'axes.store(0);' in old_core and 'axes.store(0);' in (root/'android/app/jni/core_input.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='packed-move-',dir=Path.cwd()) as name:
    p=Path(name)
    (p/'movement-source.inc').write_text(ns('OldCore','axes',old_core,('move','movement'))+ns('OldRR','androidMoveAxes',old_rr,('AndroidMove','AndroidMovement'))+ns('CurrentRR','androidMoveAxes',new_rr,('AndroidMove','AndroidMovement')))
    cl=sys.argv[1] if len(sys.argv)>1 else 'cl'
    for test in ('CoreMovementPackingTest.cpp','CoreInputTest.cpp'):
        exe=p/(Path(test).stem+'.exe')
        subprocess.run([cl,'/nologo','/std:c++17','/EHsc','/O2','/fp:strict','/I'+str(root/'source/build/include'),'/I'+str(p),str(here/test),str(root/'android/app/jni/core_input.cpp'),'/Fe:'+str(exe)],cwd=p,check=True)
        subprocess.run([str(exe)],cwd=p,check=True)
