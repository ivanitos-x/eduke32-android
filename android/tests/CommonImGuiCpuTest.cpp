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

static void test1()
{
    ImFontAtlas a,b;
    auto* bitmap = a.AddFontDefaultBitmap();
    auto* vector = b.AddFontDefaultVector();
    assert(bitmap && vector && a.Sources.Size==1 && b.Sources.Size==1);
    for (auto* atlas : {&a,&b})
    {
        const auto& f = atlas->Sources[0];
        assert(f.FontData && f.FontDataSize>0 && f.FontDataOwnedByAtlas);
        value(f.FontDataSize); emit(f.FontData,f.FontDataSize); value(f.SizePixels);
    }
    assert(a.Sources[0].FontData != b.Sources[0].FontData);
}

static void test2()
{
    ImFontAtlas a,b;
    int const before=allocations;
    auto const* jp=a.GetGlyphRangesJapanese();
    auto const* cn=b.GetGlyphRangesChineseSimplifiedCommon();
    assert(jp==b.GetGlyphRangesJapanese() && cn==a.GetGlyphRangesChineseSimplifiedCommon());
    for (auto const* p : {cn,jp})
    {
        int n=0;
        while (n<6010 && p[n]) { assert(p[n]<=p[n+1]); n+=2; }
        assert(n==(p==cn ? 5012 : 6008));
        emit(p,(n+1)*sizeof(*p));
    }
    assert(before==allocations);
}

static void test3()
{
    alignas(4) unsigned char source[512], dest[512];
    for(int i=0;i<512;i++) source[i]=(unsigned char)(i*73);
    int const before=allocations;
    for(auto from : {ImTextureFormat_RGBA32,ImTextureFormat_Alpha8})
    for(auto to : {ImTextureFormat_RGBA32,ImTextureFormat_Alpha8})
    for(int width : {0,1,3,7,13})
    for(float gain : {0.f,0.75f,1.f,2.5f})
    {
        memset(dest,0xa5,sizeof(dest));
        ImFontAtlasTextureBlockConvert(source+4,from,64,dest+8,to,68,width,6);
        emit(dest,sizeof(dest));
        ImFontAtlasPostProcessData pp={};
        pp.Pixels=dest+8; pp.Format=to; pp.Pitch=68; pp.Width=width; pp.Height=6;
        ImFontAtlasTextureBlockPostProcessMultiply(&pp,gain);
        for(int i=0;i<512;++i)
            if(i<8 || i>=416 || (i-8)%68>=width*(to==ImTextureFormat_Alpha8 ? 1:4)) assert(dest[i]==0xa5);
        emit(dest,sizeof(dest));
    }
    assert(allocations==before);
}

static void test4()
{
    // Encode a literal-only stb stream from the built-in bitmap font and load it
    // through both public APIs. test1 also exercises real match tokens.
    ImFontAtlas a,b,c;
    assert(a.AddFontDefaultBitmap());
    const int n=a.Sources[0].FontDataSize;
    assert(n>0 && n<=65536);
    auto data=(const unsigned char*)a.Sources[0].FontData;
    ImVector<unsigned char> raw;
    raw.resize((16+3+n+6+3)&~3,0);
    raw[0]=0x57; raw[1]=0xbc;
    for(int i=0;i<4;i++) raw[11-i]=(unsigned char)(n>>(8*i));
    raw[16]=7; raw[17]=(unsigned char)((n-1)>>8); raw[18]=(unsigned char)(n-1);
    memcpy(raw.Data+19,data,n);
    unsigned x=1,y=0;
    for(int i=0;i<n;i++) { x=(x+data[i])%65521; y=(y+x)%65521; }
    raw[n+19]=5; raw[n+20]=250;
    for(int i=0;i<4;i++) raw[n+24-i]=(unsigned char)(((y<<16)|x)>>(8*i));
    ImVector<char> encoded;
    for(int i=0;i<raw.Size;i+=4)
    {
        unsigned word=0;
        for(int k=3;k>=0;k--) word=(word<<8)|raw[i+k];
        for(int k=0;k<5;k++) { int v=35+word%85; encoded.push_back(char(v>=92 ? v+1:v)); word/=85; }
    }
    encoded.push_back(0);
    assert(b.AddFontFromMemoryCompressedTTF(raw.Data,raw.Size,13.f));
    assert(c.AddFontFromMemoryCompressedBase85TTF(encoded.Data,13.f));
    for(auto* atlas : {&b,&c})
    {
        assert(atlas->Sources[0].FontDataSize==n && !memcmp(data,atlas->Sources[0].FontData,n));
        value(n);
    }
}

