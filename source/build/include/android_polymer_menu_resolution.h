#pragma once

// Android Polymer allocates shadow targets at 128 << clamp(detail,0,2).
// Keep the persisted native detail (including desktop-derived 3..6 values)
// untouched on draw. Only an explicit change to another available index edits it.
static inline constexpr int AndroidPolymerShadowResolutionCount = 3;
static inline constexpr int AndroidPolymerShadowResolutionBase = 128;
static inline constexpr int AndroidPolymerShadowResolutionOptions(int maxTextureSize)
{
    int count=1; // Preserve the legacy minimum selectable size on uninitialized GL info.
    while(count<AndroidPolymerShadowResolutionCount
          && (AndroidPolymerShadowResolutionBase<<count)<=maxTextureSize) ++count;
    return count;
}
static inline constexpr int AndroidPolymerShadowResolutionIndex(int detail,int maxTextureSize)
{
    int const last=AndroidPolymerShadowResolutionOptions(maxTextureSize)-1;
    return detail<0?0:detail>last?last:detail;
}
static inline constexpr bool AndroidPolymerShadowResolutionChange(int detail,int maxTextureSize,int requested)
{
    return requested>=0 && requested<AndroidPolymerShadowResolutionOptions(maxTextureSize)
        && requested!=AndroidPolymerShadowResolutionIndex(detail,maxTextureSize);
}
static inline constexpr int AndroidPolymerShadowResolutionPixels(int detail,int maxTextureSize)
{
    return AndroidPolymerShadowResolutionBase<<AndroidPolymerShadowResolutionIndex(detail,maxTextureSize);
}
