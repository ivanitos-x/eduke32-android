"""Compare all closest-color operations with pinned, unmodified NBlood code."""
from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

test_dir = Path(__file__).resolve().parent
build = test_dir.parents[1] / 'source/build'
original = Path(sys.argv[1]).resolve() / 'source/build/src/colmatch.cpp'
compiler = sys.argv[2] if len(sys.argv) > 2 else 'cl'
assert sha256(original.read_bytes()).hexdigest() == '2326465c869821715e144bbccbce26a09488af9a349d9d78c69745620472d62c'

symbols = {
    'paletteInitClosestColorScale': 'Scale',
    'paletteInitClosestColorMap': 'Map',
    'paletteInitClosestColorGrid': 'Grid',
    'paletteFlushClosestColor': 'Flush',
    'paletteGetClosestColorWithBlacklist': 'Find',
    'paletteGetClosestColorWithBlacklistNoCache': 'FindNoCache',
}

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    for name in ('colmatch.h', 'colmatch_context.h', 'colmatch_client.inc'):
        shutil.copyfile(build / 'include' / name, work / name)
    (work / 'compat.h').write_text('''
#pragma once
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
using std::min;
using bssize_t = ptrdiff_t;
using bsize_t = size_t;
#define Bmemcpy std::memcpy
#define Bmemset std::memset
#define FORCE_INLINE inline
#define ATTRIBUTE(x)
#define Bassert(x) assert(x)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define bitmap_size(n) (((n) + 7) >> 3)
template <typename T> bool bitmap_test(T const *bitmap, int index) {
    return bitmap[index >> 3] & (1 << (index & 7));
}
template <typename T> void bitmap_set(T *bitmap, int index) {
    bitmap[index >> 3] |= 1 << (index & 7);
}
''', encoding='ascii')
    references = []
    for prefix in ('legacyA', 'legacyB', 'legacyDefault'):
        file = work / f'{prefix}.cpp'
        redirects = ''.join(f'#define {name} {prefix}{suffix}\n' for name, suffix in symbols.items())
        file.write_text(redirects + f'#include "{original.as_posix()}"\n', encoding='ascii')
        references.append(file)
    exe = work / 'colmatch-context-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/J', '/I' + tmp,
                    test_dir / 'ColmatchContextTest.cpp', build / 'src/colmatch.cpp',
                    *references, '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True)
