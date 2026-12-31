#include "android_mv_pan.h"
extern "C" void AndroidMvBuildPanTable(void *table)
{
    auto *bytes = static_cast<unsigned char *>(table);
    auto set = [bytes](int angle,int distance,int left,int right) {
        auto *p=bytes + (angle * 128 + distance) * 2;
        p[0]=static_cast<unsigned char>(left);
        p[1]=static_cast<unsigned char>(right);
    };
    constexpr int HalfAngle=64, QuarterAngle=32, MaxVolume=127;
    // Preserve original loop write order, including overwritten shared edges.
    for(int distance=0;distance<=MaxVolume;++distance)
    {
        const int level=(255*(MaxVolume-distance))/MaxVolume;
        for(int angle=0;angle<=QuarterAngle;++angle)
        {
            const int ramp=level-(level*angle)/QuarterAngle;
            set(angle,distance,ramp,level);
            set(HalfAngle-angle,distance,ramp,level);
            set(HalfAngle+angle,distance,level,ramp);
            set(127-angle,distance,level,ramp);
        }
    }
}
