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
    const ImRect viewport(-8.5f, 2.25f, 119.5f, 82.25f);
    for (ImGuiPopupPositionPolicy policy : {ImGuiPopupPositionPolicy_Default, ImGuiPopupPositionPolicy_Tooltip, ImGuiPopupPositionPolicy_ComboBox})
        for (int previous=ImGuiDir_None; previous<ImGuiDir_COUNT; ++previous)
            for (float x : {-12.f,-8.5f,0.f,55.5f,111.5f,119.5f})
                for (float y : {2.25f,39.f,74.25f,82.25f})
                    for (ImVec2 size : {ImVec2(0,0),ImVec2(8,8),ImVec2(43.5f,17.25f),ImVec2(128,80),ImVec2(129,40),ImVec2(60,100),ImVec2(200,150)})
                    {
                        const ImVec2 ref(x,y);
                        const ImRect avoid(x,y,x+8,y+8);
                        ImGuiDir dir=static_cast<ImGuiDir>(previous);
                        for (int call=0;call<2;++call)
                        {
                            ImVec2 pos=ImGui::FindBestWindowPosForPopupEx(ref,size,&dir,viewport,avoid,policy);
                            assert(dir>=ImGuiDir_None && dir<ImGuiDir_COUNT);
                            value(pos); value(dir);
                        }
                    }

    const float sets[][6]={
        {8,8,8,8,8,8}, {-1,-1,-1,-1,-1,-1}, {3,8,-1,6,11,-1},
        {7.5f,7.75f,7.25f,7.5f,7.125f,7.875f},
        {20,2.5f,6.25f,6.25f,14.5f,9.75f}, {20,19.25f,7.5f,4,1,-1}
    };
    for (const auto& widths : sets)
        for (int count : {0,1,2,3,6})
            for (float excess : {0.f,0.0005f,0.001f,0.125f,1.f,3.5f,11.875f,400.f})
                for (float min_width : {1.f,2.5f,8.f})
                {
                    ImGuiShrinkWidthItem a[8];
                    memset(a,0x5a,sizeof(a));
                    for (int i=0;i<count;i++)
                        a[i+1]={5-i,widths[i],widths[i]};
                    const auto guard=a[0];
                    ImGui::ShrinkWidths(a+1,count,excess,min_width);
                    assert(!memcmp(&guard,a,sizeof(guard)) && !memcmp(&guard,a+count+1,sizeof(guard)));
                    for (int i=1;i<=count;i++)
                    {
                        value(a[i].Index); value(a[i].Width); value(a[i].InitialWidth);
                    }
                }
    assert(allocations==0);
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
