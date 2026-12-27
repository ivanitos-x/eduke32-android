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
    ImDrawListSharedData data;
    data.SetCircleTessellationMaxError(0.30f);
    data.TexUvWhitePixel = ImVec2(0.5f, 0.125f);
    ImDrawList draw(&data);
    const ImVec2 p(2,3), q(22,3), r(22,23), s(2,23);
    auto reset = [&](bool aa) {
        draw._ResetForNewFrame();
        draw.Flags = aa ? ImDrawListFlags_AntiAliasedFill | ImDrawListFlags_AntiAliasedLines : 0;
        draw._FringeScale = 1;
    };
    auto save = [&]() {
        value(allocations); value(live);
        value(draw._Path.Size); value(draw._Path.Capacity);
        emit(draw._Path.Data, draw._Path.Size * sizeof(ImVec2));
        value(draw.VtxBuffer.Size); value(draw.IdxBuffer.Size);
        emit(draw.VtxBuffer.Data, draw.VtxBuffer.Size * sizeof(ImDrawVert));
        emit(draw.IdxBuffer.Data, draw.IdxBuffer.Size * sizeof(ImDrawIdx));
        for (const ImDrawCmd& cmd : draw.CmdBuffer)
        {
            value(cmd.ElemCount); value(cmd.VtxOffset); value(cmd.IdxOffset);
        }
    };
    for (bool aa : {false,true})
    {
        for (ImU32 col : {0x00113322u, 0xff224466u})
        {
            reset(aa);
            draw.AddQuad(p,q,r,s,col,2.f);
            draw.AddQuadFilled(p,q,r,s,col);
            draw.AddTriangle(p,q,r,col,0.75f);
            draw.AddTriangleFilled(p,q,r,col);
            ImGui::RenderCheckMark(&draw,p,col,3);
            ImGui::RenderCheckMark(&draw,s,col,17);
            save();
            for (int n : {-1,0,1,2,3,12,65,IM_DRAWLIST_CIRCLE_AUTO_SEGMENT_MAX+3})
            {
                reset(aa);
                for (float radius : {0.49f,0.5f,0.99f,2.f,67.25f})
                {
                    draw.AddCircle(p,radius,col,n,1.5f);
                    draw.AddCircleFilled(q,radius,col,n);
                }
                draw.AddNgon(r,9,col,n,2);
                draw.AddNgonFilled(r,10,col,n);
                draw.AddEllipse(q,ImVec2(10,17),col,0.3f,n,2);
                draw.AddEllipseFilled(p,ImVec2(16,6),col,-0.1f,n);
                save();
            }
        }
        for (float rounding : {0.f,2.f,9.f,30.f})
        {
            reset(aa);
            for (float x0 : {2.f,3.f,12.f,20.f,22.f})
                for (float x1 : {2.f,4.f,10.f,18.f,22.f})
                    ImGui::RenderRectFilledInRangeH(&draw,ImRect(p,r),0xffaabbcc,x0,x1,rounding);
            save();
        }
        reset(aa);
        draw.PathLineTo(s);
        draw.AddTriangleFilled(p,q,r,0x00112233);
        save();
        draw.AddQuadFilled(p,q,r,s,0xff223344);
        save();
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
