"""Compare voxel atlas bitmap operations with the pinned helper and a scalar oracle."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

android = Path(__file__).resolve().parents[1]
original = Path(sys.argv[1]).resolve() / 'source/build/src/voxmodel.cpp'
compiler = sys.argv[2] if len(sys.argv) > 2 else 'cl'
source = original.read_bytes().replace(b'\r\n', b'\n')
legacy = source[source.index(b'static bool isrectfree('):source.index(b'static void cntquad(')]
assert sha256(legacy).hexdigest() == '580e49bf0adaab15a8fcd5fa059ba396501d2259b78b1247bc7334a3f021c1f7'

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    fixture = work / 'voxel-bitmap.cpp'
    prefix = r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

extern "C" bool EDukeVoxelRectIsFree(int32_t const *, int32_t, int32_t const *,
                                    int32_t, int32_t, int32_t, int32_t);
extern "C" void EDukeVoxelMarkRect(int32_t *, int32_t, int32_t const *,
                                  int32_t, int32_t, int32_t, int32_t);

static int32_t *zbit;
static int32_t mytexo5;
static int32_t pow2m1[33];
'''
    suffix = r'''
struct Grid {
    int stride;
    int width;
    int height;
    std::vector<int32_t> legacy, actual, expected;

    Grid(int stride, int width, int height) : stride(stride), width(width), height(height),
        legacy(stride*height), actual(stride*height), expected(stride*height) {}

    void reset(std::mt19937 &rng) {
        for (int y = 0; y < height; ++y)
            for (int w = 0; w < stride; ++w)
                // Check that full padding words and partial boundary words are preserved.
                expected[y*stride+w] = w*32 >= width ? int32_t(rng()) : 0;
        actual = legacy = expected;
    }

    bool oracle(int x, int y, int w, int h, bool mark) {
        bool free = true;
        for (int row = y; row < y+h; ++row)
            for (int col = x; col < x+w; ++col) {
                auto const bit = uint32_t(1) << (col & 31);
                auto &word = expected[row*stride+(col>>5)];
                free = free && !(uint32_t(word) & bit);
                if (mark) word = int32_t(uint32_t(word) | bit);
            }
        return free;
    }

    void check(int x, int y, int w, int h, bool mark) {
        zbit = legacy.data();
        mytexo5 = stride;
        auto const expectedFree = oracle(x,y,w,h,false);
        if (isrectfree(x,y,w,h) != expectedFree ||
            EDukeVoxelRectIsFree(actual.data(),stride,pow2m1,x,y,w,h) != expectedFree ||
            actual != expected || legacy != expected)
            std::abort();
        if (mark) {
            oracle(x,y,w,h,true);
            setrect(x,y,w,h);
            EDukeVoxelMarkRect(actual.data(),stride,pow2m1,x,y,w,h);
            if (actual != expected || legacy != expected) std::abort();
        }
    }
};

int main() {
    for (unsigned i=0; i<32; ++i) pow2m1[i] = int32_t((1u<<i)-1);
    pow2m1[32] = -1;
    std::mt19937 rng(0x40c0);
    Grid a(7,133,11), b(5,119,9);
    a.reset(rng);
    b.reset(rng);
    a.check(31,0,2,2,true);
    b.check(32,1,32,1,true);
    a.check(0,1,133,0,true);
    a.check(96,9,37,2,true);
    for (unsigned i=0; i<1024; ++i) {
        auto &grid = i%2 ? a : b;
        if (i%22 < 2) grid.reset(rng);
        auto const x = int(rng()%grid.width), y = int(rng()%grid.height);
        auto const w = 1+int(rng()%(grid.width-x)), h = int(rng()%(grid.height-y+1));
        grid.check(x,y,w,h,i%3!=0);
    }
    std::puts("PASS voxel atlas bitmap: legacy/scalar parity, word boundaries, zero height, padding and 1024 interleaved rectangles");
}
'''
    fixture.write_bytes(prefix.encode('ascii') + legacy + suffix.encode('ascii'))
    exe = work / 'voxel-bitmap-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2',
                    '/I' + str(android.parent / 'source/build/include'), fixture,
                    android / 'app/jni/core_voxel_bitmap.cpp', '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True, timeout=8)
