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
    // Only the two verified lit lanterns gain the point-emission binding.
    for (int tile : {638,639,642,643,644})
    {
        auto adjacent = bloodEmission(kStatDecoration,0,tile,true);
        assert(!adjacent.bright && !adjacent.range);
    }
    for (int tile : {640,641})
    {
        auto lit = bloodEmission(kStatDecoration,0,tile,true);
        assert(!lit.bright && lit.range == 1920 && lit.color == (144 | (120 << 8) | (64 << 16)));
        assert(!bloodEmission(kStatDecoration,0,tile,false).range);
        assert(!bloodEmission(kStatDecoration,0,tile,false).bright);
        assert(!bloodEmission(kStatDecoration,416,tile,true).range);
        assert(bloodEmission(kStatDecoration,kDecorationTorch,tile,true).range == 640);
        assert(bloodEmission(kStatDecoration,kDecorationCandle,tile,true).range == 320);
        assert(!bloodEmission(kStatDecoration,kDecorationTorch,tile,false).range);
        assert(!bloodEmission(kStatDecoration,kDecorationCandle,tile,false).range);
        assert(!bloodEmission(kStatTrap,416,tile,true).range);
        assert(!bloodEmission(kStatFX,0,tile,true).bright);
        assert(!bloodTorchSpot(0,tile,0,open).offset);
    }
    auto pole = bloodEmission(kStatDecoration,0,640,true);
    auto chain = bloodEmission(kStatDecoration,0,641,true);
    // At repeat 64 the Build sprite Z spans 256 units per art row.
    int32_t const poleTop=-31488, poleBottom=-12288;
    assert(bloodEmissionLightZ(pole,poleTop,poleBottom,false)==poleTop + 12*256);
    assert(bloodEmissionLightZ(pole,poleTop,poleBottom,true)==poleBottom - 12*256);
    assert(bloodEmissionLightZ(chain,-1024,31744,false)==-1024 + 118*256);
    assert(bloodEmissionLightZ(chain,-1024,31744,true)==31744 - 118*256);
    for (auto lit : {pole,chain})
    {
        assert(bloodEmissionLightZ(lit,INT32_MIN,INT32_MAX,false) > INT32_MIN);
        assert(bloodEmissionLightZ(lit,INT32_MIN,INT32_MAX,false) < INT32_MAX);
        assert(bloodEmissionLightZ(lit,INT32_MIN,INT32_MAX,true) > INT32_MIN);
        assert(bloodEmissionLightZ(lit,INT32_MIN,INT32_MAX,true) < INT32_MAX);
        assert(bloodEmissionLightZ(lit,10,9,false)==10);
        assert(bloodEmissionLightZ(lit,1,1,true)==1);
    }
    // No new positioning rule for any prior point/torch sprite.
    for (int tile : {560,564,580,584,938,2101,3566,3533})
    {
        auto lit = bloodEmission(kStatDecoration,0,tile,true);
        assert(!lit.anchorHeight);
        assert(lit.range == (tile == 938 ? 320 : (tile == 2101 || tile == 3566 || tile == 3533) ? 768 : 640));
        assert(lit.color == (144 | (64 << 8) | (24 << 16)));
        for (bool flipped : {false,true})
            assert(bloodEmissionLightZ(lit,-150,150,flipped)==(lit.atTop?-150:0));
    }

}
