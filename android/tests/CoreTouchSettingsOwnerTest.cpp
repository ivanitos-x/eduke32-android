#include "android_touch_settings.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <thread>
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif
using namespace CoreInput;
namespace fs=std::filesystem;
static bool same(Settings const &a,Settings const &b){return a.pitch==b.pitch&&a.yaw==b.yaw&&a.forward==b.forward&&a.strafe==b.strafe;}
static std::string read(std::string const &p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static void write(std::string const &p,std::string const&s){std::ofstream f(p,std::ios::binary);f<<s;f.close();assert(f);}
int main(int argc,char **argv)
{
    assert(argc==2);std::string const path=argv[1],lock=path+".lock";
    assert(!fs::exists(path)&&!fs::exists(lock));
    TouchSettingsOwner duke,rr,nb,sw,ex;
    Settings const dukeLegacy{5.23f,4.67f,5.12f,6.78f};
    Settings const rrLegacy{3.14f,7.25f,5,5};
    assert(duke.open(path.c_str(),dukeLegacy)==Load::Missing);
    assert(rr.open(path.c_str(),rrLegacy)==Load::Missing);
    assert(!fs::exists(path)&&!fs::exists(lock));
    assert(same(duke.snapshot().axes,dukeLegacy));assert(!duke.snapshot().inverted(false)&&duke.snapshot().inverted(true));
    assert(rr.setStep(static_cast<TouchAxis>(99),0)==TouchEdit::Invalid);
    assert(rr.step(TouchAxis::Pitch,0)==TouchEdit::Invalid);
    assert(rr.setStep(TouchAxis::Pitch,17)==TouchEdit::Invalid);
    assert(rr.setInvert(static_cast<TouchInvert>(2))==TouchEdit::Invalid);
    assert(!fs::exists(path)&&!fs::exists(lock));
    assert(rr.setInvert(TouchInvert::Unset)==TouchEdit::Unchanged&&!fs::exists(path));
    // First explicit edit migrates active title legacy values only if still missing.
    assert(duke.step(TouchAxis::Pitch,1)==TouchEdit::Applied);
    auto s=duke.snapshot();assert(s.axes.pitch==5.5f&&s.axes.yaw==dukeLegacy.yaw&&s.axes.forward==dukeLegacy.forward&&s.axes.strafe==dukeLegacy.strafe);
    assert(rr.setStep(TouchAxis::Yaw,0)==TouchEdit::Applied);
    s=rr.snapshot();assert(s.axes.pitch==5.5f&&s.axes.yaw==1.f&&s.axes.forward==dukeLegacy.forward&&s.axes.strafe==dukeLegacy.strafe);
    auto before=read(path);assert(before.find("touch-invert-v1")==std::string::npos);
    assert(nb.open(path.c_str(),Settings{})==Load::Ready);assert(sw.open(path.c_str(),Settings{9,9,9,9})==Load::Ready);
    assert(same(nb.snapshot().axes,s.axes)&&same(sw.snapshot().axes,s.axes)&&read(path)==before);
    assert(nb.snapshot().inverted(true)&&!sw.snapshot().inverted(false));
    assert(nb.setInvert(TouchInvert::Inverted)==TouchEdit::Applied);
    assert(read(path).find("touch-invert-v1 1")!=std::string::npos);
    Settings old{};assert(loadSettings(path.c_str(),old)==Load::Ready&&same(old,s.axes));
    assert(ex.open(path.c_str(),Settings{})==Load::Ready&&ex.snapshot().inverted(false));
    assert(sw.setStep(TouchAxis::Forward,10)==TouchEdit::Applied&&sw.snapshot().inverted(false));
    assert(sw.setInvert(TouchInvert::Normal)==TouchEdit::Applied&&!sw.snapshot().inverted(true));
    assert(ex.setInvert(TouchInvert::Unset)==TouchEdit::Applied&&ex.snapshot().inverted(true));
    assert(read(path).find("touch-invert-v1")==std::string::npos);
    // All 17 steps, labels, exact off-grid preservation and monotonic boundary behavior.
    for(TouchAxis axis:{TouchAxis::Forward,TouchAxis::Strafe,TouchAxis::Pitch,TouchAxis::Yaw}){
        for(int i=0;i<TouchSliderSteps;++i){auto result=duke.setStep(axis,i);assert(result==TouchEdit::Applied||result==TouchEdit::Unchanged);assert(touchSliderIndex(1.f+i*.5f)==i);}
        assert(duke.step(axis,1)==TouchEdit::Unchanged);
        for(int i=16;i>0;--i)assert(duke.step(axis,-1)==TouchEdit::Applied);
        assert(duke.step(axis,-1)==TouchEdit::Unchanged);
    }
    assert(same(duke.snapshot().axes,Settings{1,1,1,1}));
    // Two independent owners race edits, read latest inside lease; fields never lost.
    for(int i=0;i<12;++i){TouchEdit a=TouchEdit::Invalid,b=TouchEdit::Invalid;
        std::thread t1([&]{a=duke.setStep(TouchAxis::Forward,i+1);});
        std::thread t2([&]{b=rr.setStep(TouchAxis::Strafe,16-i);});t1.join();t2.join();
        assert(a==TouchEdit::Applied&&b==TouchEdit::Applied);assert(ex.open(path.c_str(),Settings{})==Load::Ready);
        auto v=ex.snapshot();assert(v.axes.forward==1.f+.5f*(i+1)&&v.axes.strafe==1.f+.5f*(16-i));
    }
    // Known old and new formats, unknown or malformed files must never be overwritten.
    for(auto const &good:{"1 9 2.125 8.875", "1\n9\t2.125 8.875\n", "1 9 2.125 8.875\ntouch-invert-v1 0\n", "1 9 2.125 8.875\ntouch-invert-v1 1\n"}){
        write(path,good);assert(ex.open(path.c_str(),Settings{})==Load::Ready);assert(same(ex.snapshot().axes,Settings{1,9,2.125f,8.875f}));assert(read(path)==good);
    }
    for(auto const &bad:{"", "5 5 5", "0 5 5 5", "5 9.1 5 5", "5 5 nan 5", "5 5 5 inf", "5 5 5 5 touch-invert-v1 2", "5 5 5 5 touch-invert-v1 1 extra", "5 5 5 5 touch-invert-v2 1", "5 5 5 5 future-fields"}){
        write(path,bad);assert(ex.open(path.c_str(),rrLegacy)==Load::Invalid);assert(same(ex.snapshot().axes,rrLegacy));
        assert(ex.step(TouchAxis::Pitch,1)==TouchEdit::Invalid);assert(read(path)==bad);
    }
    // Storage failure preserves live snapshot and the previously valid file.
    write(path,"5.25 6.25 7.25 8.25\n");assert(ex.open(path.c_str(),Settings{})==Load::Ready);before=read(path);s=ex.snapshot();
#if defined(_WIN32)
    HANDLE denyDelete=CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);assert(denyDelete!=INVALID_HANDLE_VALUE);
    assert(ex.step(TouchAxis::Pitch,1)==TouchEdit::Unavailable);CloseHandle(denyDelete);
    assert(read(path)==before&&same(ex.snapshot().axes,s.axes));
#endif
    assert(fs::remove(lock));assert(fs::create_directory(lock));
    assert(ex.step(TouchAxis::Pitch,1)==TouchEdit::Unavailable);
    assert(read(path)==before&&same(ex.snapshot().axes,s.axes));assert(fs::remove(lock));
    assert(fs::remove(path));assert(ex.step(TouchAxis::Pitch,1)==TouchEdit::Unavailable&&!fs::exists(path));
    Settings invalid{0,10,std::numeric_limits<float>::quiet_NaN(),6.7f};
    assert(ex.open(path.c_str(),invalid)==Load::Missing);assert(same(ex.snapshot().axes,Settings{5,5,5,6.7f}));
    assert(ex.open(nullptr,Settings{})==Load::Missing&&ex.step(TouchAxis::Pitch,1)==TouchEdit::Unavailable);
    assert(fs::remove(lock));
    std::puts("PASS typed owner: 5 independent session loads, 17-step axes, off-grid, explicit migration, old/new inversion, 24 concurrent edits, invalid/failure rollback");
}
