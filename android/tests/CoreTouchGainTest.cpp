#include "android_touch_settings.h"
#include "android_touch_input.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
using namespace CoreInput;
// Baseline AndroidLookAxis arithmetic before the optional relative gain.
class LegacyLookAxis {
    std::atomic<float> stick{0.f};std::atomic<double> relative{0.};std::atomic<bool> resetFilter{false};double filtered=0.0;
public:
    void SetStick(float v){stick.store(AndroidCalibrateLookAxis(std::fmax(-1.f,std::fmin(1.f,v))));}
    void AddRelative(double delta){double previous=relative.load();while(!relative.compare_exchange_weak(previous,previous+delta)){};}
    int Read(float sensitivity,float stickScale){float const target=stick.load();if(target==0.f||resetFilter.exchange(false))filtered=0.0;filtered+=(target*sensitivity/5.f-filtered)*0.45;return static_cast<int>(std::nearbyintf(relative.exchange(0.)*1600.f+filtered*stickScale));}
    void Reset(){relative.store(0.f);stick.store(0.f);resetFilter.store(true);}
};
int main(){
    std::mt19937 rng(337);std::uniform_real_distribution<float>d(-1.f,1.f);
    LegacyLookAxis legacy;AndroidLookAxis modern;
    for(int i=0;i<200000;++i){
        float x=d(rng),y=d(rng);auto a=packMovement(x,y);unpackMovement(a.axes,&x,&y);
        float oldx=x,oldy=y;scaleTouchMovement(x,y,Settings{});
        assert(std::memcmp(&x,&oldx,sizeof x)==0&&std::memcmp(&y,&oldy,sizeof y)==0);
        if(i%7==0){legacy.Reset();modern.Reset();}
        if(i%3==0){legacy.SetStick(x);modern.SetStick(x);}
        if(i%2==0){legacy.AddRelative(y);modern.AddRelative(y);}
        assert(legacy.Read(5.f,AndroidLookAxis::YawScale)==modern.Read(5.f,AndroidLookAxis::YawScale,1.f));
        Settings s{5,5,1.f+float(i%17)*.5f,9.f-float(i%17)*.5f};
        scaleTouchMovement(x,y,s);if(s.strafe!=5.f||s.forward!=5.f)assert(std::sqrt(x*x+y*y)<=1.000001f);
        assert(x*oldx>=0&&y*oldy>=0);
    }
    for(float fraction:{.25f,.5f,1.f}){
        float last=0;int lastLook=0;
        for(int i=0;i<17;++i){float const sens=1.f+.5f*i;float x=fraction,y=0.f;Settings s{5,5,5,sens};scaleTouchMovement(x,y,s);
            assert(x>=last&&y==0);last=x;
            AndroidLookAxis axis;axis.AddRelative(fraction);int look=axis.Read(sens,AndroidLookAxis::YawScale,sens/5.f);
            assert(look>lastLook);lastLook=look;
            reset();CoreInput::look(fraction,-fraction,false);auto f=poll(sens,sens,1.f);assert(f.yaw==-look&&f.pitch==-look);
        }
    }
    puts("PASS 200000 default movement bit-parity and look traces, nondefault radial bound/sign, 51 monotone movement and relative look cases");
}
