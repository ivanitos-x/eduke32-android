#include "polymer_sector_planes.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using polymer_sector_planes::coincident;
static_assert(!coincident(35840,35840,98,16,-3072,0), "Wanton Airplane wedge");
static_assert(coincident(1,1,0,0,234,-345), "inactive slope values ignored");
static_assert(coincident(1,1,2,0,0,345), "effective zero slope");
static_assert(coincident(1,1,2,2,1024,1024), "parallel coincident slopes");
static_assert(!coincident(1,1,2,2,1024,-1024), "distinct slopes");
static_assert(!coincident(1,2,2,2,-32768,-32768), "unequal base");

int main()
{
    int16_t const slopes[] = {-32768,-3072,-1,0,1,3072,32767};
    int cases=0;
    for (int a : {0,2,16,98})
    for (int b : {0,2,16,98})
    for (int16_t c : slopes)
    for (int16_t f : slopes)
    for (int32_t z : {-32768,35840,2147483647})
    for (int32_t h : {-32768,35840,2147483647})
    {
        const bool expected = z==h && ((a&2)?c:0)==((b&2)?f:0);
        assert(coincident(z,h,uint16_t(a),uint16_t(b),c,f)==expected);
        if (z!=h) assert(!coincident(z,h,uint16_t(a),uint16_t(b),c,f));
        cases++;
    }
    assert(!coincident(17408,35840,16,16,0,0));
    assert(coincident(35840,35840,16,16,0,0));
    assert(!coincident(17408,35840,16,16,0,0));
    std::printf("%d plane cases plus flat close/open and Wanton wedge\n", cases);
}
