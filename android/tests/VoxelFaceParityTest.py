"""Check shared voxel face order and coverage against the pinned scan."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

android = Path(__file__).resolve().parents[1]
original = Path(sys.argv[1]).resolve() / 'source/build/src/voxmodel.cpp'
compiler = sys.argv[2] if len(sys.argv) > 2 else 'cl'
source = original.read_bytes().replace(b'\r\n', b'\n')
occupancy = source[source.index(b'static inline int32_t isolid('):source.index(b'static FORCE_INLINE int isair(')]
faces = source[source.index(b'    int32_t ov, oz=0;'):source.index(b'        if (!cnt)')]
assert sha256(occupancy).hexdigest() == '1ae5f910db2179469747ae9814fb52edf8a4888dff9e532398548f73a609baab'
assert sha256(faces).hexdigest() == 'cc59d407ef720ebfc5e2776ee5639f0f1eb09f614768f650e681c27df6493e92'

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    fixture = work / 'voxel-faces.cpp'
    prefix = r'''
#include "voxel_faces.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

using std::max;
#define SHIFTMOD32(n) ((n) & 31)

static void legacyScan(VoxelFaceEnumeration &scan, VoxelFaceCallback daquad)
{
    struct { int32_t x, y, z; } const voxsiz{scan.sizeX, scan.sizeY, scan.sizeZ};
    auto const vbit = scan.occupied;
    auto const yzsiz = scan.yzSize;
    auto const isolid = [&](int32_t x, int32_t y, int32_t z) -> int32_t
'''
    original_query = occupancy[occupancy.index(b'{'):occupancy.rindex(b'}')+1]
    middle = r''';
    auto const bx0 = scan.runStarts;
    auto const by0 = scan.runBoundaries;
    int32_t i, ov;
    auto &oz = scan.lastBoundary;
'''
    suffix = r'''
}

namespace {
using Face = std::array<int32_t, 10>;
using Events = std::vector<Face>;

Events *receiver, *innerReceiver;
VoxelFaceEnumeration *innerScan;
#define FACE_ARGS int32_t x0,int32_t y0,int32_t z0,int32_t x1,int32_t y1,int32_t z1,int32_t x2,int32_t y2,int32_t z2,int32_t face
#define FACE_VALUES x0,y0,z0,x1,y1,z1,x2,y2,z2,face

void receive(FACE_ARGS) { receiver->push_back({FACE_VALUES}); }
void receiveInner(FACE_ARGS) { innerReceiver->push_back({FACE_VALUES}); }
void receiveNested(FACE_ARGS)
{
    receive(FACE_VALUES);
    if (innerScan) {
        auto *next = innerScan;
        innerScan = nullptr;
        EDukeVoxelEnumerateFaces(next, receiveInner);
    }
}

void expect(bool condition, char const *message)
{
    if (condition) return;
    std::fprintf(stderr, "Voxel face parity: %s\n", message);
    std::abort();
}

struct Volume {
    int x, y, z;
    std::vector<int32_t> bits;
    Volume(int x, int y, int z) : x(x), y(y), z(z), bits((x*y*z+31)/32 + 1) {}

    int index(int i, int j, int k) const { return (i*y+j)*z+k; }
    bool inside(int i, int j, int k) const {
        return i>=0 && j>=0 && k>=0 && i<x && j<y && k<z;
    }
    bool solid(int i, int j, int k) const {
        int n = index(i,j,k);
        return inside(i,j,k) && (uint32_t(bits[n>>5]) & (1u<<(n&31)));
    }
    void set(int n) { bits[n>>5] = int32_t(uint32_t(bits[n>>5]) | (1u<<(n&31))); }
};

constexpr int32_t guard = 0x241e717;
struct Scratch {
    std::vector<int32_t> starts, boundaries;
    VoxelFaceEnumeration scan;

    explicit Scratch(Volume const &volume)
        : starts(max(volume.y, volume.z)+3, guard), boundaries(starts.size(), guard),
          scan{volume.bits.data(), volume.x, volume.y, volume.z, volume.y*volume.z,
               starts.data()+1, boundaries.data()+1, 0} {}
};

void compareScratch(Scratch const &actual, Scratch const &expected)
{
    expect(actual.scan.lastBoundary == expected.scan.lastBoundary, "boundary cursor");
    expect(actual.starts == expected.starts && actual.boundaries == expected.boundaries, "scratch writes");
    expect(actual.starts.front() == guard && actual.starts.back() == guard &&
           actual.boundaries.front() == guard && actual.boundaries.back() == guard, "scratch bounds");
}

void checkCoverage(Volume const &volume, Events const &events)
{
    constexpr int normal[6][3] = {{0,-1,0},{0,1,0},{0,0,1},{0,0,-1},{1,0,0},{-1,0,0}};
    constexpr int axes[6] = {1,1,2,2,0,0};
    std::vector<uint8_t> expected(volume.x*volume.y*volume.z*6), covered(expected.size());
    for (int x=0; x<volume.x; ++x)
        for (int y=0; y<volume.y; ++y)
            for (int z=0; z<volume.z; ++z)
                if (volume.solid(x,y,z))
                    for (unsigned face=0; face<6; ++face)
                        expected[volume.index(x,y,z)*6+face] =
                            !volume.solid(x+normal[face][0],y+normal[face][1],z+normal[face][2]);

    for (auto const &event : events) {
        int const face = event[9];
        expect(face >= 0 && face < 6, "invalid orientation");
        int const axis = axes[face];
        int end[] = {event[6],event[7],event[8]};
        expect(event[axis] == event[axis+3] && event[axis] == event[axis+6], "face left its plane");
        ++end[axis];
        for (int x=event[0]; x<end[0]; ++x)
            for (int y=event[1]; y<end[1]; ++y)
                for (int z=event[2]; z<end[2]; ++z) {
                    expect(volume.inside(x,y,z), "voxel outside its volume");
                    auto &cell = covered[volume.index(x,y,z)*6+face];
                    expect(!cell, "duplicate exposed voxel face");
                    cell = 1;
                }
    }
    expect(covered == expected, "different exposed-surface coverage");
}

Events check(Volume const &volume, bool coverage = true)
{
    Scratch old(volume), current(volume);
    Events expected, actual;
    for (int pass=0; pass<2; ++pass) {
        expected.clear();
        actual.clear();
        receiver = &expected;
        legacyScan(old.scan, receive);
        receiver = &actual;
        EDukeVoxelEnumerateFaces(&current.scan, receive);
        expect(actual == expected,"face order, winding or dimensions");
        compareScratch(current,old);
    }
    if (coverage) checkCoverage(volume,actual);
    return actual;
}
}

int main()
{
    Volume empty(0,0,0), flat(5,0,7), single(1,1,1), solid(5,2,17);
    expect(check(empty).empty() && check(flat).empty(), "empty surfaces");
    single.set(0);
    Events const first = check(single);
    Events const golden{{{0,0,0,1,0,0,1,0,1,0}}, {{0,0,0,1,0,0,1,0,1,1}},
                        {{0,0,0,1,0,0,1,1,0,2}}, {{0,0,0,1,0,0,1,1,0,3}},
                        {{0,0,0,0,1,0,0,1,1,4}}, {{0,0,0,0,1,0,0,1,1,5}}};
    expect(first == golden,"singleton face order");
    for (int i=0;i<solid.x*solid.y*solid.z;++i) solid.set(i);
    auto const solidExpected = check(solid);
    expect(solidExpected.size() == 6, "solid box has six faces");

    std::mt19937 random(0x907);
    for (unsigned i=0;i<256;++i) {
        Volume sample(1+int(random()%7),1+int(random()%8),1+int(random()%11));
        for (int n=0;n<sample.x*sample.y*sample.z;++n)
            if ((random()&15) <= i%16) sample.set(n);
        check(sample);
    }
    Volume cyan(1,4,95);
    for (int n=0;n<cyan.x*cyan.y*cyan.z;++n)
        if (n%7<3) cyan.set(n);
    auto const striped = check(cyan);
    Scratch outer(solid), inner(cyan);
    Events outerFaces, nestedFaces;
    receiver = &outerFaces;
    innerReceiver = &nestedFaces;
    innerScan = &inner.scan;
    EDukeVoxelEnumerateFaces(&outer.scan, receiveNested);
    expect(!innerScan && outerFaces==solidExpected && nestedFaces==striped,"nested scratch ownership");
    std::puts("PASS voxel face enumeration: exact old order and scratch parity, scalar coverage, nested scans, 256 seeded volumes");
}
'''
    begin = faces.index(b'        memset(by0,')
    fixture.write_bytes(prefix.encode('ascii') + original_query + middle.encode('ascii') + faces[begin:] + suffix.encode('ascii'))
    exe = work / 'voxel-face-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2',
                    '/I' + str(android.parent / 'source/build/include'), fixture,
                    android / 'app/jni/core_voxel_faces.cpp', '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True, timeout=8)
