"""Compare shared voxel mesh buffers bitwise against the pinned CPU loop."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile


android = Path(__file__).resolve().parents[1]
engine = android.parent / 'source/build'
pinned = Path(sys.argv[1]).resolve() / 'source/build'
compiler = sys.argv[2] if len(sys.argv) > 2 else 'cl'
original = (pinned / 'src/voxmodel.cpp').read_text(encoding='utf-8')
begin = original.index('    const float phack[2]')
allocate = original.index('    gvox->vertex =', begin)
emit = original.index('    const float ru =', allocate)
end = original.index('    DO_FREE_AND_NULL(gquad);', emit)
assert sha256(original[begin:end].encode()).hexdigest() == 'b0b6c748d58609105902982456617c477cb9c97f6ae2014077c81dbb80d0b9cd'

fixture = r'''
#include "voxel_mesh.h"
#include "voxel_faces.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

// The allocator objects reference this handler. The mesh never uses it.
namespace loguru {
void log_and_abort(int, const char *, const char *, unsigned, const char *, ...) { std::abort(); }
}

static void legacyMesh(voxrect_t const *gquad, voxmodel_t *gvox)
{
@PINNED@
}

namespace {
void expect(bool value, char const *reason)
{
    if (!value)
    {
        std::fprintf(stderr, "Voxel mesh parity: %s\n", reason);
        std::abort();
    }
}

struct Mesh {
    static constexpr float vertexGuard = -991.75f;
    static constexpr uint32_t indexGuard = 0xae00122f;
    std::vector<float> vertices;
    std::vector<uint32_t> indices;

    explicit Mesh(size_t count) : vertices(count * 20 + 2, vertexGuard),
                                  indices(count * 6 + 2, indexGuard) {}

    void checkGuards() const
    {
        expect(vertices.front() == vertexGuard && vertices.back() == vertexGuard &&
               indices.front() == indexGuard && indices.back() == indexGuard, "output buffer bounds");
    }
};

Mesh compare(std::vector<voxrect_t> const &quads, int width, int height)
{
    Mesh reference(quads.size()), actual(quads.size());
    voxmodel_t old{};
    old.qcnt = int32_t(quads.size());
    old.mytexx = width;
    old.mytexy = height;
    old.vertex = reference.vertices.data() + 1;
    old.index = reference.indices.data() + 1;
    legacyMesh(quads.data(), &old);
    EDukeVoxelEmitMesh(quads.data(), old.qcnt, width, height, actual.vertices.data()+1, actual.indices.data()+1);
    actual.checkGuards();
    expect(std::memcmp(actual.vertices.data(), reference.vertices.data(), actual.vertices.size()*sizeof(float)) == 0,
           "float component bits");
    expect(actual.indices == reference.indices, "triangle index order");

    for (size_t quad=0; quad<quads.size(); ++quad)
    {
        constexpr uint32_t order[] = {0,1,2,0,2,3};
        for (size_t index=0; index<6; ++index)
            expect(actual.indices[1+quad*6+index] == quad*4+order[index], "winding");
    }
    return actual;
}

std::vector<voxrect_t> *faceQuads;
bool runNested;

void emitFace(int32_t x0, int32_t y0, int32_t z0, int32_t x1, int32_t y1, int32_t z1,
              int32_t x2, int32_t y2, int32_t z2, int32_t face)
{
    // Use the face scan's three corners to form a consistently ordered quad.
    int32_t const corners[4][3] = {{x0,y0,z0}, {x1,y1,z1}, {x2,y2,z2}, {x0+x2-x1,y0+y2-y1,z0+z2-z1}};
    voxrect_t quad{};
    for (unsigned i=0; i<4; ++i)
    {
        quad.v[i].x = uint16_t(corners[i][0]);
        quad.v[i].y = uint16_t(corners[i][1]);
        quad.v[i].z = uint16_t(corners[i][2]);
        quad.v[i].u = uint16_t(7*face+i);
        quad.v[i].v = uint16_t(5*face+2*i);
    }
    faceQuads->push_back(quad);
    if (runNested)
    {
        runNested = false;
        compare({quad}, 127, 251);
    }
}

std::vector<voxrect_t> volumeFaces(int x, int y, int z, unsigned fill, std::mt19937 &random)
{
    std::vector<int32_t> bits((x*y*z+31)/32+1), starts(128), boundaries(128);
    for (int i=0; i<x*y*z; ++i)
        if (random()%100 < fill)
            bits[i>>5] = int32_t(uint32_t(bits[i>>5]) | (1u<<(i&31)));

    std::vector<voxrect_t> quads;
    faceQuads = &quads;
    runNested = true;
    VoxelFaceEnumeration scan{bits.data(), x, y, z, y*z, starts.data(), boundaries.data(), 0};
    EDukeVoxelEnumerateFaces(&scan, emitFace);
    faceQuads = nullptr;
    expect(runNested == quads.empty(), "nested emission during face scan");
    return quads;
}

std::vector<voxrect_t> boundaryQuads()
{
    std::vector<voxrect_t> quads(2);
    uint16_t const edge[] = {0, 1, 32767, 32768, 65534, 65535};
    for (unsigned q=0; q<2; ++q)
        for (unsigned v=0; v<4; ++v)
        {
            auto &corner = quads[q].v[v];
            corner.x = edge[q+v];
            corner.y = edge[q+v+1];
            corner.z = edge[5-q-v];
            corner.u = edge[5-v];
            corner.v = edge[v];
        }
    return quads;
}
}

int main()
{
    EDukeVoxelEmitMesh(nullptr, 0, 1, 1, nullptr, nullptr);
    compare({}, 1, 1);
    voxrect_t square{};
    square.v[1].x = square.v[2].x = square.v[2].y = square.v[3].y = 1;
    square.v[2].u = 9;
    square.v[2].v = 25;
    auto const golden = compare({square}, 16, 32);
    expect(golden.vertices[1] == -1.f/256.f && golden.vertices[2] == -1.f/256.f &&
           golden.vertices[3] == 0.f && golden.vertices[11] == 1.f+1.f/256.f &&
           golden.vertices[14] == 9.f/16.f && golden.vertices[15] == 25.f/32.f, "scalar golden quad");

    auto const boundary = boundaryQuads();
    auto const kept = compare(boundary, 65535, 32768);
    std::mt19937 random(0x286);
    for (unsigned i=0; i<192; ++i)
    {
        auto const quads = volumeFaces(1+random()%15, 1+random()%15, 1+random()%31, i%101, random);
        compare(quads, 64+random()%2048, 64+random()%2048);
        compare(boundary, 1, 65536);
    }
    auto const repeated = compare(boundary, 65535, 32768);
    expect(std::memcmp(kept.vertices.data(), repeated.vertices.data(), kept.vertices.size()*sizeof(float)) == 0 &&
           kept.indices == repeated.indices, "interleaved inputs and outputs");
    std::puts("PASS voxel mesh bitwise parity on 192 seeded volumes, nested and interleaved calls, and unsigned boundaries");
}
'''

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    test = work / 'voxel-mesh.cpp'
    test.write_text(fixture.replace('@PINNED@', original[begin:allocate] + original[emit:end]), encoding='utf-8')
    include = ['/I' + str(engine / 'include'), '/I' + str(engine.parent / 'glad/include')]
    # MSVC emits references to the allocator through the engine headers.
    support = [str(engine / 'src' / unit) for unit in
               ('smmalloc.cpp', 'smmalloc_generic.cpp', 'smmalloc_tls.cpp')]
    subprocess.run([compiler, '/nologo', '/O2', '/EHsc', '/std:c++17', '/DUSE_OPENGL=1', '/DNOASM=1', *include,
                    str(test), str(android / 'app/jni/core_voxel_mesh.cpp'),
                    str(android / 'app/jni/core_voxel_faces.cpp'), *support, '/Fe:voxel-mesh.exe'], cwd=work, check=True)
    subprocess.run([str(work / 'voxel-mesh.exe')], cwd=work, check=True)
