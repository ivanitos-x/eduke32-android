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

#include <limits>
template<class T> static void arithmetic(ImGuiDataType type)
{
    using Lim=std::numeric_limits<T>;
    const T lo=T(1), hi=T(5);
    T values[]={Lim::lowest(),T(-1),T(0),T(1),T(2),T(5),Lim::max(),Lim::infinity(),Lim::denorm_min(),Lim::quiet_NaN()};
    for (T a : values)
    {
        for (int mask=0;mask<4;mask++)
        {
            T v=a;
            value(ImGui::DataTypeClamp(type,&v,mask&1 ? &lo : nullptr,mask&2 ? &hi : nullptr)); value(v);
        }
        for (T b : values)
        {
            value(ImGui::DataTypeCompare(type,&a,&b));
            for (int op : {'+','-'})
            {
                T v=a, w=b;
                ImGui::DataTypeApplyOp(type,op,&v,&v,&b); value(v);
                ImGui::DataTypeApplyOp(type,op,&w,&a,&w); value(w);
            }
        }
    }
}
static void check()
{
    arithmetic<ImS8>(ImGuiDataType_S8);
    arithmetic<ImU8>(ImGuiDataType_U8);
    arithmetic<ImS16>(ImGuiDataType_S16);
    arithmetic<ImU16>(ImGuiDataType_U16);
    arithmetic<ImS32>(ImGuiDataType_S32);
    arithmetic<ImU32>(ImGuiDataType_U32);
    arithmetic<ImS64>(ImGuiDataType_S64);
    arithmetic<ImU64>(ImGuiDataType_U64);
    arithmetic<float>(ImGuiDataType_Float);
    arithmetic<double>(ImGuiDataType_Double);
    for (const char* fmt : {"","plain","%%","%% %03d ms","FPS %.2f","%","%I64d","%07I64u","%lld","%zu","%#08x","%+3.7f","%g","%.0G","%e","%.100f","%'_$08d","%hd units","%08.2f%%","%.+4f"})
    {
        const char* start=ImParseFormatFindStart(fmt);
        value(start-fmt); value(ImParseFormatFindEnd(start)-fmt);
        value(ImParseFormatPrecision(fmt,6));
        char buf[80]; memset(buf,0x5a,sizeof(buf));
        ImParseFormatSanitizeForPrinting(start,buf+1,78); value(buf);
        assert(ImParseFormatSanitizeForScanning(start,buf+1,78)==buf+1); value(buf);
        assert(buf[0]==0x5a && buf[79]==0x5a);
        for (size_t n : {1,2,4,64})
        {
            memset(buf,0x5a,sizeof(buf));
            auto trimmed=ImParseFormatTrimDecorations(fmt,buf+1,n);
            // Empty format returns a separate string literal. Never subtract unrelated pointers.
            if (*start!='%') assert(*trimmed==0);
            else assert(trimmed==buf+1 || trimmed==start);
            value(*start!='%' ? -2 : trimmed==buf+1 ? -1 : int(start-fmt));
            value(buf);
            assert(buf[0]==0x5a && buf[n+1]==0x5a);
        }
    }
    for (const char* text : {"","   ","12","-129","99999","bad","  +3.5"})
    {
        ImS8 small=5, fallback=-8;
        value(ImGui::DataTypeApplyFromText(text,ImGuiDataType_S8,&small,"%03d",&fallback)); value(small);
        float number=1.25f;
        value(ImGui::DataTypeApplyFromText(text,ImGuiDataType_Float,&number,"%.2f",nullptr)); value(number);
        char buf[64]={};
        value(ImGui::DataTypeFormatString(buf,64,ImGuiDataType_Float,&number,"speed %.2f")); value(buf);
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
