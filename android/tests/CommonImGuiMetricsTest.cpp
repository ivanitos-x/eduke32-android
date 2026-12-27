// Compile this same fixture against the pinned baseline and candidate. Compare binary outputs.
#include "imgui.h"
#include "imgui_internal.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <algorithm>
#include <cmath>
#ifdef NDEBUG
#error Enable assertions
#endif
static FILE* out;
static int live, allocations;
static void* allocate(size_t n,void*) { ++live; ++allocations; return malloc(n); }
static void release(void* p,void*) { if (p) --live; free(p); }
static void emit(const void* p,size_t n) { if (n) assert(fwrite(p,1,n,out)==n); }
template<class T> static void value(const T& x) { emit(&x,sizeof(x)); }

static void check()
{
    alignas(ImGuiStyle) unsigned char bytes[sizeof(ImGuiStyle)];
    for (float width : {-1.f,0.f,3.75f,FLT_MAX})
    {
        memset(bytes,0x5a,sizeof(bytes));
        ImGuiStyle* style=IM_PLACEMENT_NEW(bytes) ImGuiStyle();
        value(bytes);
        style->TabCloseButtonMinWidthSelected=width;
        style->TabCloseButtonMinWidthUnselected=width;
        style->FramePadding=ImVec2(3.75f,-4.25f);
        for (float scale : {1.f,1.25f,0.875f,2.f,0.f})
        {
            style->ScaleAllSizes(scale);
            value(bytes);
        }
        style->~ImGuiStyle();
    }
}
int main(int argc,char** argv)
{
    assert(argc==2 && (out=fopen(argv[1],"wb")));
    ImGui::SetAllocatorFunctions(allocate,release);
    check();
    assert(live==0 && !ImGui::GetCurrentContext());
    value(allocations);
    assert(!fclose(out));
}
