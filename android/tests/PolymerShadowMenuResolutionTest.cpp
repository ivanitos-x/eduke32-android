#include "android_polymer_menu_resolution.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstdint>
#include <cstdio>

int main()
{
    uint64_t traces=0;
    auto verify=[](int maximum,int stored,uint64_t &traces)
    {
        int const count=maximum>=512?3:maximum>=256?2:1;
        // Exact current Android renderer clamp, restricted to selectable GPU cap.
        int const renderer=std::clamp(stored,0,2);
        int const expected=std::min(renderer,count-1);
        assert(AndroidPolymerShadowResolutionOptions(maximum)==count);
        assert(AndroidPolymerShadowResolutionIndex(stored,maximum)==expected);
        assert(AndroidPolymerShadowResolutionPixels(stored,maximum)==(128<<expected));
        int native=stored;
        // Drawing/opening/reading has no storage mutation.
        (void)AndroidPolymerShadowResolutionIndex(native,maximum);
        assert(native==stored);
        for(int requested=-1;requested<=4;++requested)
        {
            native=stored;
            bool const changed=requested>=0&&requested<count&&requested!=expected;
            assert(AndroidPolymerShadowResolutionChange(native,maximum,requested)==changed);
            if(AndroidPolymerShadowResolutionChange(native,maximum,requested))native=requested;
            assert(native==(changed?requested:stored));
            ++traces;
        }
        // SW +/- and Blood native cycle both wrap inside visible options.
        for(int direction:{-1,1})
        {
            native=stored;
            int const selected=(expected+count+direction)%count;
            if(AndroidPolymerShadowResolutionChange(native,maximum,selected))native=selected;
            assert(native==(selected==expected?stored:selected));
            assert(AndroidPolymerShadowResolutionIndex(native,maximum)==selected);
            ++traces;
        }
    };
    for(int max=-1;max<=16384;++max)
    {
        for(int stored=-4;stored<=8;++stored)verify(max,stored,traces);
        verify(max,INT_MIN,traces);
        verify(max,INT_MAX,traces);
    }
    for(int stored:{INT_MIN,-1,0,1,2,4,6,INT_MAX})
    {
        verify(INT_MIN,stored,traces);
        verify(INT_MAX,stored,traces);
    }
    std::printf("%llu menu resolution traces PASS, old values preserved until changed\n",(unsigned long long)traces);
}
