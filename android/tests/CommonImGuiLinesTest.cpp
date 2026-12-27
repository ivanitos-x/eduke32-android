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
    for (auto fmt : {ImTextureFormat_Alpha8,ImTextureFormat_RGBA32})
        for (int flags : {0,int(ImFontAtlasFlags_NoMouseCursors),int(ImFontAtlasFlags_NoBakedLines)})
        {
            ImFontAtlas atlas;
            atlas.Flags=flags;
            atlas.TexDesiredFormat=fmt;
            ImFontAtlasBuildInit(&atlas);
            if (flags & ImFontAtlasFlags_NoBakedLines)
            {
                assert(atlas.Builder->PackIdLinesTexData==ImFontAtlasRectId_Invalid);
                continue;
            }
            ImFontAtlasRect r;
            assert(atlas.GetCustomRect(atlas.Builder->PackIdLinesTexData,&r));
            assert(r.h==IM_DRAWLIST_TEX_LINES_WIDTH_MAX+1);
            for (int y=0;y<r.h;y++)
            {
                emit(atlas.TexData->GetPixelsAt(r.x,r.y+y),r.w*atlas.TexData->BytesPerPixel);
                value(atlas.TexUvLines[y]);
            }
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
