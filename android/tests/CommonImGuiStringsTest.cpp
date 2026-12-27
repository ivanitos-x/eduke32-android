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
    ImWchar w[]={1,0x20ac,0x3042,0};
    value(ImStrlenW(w));
    for (const char* s : {"","   ","a","Aaa"," \taBc\t ","x\nAbC\ny","\x80\xff"})
    {
        const size_t len=strlen(s);
        for (size_t n=0;n<=len;n++)
        {
            auto offset=[&](const char* p){ value(p ? int(p-s) : -1); };
            offset(ImStrchrRange(s,s+n,'a')); offset(ImStreolRange(s,s+n));
            offset(ImStrbol(s+n,s)); offset(ImStrSkipBlank(s+n));
            for (const char* needle : {"A","abc","y","z"})
            {
                value(ImStricmp(s,needle)); value(ImStrnicmp(s,needle,n));
                offset(ImStristr(s,nullptr,needle,nullptr));
                offset(ImStristr(s,s+n,needle,needle+strlen(needle)));
            }
            char dst[32]; memset(dst,0x5a,sizeof(dst));
            ImStrncpy(dst+1,s,n); assert(dst[0]==0x5a && dst[n+1]==0x5a); value(dst);
            strcpy(dst,s); ImStrTrimBlanks(dst); value(dst);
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
