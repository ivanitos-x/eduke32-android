// Compare binary output from unmodified 254 and candidate with the same compiler.
// Link imgui.cpp, imgui_draw.cpp, imgui_tables.cpp, imgui_widgets.cpp with section GC.
// Shared builds also link core_imgui_geometry.cpp and define EDUKE_IMGUI_GEOMETRY.
// Define TEST_STROKE_CORE only for the new shared build to test guarded spans.
#include "imgui.h"
#include "imgui_internal.h"
#ifdef TEST_STROKE_CORE
#include "../../source/imgui/src/imgui_geometry.h"
#endif
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#ifdef NDEBUG
#error Enable assertions
#endif

static FILE* output;
static int allocs, live, cases;
static void* allocate(size_t n, void*) { ++allocs; ++live; return malloc(n); }
static void release(void* p, void*) { if (p) --live; free(p); }
static void emit(const void* data, size_t size)
{
    if (size) assert(fwrite(data, 1, size, output) == size);
}

#ifdef TEST_STROKE_CORE
template<typename T> struct Guard
{
    T mem[256];
    T* start(int count)
    {
        assert(count >= 0 && count + 2 <= 256);
        memset(mem, 0xa5, sizeof(mem));
        return mem+1;
    }
    void check(int count) const
    {
        auto const bytes = reinterpret_cast<unsigned char const*>(mem);
        for (size_t i=0; i<sizeof(mem); ++i)
            if (i<sizeof(T) || i>=(count+1)*sizeof(T)) assert(bytes[i]==0xa5);
    }
};
#endif

static void exercise(ImDrawList& list, const ImVec2* points, int n, int mode, int kind,
                     bool closed, ImU32 color, float width, float fringe, bool rollover=false)
{
    ++cases;
    list._ResetForNewFrame();
    list.Flags = ImDrawListFlags_AllowVtxOffset;
    if (mode) list.Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill;
    if (mode==2) list.Flags |= ImDrawListFlags_AntiAliasedLinesUseTex;
    list._FringeScale = fringe;
    list.AddRectFilled(ImVec2(-10,-8), ImVec2(-6,-4), 0x97653210);
    if (rollover)
    {
        list.PrimReserve(0,65528);
        list._VtxWritePtr += 65528;
        list._VtxCurrentIdx += 65528;
    }
    int const first = list.VtxBuffer.Size;
    if (kind==0) list.AddPolyline(points,n,color,closed ? ImDrawFlags_Closed : 0,width);
    if (kind==1) list.AddConvexPolyFilled(points,n,color);
    if (kind==2) list.AddConcavePolyFilled(points,n,color);
    int const nv = list.VtxBuffer.Size-first;
    int const ni = list.IdxBuffer.Size-6;
    unsigned const base = rollover ? 0u : 4u;
    assert(list._VtxWritePtr==list.VtxBuffer.Data+list.VtxBuffer.Size);
    assert(list._IdxWritePtr==list.IdxBuffer.Data+list.IdxBuffer.Size);
    assert(list._VtxCurrentIdx==base+nv);
    assert(list.CmdBuffer.back().VtxOffset==unsigned(first)-base);
    const unsigned state[] = {unsigned(nv),unsigned(ni),list._VtxCurrentIdx,list.CmdBuffer.back().VtxOffset,
                              list.CmdBuffer.back().ElemCount,unsigned(list.CmdBuffer.Size)};
    emit(state,sizeof(state));
    emit(list.VtxBuffer.Data+first,nv*sizeof(ImDrawVert));
    emit(list.IdxBuffer.Data+6,ni*sizeof(ImDrawIdx));
    if (n<(kind ? 3 : 2) || !(color & IM_COL32_A_MASK))
    {
        assert(!nv && !ni);
        return;
    }
    for (int i=6;i<list.IdxBuffer.Size;++i)
        assert(list.IdxBuffer[i]>=base && list.IdxBuffer[i]<base+nv);
#ifdef TEST_STROKE_CORE
    if (kind && !mode) return;
    int const before = allocs;
    Guard<ImVec2> scratch;
    Guard<ImDrawVert> vertices;
    Guard<ImDrawIdx> indices;
    auto* out = vertices.start(nv);
    ImVec2 const uv = list._Data->TexUvWhitePixel;
    int skip = 0, temp = n;
    if (kind)
    {
        skip = 3*(n-2);
        AndroidImFillFringe(points,n,color,fringe,uv,scratch.start(temp),out,indices.start(ni-skip),base);
    }
    else
    {
        bool const thick = width>fringe;
        bool const textured = mode && nv==2*n;
        auto* line = textured ? &list._Data->TexUvLines[int(ImMax(1.0f,width))] : nullptr;
        temp = mode ? n*(textured || !thick ? 3:5) : 0;
        auto* work = scratch.start(temp);
        AndroidImStroke(points,n,color,closed,mode ? ImMax(1.0f,width) : width,fringe,uv,line,
                        mode ? work : nullptr,out,indices.start(ni),base,thick);
    }
    scratch.check(temp);
    vertices.check(nv);
    indices.check(ni-skip);
    assert(!memcmp(out,list.VtxBuffer.Data+first,nv*sizeof(ImDrawVert)));
    assert(!memcmp(indices.mem+1,list.IdxBuffer.Data+6+skip,(ni-skip)*sizeof(ImDrawIdx)));
    assert(before==allocs);
#endif
}

int main(int argc,char** argv)
{
    assert(argc==2 && (output=fopen(argv[1],"wb")));
    ImGui::SetAllocatorFunctions(allocate,release);
    {
        ImDrawListSharedData a,b;
        ImVec4 lines[IM_DRAWLIST_TEX_LINES_WIDTH_MAX+1];
        for (int i=0;i<=IM_DRAWLIST_TEX_LINES_WIDTH_MAX;++i)
            lines[i]=ImVec4(i/64.f,0.375f,1.f-i/64.f,0.875f);
        a.TexUvLines=b.TexUvLines=lines;
        a.TexUvWhitePixel=ImVec2(.125f,.625f);
        b.TexUvWhitePixel=ImVec2(.25f,.875f);
        ImDrawList left(&a),right(&b);
        ImVec2 path[]={{1,2},{3,4},{3,4},{1,2},{1.0001f,2},{10,3},{-3,-2},{0,0}};
        ImVec2 convex[]={{0,0},{9,0},{9,8},{3,12},{-1,9}};
        ImVec2 concave[]={{0,0},{9,0},{9,8},{3,2},{-1,9}};
        for (int mode : {0,1,2})
        for (float fringe : {.5f,1.f,1.5f})
        {
            for (int n : {0,1,2,3,5,8})
            for (float width : {0.f,.5f,1.f,1.000005f,1.00002f,1.5f,2.f,31.f,32.f,33.f})
            for (bool closed : {false,true})
                exercise(closed ? left:right,path,n,mode,0,closed,0x81234567,width,fringe);
            for (int kind : {0,1,2})
            {
                auto* points = kind==2 ? concave:convex;
                exercise(left,points,5,mode,kind,true,0,1.f,fringe);
                exercise(right,points,5,mode,kind,true,0xffaabbcc,3.f,fringe,true);
            }
        }
    }
    assert(!live && !ImGui::GetCurrentContext());
    emit(&allocs,sizeof(allocs));
    assert(!fclose(output));
    printf("PASS %d cases, %d allocator calls\n",cases,allocs);
}
