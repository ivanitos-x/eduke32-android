#include "android_light_sort.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <random>
#include <vector>
#include <cstdio>
#pragma pack(push,1)
struct Light {
    uint8_t prefix[31], priority, suffix[236];
};
#pragma pack(pop)

int main()
{
    constexpr size_t Max=1024;
    std::array<Light, Max> lights{};
    std::mt19937 rng(0x5026a);
    std::array<int16_t, Max> ids{};
    for (int k = 0; k < 4096; k++)
    {
        for(size_t i=0;i<Max;i++){
            ids[i]=int16_t(i);
            lights[i].priority = uint8_t(k%4==0 ? 0 : k%4==1 ? 255 : k%4==2 ? (i%6) : rng());
        }
        std::shuffle(ids.begin(), ids.end(), rng);
        size_t n = k==0 ? 0 : k==1 ? 1 : k%8==0 ? Max : rng()%(Max+1);
        // Test repeated IDs and stale order as well as the usual distinct sparse slots.
        if(k%11==0 && n>=2)ids[1]=ids[0];
        auto expected=ids, actual=ids;
        auto original=lights;
        std::sort(expected.begin(), expected.begin()+n, [&](int16_t a,int16_t b) {
            return lights[a].priority != lights[b].priority
                ? lights[a].priority < lights[b].priority : a < b;
        });
        AndroidSortLightIds(actual.data(), n, &lights, sizeof(Light), offsetof(Light,priority));
        assert(actual==expected);
        assert(memcmp(lights.data(),original.data(),sizeof(Light)*Max)==0);
        // Reuse prior ordering after priorities changed.
        for(auto &light:lights)light.priority=255-light.priority;
        std::sort(expected.begin(),expected.begin()+n,[&](int16_t a,int16_t b){
            return lights[a].priority!=lights[b].priority?lights[a].priority<lights[b].priority:a<b;
        });
        AndroidSortLightIds(actual.data(),n,&lights,sizeof(Light),offsetof(Light,priority));
        assert(actual==expected);
    }
    puts("8192 old/new exact array comparisons passed.");
}