static void test5()
{
    for (unsigned cp : {0u, 1u, 127u, 128u, 2047u, 2048u, 0xd800u, 0xffffu, 65536u, 0x10ffffu, 0x110000u})
    {
        char s[8] = {};
        value(ImTextCharToUtf8(s,cp)); value(s);
    }
    for (int k=0;k<=256;k++)
    {
        char s[16] = "a\n\xe2\x82\xac\xf0\x9f\x99\x82\n";
        if (k<256) s[2]=(char)k;
        for (int n=0;n<=10;n++)
        {
            const char* end=s+n;
            value(ImTextCountCharsFromUtf8(s,end)); value(ImTextCountLines(s,end));
            value(ImTextFindPreviousUtf8Codepoint(s,end)-s);
            value(ImTextFindValidUtf8CodepointEnd(s,s+10,end)-s);
            if (n>2)
            {
                unsigned cp=0;
                value(ImTextCharFromUtf8(&cp,s+2,end)); value(cp);
                value(ImTextCountUtf8BytesFromChar(s+2,end));
            }
            ImWchar wide[16]={}; char outbuf[24]={}; const char* rest=nullptr;
            int count=ImTextStrFromUtf8(wide+1,n+1,s,end,&rest);
            assert(rest>=s && rest<=end && !wide[0] && !wide[n+2]);
            value(count); value(rest-s); value(wide);
            value(ImTextCountUtf8BytesFromStr(wide+1,nullptr));
            value(ImTextStrToUtf8(outbuf+1,n+1,wide+1,nullptr)); value(outbuf);
            assert(!outbuf[0] && !outbuf[n+2]);
        }
    }
}

static void test6()
{
    unsigned char bin[256];
    for (int i=0;i<256;i++) bin[i]=(unsigned char)i;
    for (ImGuiID seed : {0u,1u,0xffffffffu,0x11335577u})
    {
        for (int n=0;n<=256;n++) value(ImHashData(bin,n,seed));
        for (const char* label : {"","#","##","###","###id","a###b###c","abc##hidden","####","a###b\0##"})
        {
            for (size_t n=0;n<=strlen(label);n++) value(ImHashStr(label,n,seed));
            value(ImHashSkipUncontributingPrefix(label)-label);
        }
        value(ImHashStr("a###b\0##",8,seed));
        assert(ImHashStr("show###id",0,seed)==ImHashStr("###id",0,seed));
    }
}

static void test7()
{
    const ImVec2 a(-2,0), b(12,3), c(4,7), d(3,-4);
    for (int i=-32;i<=64;i++)
    {
        ImVec2 p(i*0.25f,(i*i%23)-4.f);
        value(ImLineClosestPoint(a,b,p)); value(ImLineClosestPoint(c,c,p));
        for (int n : {1,2,7,31}) value(ImBezierCubicClosestPoint(a,b,c,d,p,n));
        for (float tol : {0.01f,0.5f,2.f}) value(ImBezierCubicClosestPointCasteljau(a,b,c,d,p,tol));
        for (bool reverse : {true,false})
        {
            ImVec2 u=reverse?b:a, v=reverse?a:b;
            float x,y,z;
            ImTriangleBarycentricCoords(u,v,c,p,x,y,z);
            value(x); value(y); value(z);
            value(ImTriangleClosestPoint(u,v,c,p));
        }
    }
}

