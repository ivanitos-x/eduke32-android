"""Pinned MD2 corner conversion, with caller-owned relocation and byte parity."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
source = subprocess.check_output(
    ['git','show','8e07d7477:source/build/src/mdsprite.cpp'], cwd=root).decode('utf-8')
start = source.index('    // triangle converting\n', source.index('static md2model_t *md2load('))
end = source.index('    //OSD_Printf("Finished md3 conversion.', start)
oracle = source[start:end]
assert sha256(oracle.encode()).hexdigest() == '6f449615b0c2d2c774250d6c4fd0e3563f373f28d8b684bcbd57a33ec16eca5d'
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'

fixture = r"""
#include "android_md3_geometry.h"
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace loguru {
void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); }
}

static void legacy(const AndroidMD2Geometry &g)
{
    md2model_t model{};
    md3surf_t surface{};
    md2head_t head{};
    md2model_t *m = &model;
    md3surf_t *s = &surface;
    md2frame_t *f;
    int32_t i, j, k;
    m->frames = const_cast<char *>(g.frames);
    m->tris = const_cast<md2tri_t *>(g.triangles);
    m->uv = const_cast<md2uv_t *>(g.texcoords);
    m->numframes = g.frameCount;
    m->framebytes = g.frameBytes;
    head.numtris = g.triangleCount;
    head.skinxsiz = g.skinWidth;
    head.skinysiz = g.skinHeight;
    s->numverts = g.vertexCount;
    s->tris = g.outTriangles;
    s->uv = g.outTexcoords;
    s->xyzn = g.outPositions;
@ORACLE@
}

static void require(bool condition, const char *message)
{
    if (!condition) { std::fprintf(stderr, "MD2 parity: %s\n", message); std::abort(); }
}

template<typename T> bool equal(const std::vector<T> &a, const std::vector<T> &b)
{
    return a.size()==b.size() && std::memcmp(a.data(), b.data(), a.size()*sizeof(T))==0;
}

template<typename T> std::vector<T> pattern(size_t n)
{
    std::vector<T> v(n);
    std::memset(v.data(), 0x5a, v.size()*sizeof(T));
    return v;
}

struct Output {
    std::vector<md3tri_t> tris;
    std::vector<md3uv_t> uv;
    std::vector<md3xyzn_t> positions;
    Output(int faces,int frames):tris(pattern<md3tri_t>(faces+2)),
        uv(pattern<md3uv_t>(faces*3+2)),positions(pattern<md3xyzn_t>(faces*3*frames+2)){}
};

