"""Build the actual software surface with a minimal host compatibility header."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

test_dir = Path(__file__).resolve().parent
build = test_dir.parents[1] / 'source/build'
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    shutil.copyfile(build / 'include/softsurface.h', work / 'softsurface.h')
    (work / 'compat.h').write_text('''
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <intrin.h>
using DWORD = unsigned long;
struct vec2_t { int32_t x, y; };
using std::min;
inline void *Xmalloc(size_t bytes) { return std::malloc(bytes); }
#define DO_FREE_AND_NULL(ptr) do { std::free(ptr); (ptr) = nullptr; } while (0)
''', encoding='ascii')
    (work / 'pragmas.h').write_text('', encoding='ascii')
    (work / 'build.h').write_text('', encoding='ascii')
    exe = work / 'softsurface-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/I' + tmp,
                    test_dir / 'SoftsurfaceBlitTest.cpp', build / 'src/softsurface.cpp',
                    '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True)
