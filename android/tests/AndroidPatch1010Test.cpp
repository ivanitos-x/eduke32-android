#include <cassert>
#include <initializer_list>
enum { kStatDecoration, kStatFX, kStatExplosion, kStatProjectile, kStatTrap,
       kDecorationTorch=30, kDecorationCandle=32 };
#include "../app/jni/nblood_emission.h"
int main()
{
    for (int tile : {560,564,580,584,938,2101,3566,3533})
    {
        auto lit = bloodEmission(kStatDecoration,0,tile,true);
        assert(lit.bright && lit.range && lit.color);
        assert(!bloodEmission(kStatDecoration,0,tile,false).bright);
        assert(!bloodEmission(kStatDecoration,1,tile,true).range);
        assert(!bloodEmission(kStatTrap,0,tile,true).range);
    }
    for (int type : {kDecorationTorch,kDecorationCandle})
    {
        assert(bloodEmission(kStatDecoration,type,570,true).range);
        assert(!bloodEmission(kStatDecoration,type,570,false).range);
    }
    for (int tile : {601,1701})
    {
        auto glow = bloodEmission(kStatDecoration,0,tile,true);
        assert(glow.bright && !glow.range);
    }
    assert(!bloodEmission(kStatDecoration,0,561,true).range);
    assert(bloodEmission(kStatFX,0,2262,true).bright);
    assert(!bloodEmission(kStatFX,0,2262,true).range);
    assert(!bloodEmission(kStatProjectile,0,2424,true).range);
    constexpr auto open = [](int, int) { return true; };
    constexpr auto clear = bloodTorchSpot(kDecorationTorch, 570, 1792, open);
    static_assert(clear.range == 7000 && clear.offset == 256 && clear.angle == 1792);
    constexpr auto side = bloodTorchSpot(0, 564, 1792, [](int a, int d) { return a == 0 && d <= 128; });
    static_assert(side.range == 5000 && side.offset == 128 && side.angle == 0);
    static_assert(bloodTorchSpot(0, 560, 0, [](int, int d) { return d <= 64; }).range == 4000);
    static_assert(!bloodTorchSpot(0, 564, 0, [](int, int) { return false; }).offset);
    static_assert(!bloodTorchSpot(kDecorationCandle, 570, 0, open).offset);
    static_assert(!bloodTorchSpot(0, 938, 0, open).offset);
}