static void test(int faces, int frames, uint32_t seed)
{
    std::mt19937 rng(seed);
    int vertices = 3 + rng()%127, uvs = 3 + rng()%137;
    int stride = offsetof(md2frame_t,verts) + sizeof(md2vert_t)*vertices + 4*(rng()%8);
    std::vector<char> buffer(stride*frames+8, char(0x75));
    for (int k=0;k<frames;++k)
    {
        auto *f=(md2frame_t *)(buffer.data()+4+k*stride);
        f->mul.x=float(int(rng()%400)-200)/997.f;
        f->mul.y=float(int(rng()%400)-200)/983.f;
        f->mul.z=float(int(rng()%400)-200)/967.f;
        f->add.x=float(int(rng()%240)-120)/97.f;
        f->add.y=float(int(rng()%240)-120)/83.f;
        f->add.z=float(int(rng()%240)-120)/89.f;
        for (int v=0;v<vertices;++v)
            for (int a=0;a<3;++a) f->verts[v].v[a]=uint8_t(rng());
    }
    std::vector<md2tri_t> tris(faces+2);
    std::vector<md2uv_t> uv(uvs+2);
    for (int i=1;i<=uvs;++i)
    {
        uv[i].u=int16_t(int(rng()%65536)-32768);
        uv[i].v=int16_t(int(rng()%65536)-32768);
    }
    for (int i=1;i<=faces;++i)
        for (int j=0;j<3;++j)
        {
            tris[i].v[j]=rng()%vertices;
            tris[i].u[j]=rng()%uvs;
        }
    // Explicit duplicated position with independent UVs, preserving seams.
    if (faces>0) { tris[1].v[0]=tris[1].v[1]=0; tris[1].u[0]=0; tris[1].u[1]=1; uv[1]={-23,61}; uv[2]={101,-7}; }
    auto savedFrames=buffer;
    auto savedTris=tris;
    auto savedUv=uv;
    Output a(faces,frames),b(faces,frames);
    auto untouched=a;
    AndroidMD2Geometry g{buffer.data()+4,tris.data()+1,uv.data()+1,
                         a.tris.data()+1,a.uv.data()+1,a.positions.data()+1,
                         stride,frames,faces,faces*3,1+int(rng()%1024),1+int(rng()%1024)};
    legacy(g);
    g.outTriangles=b.tris.data()+1; g.outTexcoords=b.uv.data()+1; g.outPositions=b.positions.data()+1;
    EDukeMD2ConvertGeometry(&g);
    require(equal(a.tris,b.tris)&&equal(a.uv,b.uv)&&equal(a.positions,b.positions),"pinned oracle exact bytes");
    require(equal(buffer,savedFrames)&&equal(tris,savedTris)&&equal(uv,savedUv),"input arrays untouched");
    require(std::memcmp(&b.tris.front(),&untouched.tris.front(),sizeof(md3tri_t))==0&&
            std::memcmp(&b.tris.back(),&untouched.tris.back(),sizeof(md3tri_t))==0&&
            std::memcmp(&b.uv.front(),&untouched.uv.front(),sizeof(md3uv_t))==0&&
            std::memcmp(&b.uv.back(),&untouched.uv.back(),sizeof(md3uv_t))==0&&
            std::memcmp(&b.positions.front(),&untouched.positions.front(),sizeof(md3xyzn_t))==0&&
            std::memcmp(&b.positions.back(),&untouched.positions.back(),sizeof(md3xyzn_t))==0,"output guards");
    for (size_t i=1;i+1<b.positions.size();++i)
        require(b.positions[i].nlat==0x5a&&b.positions[i].nlng==0x5a,"packed normal bytes untouched");
    if (faces>0)
    {
        require(b.tris[1].i[0]==0&&b.tris[1].i[1]==1&&b.tris[1].i[2]==2,"triangle indices");
        require(b.uv[1].u!=b.uv[2].u&&b.uv[1].v!=b.uv[2].v,"seam UV duplication");
        if (frames>0)
            require(std::memcmp(&b.positions[1],&b.positions[2],sizeof(md3xyzn_t))==0,"same position at seam");
    }
}
int main()
{
    test(0,0,1); test(0,4,2); test(8,0,3);
    for (uint32_t i=0;i<192;++i) test(1+i%180,1+i%7,0x301+i);
    std::puts("PASS exact MD2→MD3 triangle/UV/position bits on 192 seeded surfaces + 3 empty cases; caller frame strides, UV seams, guards, packed normals and source bytes unchanged");
}
"""

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    harness = work / 'md2-geometry.cpp'
    harness.write_text(fixture.replace('@ORACLE@',oracle), encoding='utf-8')
    build = root / 'source/build'
    includes = ['/I' + str(build / 'include'), '/I' + str(root / 'source/glad/include')]
    support = [str(build / 'src' / unit) for unit in ('smmalloc.cpp', 'smmalloc_generic.cpp', 'smmalloc_tls.cpp')]
    subprocess.run([compiler,'/nologo','/O2','/EHsc','/std:c++17','/DUSE_OPENGL=1','/DNOASM=1',
                    *includes,str(harness),str(root/'android/app/jni/core_md3_geometry.cpp'),*support,
                    '/Fe:md2-geometry.exe'],cwd=work,check=True)
    subprocess.run([str(work/'md2-geometry.exe')],cwd=work,check=True,timeout=20)