static void test8()
{
    for (ImTextureFormat fmt : {ImTextureFormat_Alpha8, ImTextureFormat_RGBA32})
        for (int hide=0;hide<2;hide++)
        {
            ImFontAtlas atlas;
            if (hide) atlas.Flags |= ImFontAtlasFlags_NoMouseCursors;
            atlas.TexDesiredFormat=fmt;
            ImFontAtlasBuildInit(&atlas);
            ImTextureData* tex=atlas.TexData;
            assert(tex && tex->Format==fmt);
            ImFontAtlasRect r;
            assert(atlas.GetCustomRect(atlas.Builder->PackIdMouseCursors,&r));
            value(r.w); value(r.h);
            for (int i=0;i<r.h;i++) emit(tex->GetPixelsAt(r.x,r.y+i),r.w*tex->BytesPerPixel);
            for (char marker : {'X','.','?'})
            {
                memset(tex->Pixels,0xa5,tex->GetSizeInBytes());
                ImFontAtlasBuildRenderBitmapFromString(&atlas,2,1,5,3,"X..XXX.?.XX.X.X",marker);
                for (int i=0;i<5;i++) emit(tex->GetPixelsAt(0,i),9*tex->BytesPerPixel);
            }
        }
}

static void test9()
{
    ImDrawListSharedData shared;
    shared.SetCircleTessellationMaxError(0.30f);
    ImDrawList list(&shared);
    const ImVec2 center(8.5f, -5.25f);
    auto check=[&](){
        value(list._Path.Size); value(list._Path.Capacity);
        emit(list._Path.Data,list._Path.Size*sizeof(ImVec2));
        list.PathClear();
    };
    for (float r : {0.25f,0.5f,2.f,17.4f,1024.f})
    {
        for (int i : {-55,0,4,27,48,73})
            for (int step : {0,1,2,7,12,19})
            {
                list.PathLineTo(center);
                list._PathArcToFastEx(center,r,i,4,step); check();
                list.PathArcToFast(center,r,i,0); check();
            }
        for (int n : {0,1,7,33})
        {
            list.PathArcTo(center,r,-0.7f,4.8f,n); check();
            list.PathArcTo(center,r,5.5f,-1.f,n); check();
            list.PathEllipticalArcTo(center,ImVec2(r,4),0.66f,5.f,-1.f,n); check();
        }
    }
}

static void test10()
{
    for (unsigned i=0;i<4096;i++)
    {
        const ImU32 a=i*2654435761u, b=~a;
        value(ImAlphaBlendColors(a,b));
        ImVec4 rgba=ImGui::ColorConvertU32ToFloat4(a);
        value(rgba); assert(ImGui::ColorConvertFloat4ToU32(rgba)==a);
        value(ImGui::ColorConvertFloat4ToU32(ImVec4(rgba.x*2-0.5f,rgba.y,rgba.z,rgba.w)));
        float h,s,v,r,g,blue;
        ImGui::ColorConvertRGBtoHSV(rgba.x,rgba.y,rgba.z,h,s,v);
        value(h); value(s); value(v);
        ImGui::ColorConvertHSVtoRGB(h+(i%3),s,v,r,g,blue);
        value(r); value(g); value(blue);
    }
}

// CASES
int main(int argc,char** argv)
{
    assert(argc==2 && (out=fopen(argv[1],"wb")));
    ImGui::SetAllocatorFunctions(allocate,release);
    test1();
    test2();
    test3();
    test4();
    test5();
    test6();
    test7();
    test8();
    test9();
    test10();
    // RUN
    assert(live==0 && !ImGui::GetCurrentContext());
    value(allocations);
    assert(!fclose(out));
}
