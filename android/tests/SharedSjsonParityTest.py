"""Compile original SJSON and the actual shared wrappers against a synthetic owner heap.
Run in a Visual Studio x64 developer command prompt: python SharedSjsonParityTest.py cl
No actual savegame or Android files are read.
"""
from pathlib import Path
import re, subprocess, sys, tempfile

root=Path(__file__).resolve().parents[2]
jni=root/'android/app/jni'
inc=root/'source/build/include'
cc=sys.argv[1] if len(sys.argv)>1 else 'cl'
if Path(cc).name.lower() not in ('cl','cl.exe'):
    raise SystemExit('Use MSVC in an x64 developer prompt.')
with tempfile.TemporaryDirectory(prefix='sjson-parity-') as d:
    wd=Path(d)
    (wd/'compat.h').write_text(r'''
#pragma once
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <cassert>
#define EDUKE32_FUNCTION __func__
#define UNREFERENCED_PARAMETER(x) (void)(x)
void* xmalloc(size_t);
void* xrealloc(void*,size_t);
void xfree(void*);
void engineDestroyAllocator();
#define Xmalloc xmalloc
#define Xrealloc xrealloc
#define Xfree xfree
#define Bexit(code) do{engineDestroyAllocator();std::exit(code);}while(0)
''')
    (wd/'baselayer.h').write_text(r'''
#pragma once
#include "compat.h"
namespace loguru { [[noreturn]] inline void log_and_abort(int,const char*,const char*,unsigned,const char*,...){std::abort();} }
#define ABORT_IF_F(cond,reason) do{if(cond)loguru::log_and_abort(0,"ABORT: ",__FILE__,__LINE__,reason);}while(0)
''')
    names=re.findall(r'EDUKE_SJSON_(?:RESULT|VOID)\([^,]+,\s*(\w+),',(jni/'core_sjson_api.inc').read_text())
    assert len(names)==50
    (wd/'baseline.h').write_text(''.join('#define '+n+' baseline_'+n+'\n' for n in names))
    args=[cc,'/nologo','/O2','/EHsc','/std:c++17','/I'+d,'/I'+str(inc),'/I'+str(jni)]
    def build(src,obj,prefix=None):
        subprocess.run(args+(['/FI'+str(prefix)] if prefix else [])+['/c',str(src),'/Fo'+str(wd/obj)],check=True,cwd=wd)
    build(root/'source/build/src/sjson.cpp','baseline.obj',wd/'baseline.h')
    build(jni/'core_sjson.cpp','core.obj')
    build(jni/'core_sjson_adapter.cpp','adapter.obj')
    fixture=root/'android/tests/SharedSjsonParityTest.cpp'
    exe=wd/'test.exe'
    subprocess.run(args+[str(fixture),'baseline.obj','core.obj','adapter.obj','/Fe:'+str(exe)],cwd=wd,check=True)
    subprocess.run([str(exe)],cwd=wd,check=True)
