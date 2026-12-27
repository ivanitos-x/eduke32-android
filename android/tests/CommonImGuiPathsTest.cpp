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
    ImDrawListSharedData shared;
    shared.SetCircleTessellationMaxError(.30f);
    shared.CurveTessellationTol=1.25f;
    shared.TexUvWhitePixel=ImVec2(.25f,.5f);
    ImDrawList a(&shared), b(&shared);
    ImVec2 p(4,-7), q(47,28), r(16,64), s(-18,14);
    auto snapshot=[](ImDrawList& dl) {
        value(dl._Path.Size); value(dl._Path.Capacity); value(allocations);
        emit(dl._Path.Data,dl._Path.Size*sizeof(ImVec2));
        dl.PathClear();
    };
    for (float radius : {0.f,.49f,.5f,1.f,3.9f,21.f,65.f,256.f})
    {
        for (int mask=0;mask<=16;mask++)
        {
            a.PathLineTo(s);
            a.PathRect(p,q,radius,mask<<4);
            b.PathRect(q,p,radius,mask<<4);
            snapshot(a); snapshot(b);
        }
        for (int n : {0,1,3,16,65})
        {
            a.PathArcTo(p,radius,-.31f,5.77f,n); snapshot(a);
            a.PathArcTo(q,radius,5.77f,-.31f,n); snapshot(a);
            a.PathEllipticalArcTo(p,ImVec2(radius,8),.4f,-1.f,5.f,n); snapshot(a);
            a._PathArcToFastEx(q,radius,-32,74,n); snapshot(a);
            b._PathArcToFastEx(q,radius,74,-32,n); snapshot(b);
            b.PathArcToFast(r,radius,-4,12); snapshot(b);
            if (n) { b._PathArcToN(p,radius,0.f,1.f,n); snapshot(b); }
        }
    }
    for (float tol : {.001f,.5f,2.f,128.f})
    {
        shared.CurveTessellationTol=tol;
        for (int n : {0,1,4,77,512})
        {
            a.PathLineTo(p); a.PathBezierCubicCurveTo(q,r,s,n);
            b.PathLineTo(s); b.PathBezierQuadraticCurveTo(q,p,n);
            snapshot(a); snapshot(b);
            a.PathLineTo(p); a.PathBezierCubicCurveTo(p,p,p,n); snapshot(a);
        }
    }
    for (int aa=0;aa<=1;aa++)
    {
        a._ResetForNewFrame();
        a.Flags=aa ? ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill : 0;
        a._FringeScale=1;
        a.AddRectFilled(p,q,0xff113355,6.f);
        a.AddRect(p,q,0xff112233,3.f,ImDrawFlags_RoundCornersTop,2.f);
        a.AddBezierCubic(p,q,r,s,0xffccbb55,1.f);
        a.AddBezierQuadratic(p,q,s,0xffddaa33,3.f);
        a.AddCircleFilled(p,19.f,0xff334455);
        a.AddEllipse(q,ImVec2(10,8),0xff334455,.5f,16,1.f);
        value(a.VtxBuffer.Size); value(a.IdxBuffer.Size);
        emit(a.VtxBuffer.Data,a.VtxBuffer.Size*sizeof(ImDrawVert));
        emit(a.IdxBuffer.Data,a.IdxBuffer.Size*sizeof(ImDrawIdx));
        for (const ImDrawCmd& cmd : a.CmdBuffer) value(cmd.ElemCount);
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
