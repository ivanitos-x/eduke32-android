#include "android_core_input.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>

using namespace CoreInput;
static bool same(Settings const &a, Settings const &b)
{
    return a.pitch==b.pitch && a.yaw==b.yaw && a.forward==b.forward && a.strafe==b.strafe;
}
int main(int argc, char **argv)
{
    assert(argc==2);
    char const *path=argv[1];
    auto *file=std::fopen(path,"wb+");assert(file);
    std::mt19937 rng(336);std::uniform_real_distribution<float> val(1.f,9.f);
    for(int i=0;i<50000;++i)
    {
        Settings s{val(rng),val(rng),val(rng),val(rng)};
        // Every historical half-step and off-grid valid setting must be preserved.
        if(i<17) s={1.f+i*.5f,9.f-i*.5f,1.f+i*.5f,9.f-i*.5f};
        for(SettingsText format:{SettingsText::Exact,SettingsText::OneDecimal})
        {
            char expected[128],actual[128]={};
            char const *oldPattern=format==SettingsText::Exact?"%.9g %.9g %.9g %.9g\n":"%.1f %.1f %.1f %.1f\n";
            int const n=std::snprintf(expected,sizeof(expected),oldPattern,s.pitch,s.yaw,s.forward,s.strafe);
            assert(n>0&&n<int(sizeof(expected)));assert(std::fseek(file,0,SEEK_SET)==0);
            assert(writeSettings(file,s,format));assert(std::ftell(file)==n);assert(std::fflush(file)==0);
            assert(std::fseek(file,0,SEEK_SET)==0);
            assert(std::fread(actual,1,n,file)==size_t(n));assert(std::strcmp(expected,actual)==0);
        }
    }
    assert(std::fclose(file)==0);
    auto write=[&](char const *text){auto *f=std::fopen(path,"w");assert(f);assert(std::fputs(text,f)>=0);assert(std::fclose(f)==0);};
    Settings const original{2,3,4,5};Settings actual=original;
    for(char const *text:{"", "5 5 5", "0.5 5 5 5", "5 10 5 5", "5 5 nan 5", "5 5 5 inf", "x y z a"})
    {write(text);assert(loadSettings(path,actual)==Load::Invalid);assert(same(actual,original));}
    for(char const *text:{"1 9 2.125 8.875", "1\n9\t2.125 8.875\n", "1 9 2.125 8.875 future-fields"})
    {write(text);assert(loadSettings(path,actual)==Load::Ready);assert(same(actual,Settings{1,9,2.125f,8.875f}));}
    assert(std::remove(path)==0);actual=original;
    assert(loadSettings(path,actual)==Load::Missing&&same(actual,original));
    assert(loadSettings(nullptr,actual)==Load::Missing&&same(actual,original));
    assert(!writeSettings(nullptr,original,SettingsText::Exact));
    // Round-trip the exact canonical writer through the unchanged shared parser.
    Settings s{2.1234567f,8.654321f,4.4999995f,6.512345f};file=std::fopen(path,"w");assert(file);
    assert(writeSettings(file,s,SettingsText::Exact)&&std::fclose(file)==0);
    assert(loadSettings(path,actual)==Load::Ready&&same(actual,s));assert(std::remove(path)==0);
    std::puts("PASS 100000 byte-exact legacy text writes; unchanged reader missing/invalid/trailing-field behavior; exact off-grid float round-trip");
}
