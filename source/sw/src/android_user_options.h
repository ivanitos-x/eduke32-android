#pragma once

// Shared player options that also exist in the on-disk savegame struct.
#define SW_SHARED_USER_OPTIONS(X) \
    X(BorderNum) X(Brightness) X(Bobbing) X(Tilting) X(Shadows) X(AutoRun) X(Crosshair) X(AutoAim) \
    X(InterpolateSO) X(Messages) X(Talking) X(Ambient) X(AltReverb) X(FxOn) X(MusicOn) X(Voxels) \
    X(MouseAimingOn) X(MouseInvert) X(Stats) X(Darts) X(WeaponAutoSwitch) X(FOV)

template <typename Settings>
static inline void SW_KeepUserOptions(Settings &loaded, Settings const &previous)
{
#define SW_KEEP(field) loaded.field = previous.field;
    SW_SHARED_USER_OPTIONS(SW_KEEP)
    SW_KEEP(MouseAimingType)
    SW_KEEP(MouseSpeed)
    SW_KEEP(FlipStereo)
#undef SW_KEEP
}
