"""Check shared model geometry against the pinned Android MD3 CPU pass."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[2]
source_path = 'source/build/src/mdsprite.cpp'
baseline = subprocess.check_output(['git', 'show', 'ed5bf497f:' + source_path], cwd=root).decode('utf-8')
current = (root / source_path).read_text(encoding='utf-8')
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'


def span(text, start, end, after=0):
    begin = text.index(start, after)
    return text[begin:text.index(end, begin + len(start))]


math = span(baseline, 'static inline void  invertmatrix(', '\n#endif')
geometry = span(baseline, '        verti = 0;', '        ++surfi;', baseline.index('int      md3postload_polymer('))
assert sha256(math.encode()).hexdigest() == '18eb3627d93515fc44f1b44f4347255de6a5c37cff2596f6a252e6f5b3dc2a22'
assert sha256(geometry.encode()).hexdigest() == '0e32a5f0471b55605b84c4b8594537bcb4e90c23c0234c5556f35669266ab4f6'


def loaders(text):
    md2 = text.index('static md2model_t *md2load(')
    md3 = text.index('static md3model_t *md3load(', md2)
    end = '\n    return m;\n}'
    return text[md2:text.index(end, md3)+len(end)]


# Only the shared MD2 conversion and the two explicitly audited safety guards
# may differ. MD2LoaderBoundsTest exercises the new guards; remove those exact
# statements here to retain the original byte-identical VFS/loader oracle.
# The shared MD3 loader is tested independently by MD3LoaderPlanTest.
client_loaders = loaders(current).replace('#ifdef EDUKE_SHARED_MD3_GEOMETRY\n#include "android_md3_loader_client.inc"\n#else\n', '')
header_guard = '\n#ifdef EDUKE_SHARED_MD3_GEOMETRY\n    if (!EDukeMD2ValidateHeader(&head, kfilelength(fil))) { Xfree(m); return nullptr; }\n#endif'
index_guard = '#ifdef EDUKE_SHARED_MD3_GEOMETRY\n    if (!EDukeMD2ValidateIndices(m->tris, head.numtris, head.numverts, head.numuv)) { md2free(m); return nullptr; }\n#endif\n\n'
assert client_loaders.count(header_guard) == client_loaders.count(index_guard) == 1
client_loaders = client_loaders.replace(header_guard, '').replace(index_guard, '')
begin = client_loaders.index('#ifdef EDUKE_SHARED_MD3_GEOMETRY\n')
fallback = client_loaders.index('#else\n', begin) + len('#else\n')
end = client_loaders.index('#endif\n', fallback)
assert loaders(baseline) == client_loaders[:begin] + client_loaders[fallback:end] + client_loaders[end + len('#endif\n'):], 'MD2 and MD3 VFS and file validation must match the baseline'

md3_loader = loaders(current).split('static md3model_t *md3load(', 1)[1]

fixture = r'''
#include "android_md3_geometry.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

// The host toolchain emits references through the unused engine allocator
// wrappers. Abort if those wrappers ever reach their fatal logging path.
namespace loguru {
void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); }
}

@MATH@

static bool legacyGeometry(AndroidMD3Geometry const &work)
{
    md3model_t model{};
    md3surf_t surface{};
    md3model_t *m = &model;
    md3surf_t *s = &surface;
    m->head.numframes = work.frameCount;
    s->numverts = work.vertexCount;
    s->numtris = work.triangleCount;
    s->xyzn = const_cast<md3xyzn_t *>(work.positions);
    s->tris = const_cast<md3tri_t *>(work.triangles);
    s->uv = const_cast<md3uv_t *>(work.texcoords);
    s->geometry = work.vertices;
    int32_t *tribuf = work.triangleUses;
    const float *g_mdcos = work.cosine, *g_mdsin = work.sine;
    int framei, verti, trii;
    float vec1[5], vec2[5], mat[9], r;
@GEOMETRY@
    return true;
}

namespace {
constexpr float vertexGuard = -712.5f;
constexpr int32_t triangleGuard = 0x7623551;

void require(bool result, char const *what)
{
    if (result) return;
    std::fprintf(stderr, "MD3 geometry parity: %s\n", what);
    std::abort();
}

struct Cursor {
    const unsigned char *bytes;
    size_t size;
    size_t position = 0;
};

void klseek(Cursor *cursor, int32_t offset, int whence)
{
    require(offset >= 0 && whence == SEEK_SET, "bounded MD3 seek");
    cursor->position = size_t(offset);
}

#undef kread
int32_t kread(Cursor *cursor, void *output, int32_t wanted)
{
    require(wanted >= 0, "bounded MD3 read size");
    size_t const remaining = cursor->position < cursor->size ? cursor->size-cursor->position : 0;
    size_t const copied = (std::min)(size_t(wanted), remaining);
    if (copied) std::memcpy(output,cursor->bytes+cursor->position,copied);
    cursor->position += copied;
    return int32_t(copied);
}

int allocations, maxmodelverts, maxmodeltris;

void *loaderAlloc(void *pointer)
{
    require(pointer != nullptr,"MD3 fixture allocation");
    ++allocations;
    return pointer;
}

void loaderFree(void *pointer)
{
    if (pointer) --allocations;
    std::free(pointer);
}

// The in-memory fixture exercises the real reads with CPU-only cleanup.
void md3free(md3model_t *model)
{
    if (model->head.surfs)
        for (int i=0; i<model->head.numsurfs; ++i)
            loaderFree(model->head.surfs[i].tris);
    loaderFree(model->head.surfs);
    loaderFree(model->head.frames);
    loaderFree(model->head.tags);
    loaderFree(model->indexes);
    loaderFree(model->vindexes);
    loaderFree(model->maxdepths);
    loaderFree(model);
}

#undef Xmalloc
#undef Xcalloc
#define Xmalloc(n) loaderAlloc(std::malloc(n))
#define Xcalloc(n,s) loaderAlloc(std::calloc(n,s))
#define buildvfs_kfd Cursor *
@LOADER@
#undef buildvfs_kfd
#undef Xmalloc
#undef Xcalloc

void checkTruncation()
{
    md3head_t header{};
    header.id = IDP3_MAGIC;
    header.vers = 15;
    header.numframes = header.numsurfs = 1;
    header.ofsframes = SIZEOF_MD3HEAD_T;
    header.ofstags = header.ofssurfs = header.ofsframes+sizeof(md3frame_t);
    md3surf_t surface{};
    surface.id = IDP3_MAGIC;
    surface.numframes = surface.numtris = surface.numshaders = 1;
    surface.numverts = 3;
    surface.ofstris = SIZEOF_MD3SURF_T;
    surface.ofsshaders = surface.ofstris+sizeof(md3tri_t);
    surface.ofsuv = surface.ofsshaders+sizeof(md3shader_t);
    surface.ofsxyzn = surface.ofsuv+3*sizeof(md3uv_t);
    surface.ofsend = surface.ofsxyzn+3*sizeof(md3xyzn_t);
    header.eof = header.ofssurfs+surface.ofsend;
    std::vector<unsigned char> bytes(header.eof);
    std::memcpy(bytes.data(),&header,SIZEOF_MD3HEAD_T);
    std::memcpy(bytes.data()+header.ofssurfs,&surface,SIZEOF_MD3SURF_T);

    for (size_t size=0; size<bytes.size(); ++size)
    {
        Cursor truncated{bytes.data(),size};
        require(!md3load(&truncated) && allocations == 0, "truncated MD3 rejected and freed");
    }
    Cursor complete{bytes.data(),bytes.size()};
    auto *model = md3load(&complete);
    require(model && model->head.surfs[0].numverts == 3, "complete synthetic MD3 loaded");
    md3free(model);
    require(allocations == 0,"MD3 loader cleanup");
}

struct Trig {
    float cosine[256], sine[256];
    Trig()
    {
        for (int i=0; i<256; ++i)
        {
            float const angle = i * (2.f * fPI) * (1.f/255.f);
            cosine[i] = cosf(angle);
            sine[i] = sinf(angle);
        }
    }
};

struct Surface {
    std::vector<md3xyzn_t> positions;
    std::vector<md3tri_t> triangles;
    std::vector<md3uv_t> uv;
    int frames;

    Surface(int vertices, int count, int frames)
        : positions(vertices*frames), triangles(count), uv(vertices), frames(frames) {}
};

struct Geometry {
    std::vector<float> vertices;
    std::vector<int32_t> uses;

    explicit Geometry(Surface const &surface)
        : vertices(surface.positions.size()*15+2), uses(surface.uv.size()+2)
    {
        vertices.front() = vertices.back() = vertexGuard;
        uses.front() = uses.back() = triangleGuard;
    }

    AndroidMD3Geometry job(Surface const &surface, Trig const &trig)
    {
        return {surface.positions.data(), surface.triangles.data(), surface.uv.data(), trig.cosine, trig.sine,
                vertices.data()+1, uses.data()+1, int32_t(surface.uv.size()),
                int32_t(surface.triangles.size()), surface.frames};
    }

    void sameAs(Geometry const &other) const
    {
        require(std::memcmp(vertices.data(), other.vertices.data(), vertices.size()*sizeof(float)) == 0,
                "vertex, normal or tangent matrix bits");
        require(uses == other.uses, "triangle reference counts");
        require(vertices.front() == vertexGuard && vertices.back() == vertexGuard &&
                uses.front() == triangleGuard && uses.back() == triangleGuard, "caller buffer bounds");
    }
};

void compare(Surface const &surface, Trig const &trig, bool valid, Geometry const *held=nullptr,
             Geometry const *snapshot=nullptr)
{
    Geometry actual(surface), expected(surface);
    auto const work = actual.job(surface,trig);
    require(EDukeMD3BuildGeometry(&work) == valid && legacyGeometry(expected.job(surface,trig)) == valid,
            "triangle validation and partial conversion status");
    actual.sameAs(expected);
    if (held) held->sameAs(*snapshot);
}
}

int main()
{
    checkTruncation();
    Trig trig;
    Surface flat(3, 1, 1);
    flat.positions = {{-64,0,0,0,0},{0,0,64,0,0},{64,0,0,0,0}};
    flat.triangles[0] = {{0,1,2}};
    Geometry held(flat);
    auto const flatJob = held.job(flat, trig);
    require(EDukeMD3BuildGeometry(&flatJob), "degenerate UV surface");
    const float identity[] = {1.f,0.f,0.f,0.f,1.f,0.f,0.f,0.f,1.f};
    require(held.vertices[1] == -64.f && held.vertices[6] == 1.f &&
            std::memcmp(held.vertices.data()+7,identity,sizeof(identity)) == 0, "singular tangent fallback");
    Geometry const snapshot = held;
    compare(flat,trig,true);
    compare(Surface(0,0,0),trig,true);
    compare(Surface(0,0,3),trig,true);
    compare(Surface(4,1,0),trig,true);
    std::mt19937 random(0x293);
    for (int i=0; i<192; ++i)
    {
        int const vertices = 1+random()%128;
        int const triangles = 1+random()%180;
        Surface surface(vertices, triangles, 1+random()%6);
        for (auto &p : surface.positions)
        {
            p.x = int16_t(int(random()%65536)-32768);
            p.y = int16_t(int(random()%65536)-32768);
            p.z = int16_t(int(random()%65536)-32768);
            p.nlat = uint8_t(random());
            p.nlng = uint8_t(random());
        }
        if (i%6)
            for (auto &uv : surface.uv)
            {
                uv.u = (int(random()%512)-256)/97.f;
                uv.v = (int(random()%512)-256)/77.f;
            }
        for (auto &triangle : surface.triangles)
            for (auto &index : triangle.i)
                index = random()%vertices;
        bool const invalid = i%7 == 0 || i%7 == 1;
        if (invalid)
            surface.triangles[triangles/2].i[i%3] = i%7 ? -1 : vertices;
        compare(surface,trig,!invalid,&held,&snapshot);
    }
    std::puts("PASS bitwise MD3 geometry parity on 192 surfaces, interleaving, invalid indices, and loader truncation");
}
'''

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    harness = work / 'md3-geometry.cpp'
    harness.write_text(fixture.replace('@MATH@', math).replace('@GEOMETRY@', geometry)
                       .replace('@LOADER@', 'static md3model_t *md3load(' + md3_loader), encoding='utf-8')
    build = root / 'source/build'
    includes = ['/I' + str(build / 'include'), '/I' + str(root / 'source/glad/include')]
    support = [str(build / 'src' / unit) for unit in ('smmalloc.cpp', 'smmalloc_generic.cpp', 'smmalloc_tls.cpp')]
    subprocess.run([compiler, '/nologo', '/O2', '/EHsc', '/std:c++17', '/DUSE_OPENGL=1', '/DNOASM=1',
                    *includes, str(harness), str(root / 'android/app/jni/core_md3_geometry.cpp'),
                    *support, '/Fe:md3-geometry.exe'], cwd=work, check=True)
    subprocess.run([str(work / 'md3-geometry.exe')], cwd=work, check=True, timeout=20)
