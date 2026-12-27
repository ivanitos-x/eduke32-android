// Link with imgui.cpp and imgui_draw.cpp, once from the baseline and once with
// EDUKE_IMGUI_GEOMETRY and core_imgui_geometry.cpp. Compare output files exactly.
// Use identical compiler options, assertions enabled, and section garbage collection.
#include "imgui.h"
#include "imgui_internal.h"
#ifdef EDUKE_IMGUI_GEOMETRY
#include "../../source/imgui/src/imgui_geometry.h"
#endif
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cstdint>
#ifdef NDEBUG
#error Tests require assertions
#endif

static FILE* output;
static int live, calls;
static void* alloc(size_t n, void*) { ++calls; ++live; return malloc(n); }
static void release(void* p, void*) { if (p) --live; free(p); }
static void emit(const void* data, size_t size)
{
    if (size)
        assert(fwrite(data, 1, size, output) == size);
}
static void record(const ImDrawList& list)
{
    unsigned state[] = {unsigned(list.VtxBuffer.Size), unsigned(list.IdxBuffer.Size),
                        list._VtxCurrentIdx, list.CmdBuffer.back().ElemCount, list.CmdBuffer.back().VtxOffset};
    emit(state, sizeof(state));
    emit(list.VtxBuffer.Data, list.VtxBuffer.size_in_bytes());
    emit(list.IdxBuffer.Data, list.IdxBuffer.size_in_bytes());
}

static void exercise(ImDrawList& l, const ImVec2* p, int n, bool aa, ImU32 color)
{
    l._ResetForNewFrame();
    l.Flags = aa ? ImDrawListFlags_AntiAliasedFill : ImDrawListFlags_None;
    l.AddRectFilled(ImVec2(-10,-8), ImVec2(-6,-4), 0x97653210);
    l.AddConcavePolyFilled(p, n, color);
    record(l);
    int const end = l.VtxBuffer.Size;
    assert(l._IdxWritePtr == l.IdxBuffer.Data + l.IdxBuffer.Size);
    assert(l._VtxWritePtr == l.VtxBuffer.Data + end);
    if (n < 3 || !(color & IM_COL32_A_MASK))
    {
        assert(end == 4);
        return;
    }
    assert(end == 4 + n * (aa ? 2 : 1));
    assert(l.IdxBuffer.Size == 6 + (n-2)*3 + (aa ? n*6 : 0));
    ImDrawVert first = l.VtxBuffer[3], last = l.VtxBuffer.back();
    int const before = calls;
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(&l,4,end-1,ImVec2(-5,3),ImVec2(7,-6),0x008012ff,0xff27da09);
    record(l);
    for(int k=4;k<end;++k)
        assert((l.VtxBuffer[k].col & IM_COL32_A_MASK) == (aa && (k&1) ? 0u : (color & IM_COL32_A_MASK)));
    for(int mask=0;mask<8;++mask)
    {
        ImGui::ShadeVertsLinearUV(&l,4,end-1,ImVec2(3,-2),ImVec2(mask&1 ? 3:-4,mask&2 ? -2:7),ImVec2(1,0),ImVec2(0,1),!!(mask&4));
        record(l);
    }
    ImGui::ShadeVertsTransformPos(&l,4,end-1,ImVec2(2,3),0.6f,-0.8f,ImVec2(-4,6));
    ImGui::ShadeVertsTransformPos(&l,4,4,ImVec2(),0,1,ImVec2());
    assert(!memcmp(&first,&l.VtxBuffer[3],sizeof(first)) && !memcmp(&last,&l.VtxBuffer.back(),sizeof(last)));
    record(l);
    for(int k=0;k<n;++k)
    {
        bool hit = ImTriangleContainsPoint(p[0],p[1],p[2],p[k]);
        emit(&hit,sizeof(hit));
    }
#ifdef EDUKE_IMGUI_GEOMETRY
    alignas(8) unsigned char scratch[64*48+16];
    ImDrawIdx indices[3*64+2];
    assert(n<=64);
    memset(scratch,0xa5,sizeof(scratch));
    memset(indices,0xcc,sizeof(indices));
    auto next = AndroidImTriangulate(p,n,scratch+8,indices+1,4,aa ? 2 : 1);
    assert(next == indices+1+3*(n-2));
    assert(!memcmp(indices+1, l.IdxBuffer.Data+6, 3*(n-2)*sizeof(ImDrawIdx)));
    assert(indices[0]==0xcccc && *next==0xcccc);
    for(int k=0;k<8;++k)
        assert(scratch[k]==0xa5 && scratch[8+ImTriangulator::EstimateScratchBufferSize(n)+k]==0xa5);
    assert(AndroidImTriangulate(nullptr,2,nullptr,indices,0,1)==indices);
#endif
    assert(calls==before);
}

int main(int argc,char** argv)
{
    assert(argc==2 && (output=fopen(argv[1],"wb")));
    ImGui::SetAllocatorFunctions(alloc,release);
    assert(!ImGui::GetCurrentContext());
    {
        ImDrawListSharedData a,b;
        a.TexUvWhitePixel=ImVec2(0.125f,0.375f);
        b.TexUvWhitePixel=ImVec2(0.75f,0.875f);
        ImDrawList left(&a),right(&b);
        for(int mode=0;mode<4;++mode)
        {
            ImVec2 p[64]={{0,0},{8,0},{8,8},{3,2},{0,8}};
            if(mode&1) std::reverse(p,p+5);
            for(int n=0;n<=5;++n) exercise(left,p,n,mode&2,0x7f123456);
            exercise(right,p,5,mode&2,0);
            for(int n=3;n<=64;++n)
            {
                for(int k=0;k<n;++k) p[k]=ImVec2(float(k),float(k*k+(k%2 ? 2:0)));
                if(mode&1) std::reverse(p,p+n);
                exercise(n%2 ? left:right,p,n,mode&2,0xfedcba98);
            }
            ImVec2 repeated[]={{0,0},{2,0},{2,0},{3,0},{5,0}};
            exercise(left,repeated,5,mode&2,0xffffffff);
        }
    }
    assert(!live && !ImGui::GetCurrentContext());
    emit(&calls,sizeof(calls));
    assert(!fclose(output));
}
