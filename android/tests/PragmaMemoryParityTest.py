"""Test the shared generic Build memory routines through their C ABI."""
from pathlib import Path
import subprocess
import sys
import tempfile

android = Path(__file__).resolve().parents[1]
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'
declarations = '''
#include <cstdint>
extern "C" void clearbuf(void *, int32_t, int32_t);
extern "C" void copybuf(void const *, void *, int32_t);
extern "C" void swapbuf4(void *, void *, int32_t);
extern "C" void clearbufbyte(void *, int32_t, int32_t);
extern "C" void copybufbyte(void const *, void *, int32_t);
'''

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work / 'compat.h').write_text('#include <cstdint>\n', encoding='ascii')
    (work / 'pragmas.h').write_text(declarations, encoding='ascii')
    fixture = work / 'memory.cpp'
    fixture.write_text(declarations + '''
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <random>

void require(bool condition) { if (!condition) std::abort(); }

int main() {
    std::mt19937 random(0x3264);
    std::array<int32_t, 80> initialA, initialB;
    for (auto &word : initialA) word = int32_t(random());
    for (auto &word : initialB) word = int32_t(random());
    for (int count = 0; count <= 64; ++count) {
        for (int offset = 0; offset < 8; ++offset) {
            auto a = initialA;
            auto b = initialB;
            auto expected = a;
            auto const fill = int32_t(0x89abcdefu);
            std::fill_n(expected.begin() + offset, count, fill);
            clearbuf(a.data() + offset, count, fill);
            require(a == expected);

            std::copy_n(b.begin() + 7, count, expected.begin() + offset);
            copybuf(b.data() + 7, a.data() + offset, count);
            require(a == expected && b == initialB);

            a = initialA;
            auto outA = initialA;
            auto outB = initialB;
            std::swap_ranges(outA.begin() + offset, outA.begin() + offset + count, outB.begin() + 6);
            swapbuf4(a.data() + offset, b.data() + 6, count);
            require(a == outA && b == outB);
        }
    }

    std::array<uint8_t, 272> bytes;
    for (auto &b : bytes) b = uint8_t(random());
    for (int count = 0; count <= 256; ++count) {
        auto out = bytes;
        auto expected = bytes;
        uint32_t const pattern = 0x89abcdefu;
        for (int i = 0; i < count; ++i)
            expected[3 + i] = uint8_t(pattern >> ((i % 4) * 8));
        clearbufbyte(out.data() + 3, count, int32_t(pattern));
        require(out == expected);

        std::copy_n(bytes.begin() + 5, count, expected.begin() + 3);
        copybufbyte(bytes.data() + 5, out.data() + 3, count);
        require(out == expected);
    }
    std::puts("PASS pragma memory: fills, copies and swaps with offset and zero-length cases");
}
''', encoding='ascii')
    exe = work / 'pragma-memory-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/I' + tmp,
                    '/I' + str(android.parent / 'source/build/include'), fixture,
                    android / 'app/jni/core_pragmas_memory.cpp', '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True)
