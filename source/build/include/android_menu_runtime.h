#pragma once

#include <cstdint>

enum class AndroidMenuScreen : uint8_t { Main, Pause, Options, GameSetup, TouchSetup, TouchSensitivity, Video };

enum class AndroidMenuItem : uint8_t
{
    NewGame, Load, Options, Help, Credits, Quit,
    NewGameInProgress, Save, EndGame, QuitGame,
    GameSetup, Display, Sound, TouchSetup,
    ParentalLock, AutoAim, QuickSwitch, CrouchLock, SaveSetup, Cheats,
    Sensitivity, Buttons, Arrange,
    RunSensitivity, StrafeSensitivity, LookSensitivity, TurnSensitivity, Spacer, Invert,
    Renderer, FrameLimit, Apply, TextureFilter, Anisotropy, PolymerSetup, FPSCounter, YShearing, Diagnostics, Interactive, ShowUse,
};

inline constexpr int AndroidMenuTextureFilterCount = 6;
inline constexpr int AndroidMenuAnisotropyCount = 5;

enum class AndroidMenuMovement : uint8_t { First, Last, Previous, Next };

struct AndroidMenuRowMetrics
{
    int32_t height, margin;
    bool visible;
};

struct AndroidMenuMetrics
{
    int32_t height, spacing;
};

using AndroidMenuGetRow = AndroidMenuRowMetrics (*)(const void *, int);
using AndroidMenuIsRowActive = bool (*)(const void *, int);

// RS_AUTO | RS_ALIGN_L coordinates, relative to the physical left edge.
struct AndroidFpsPosition { int x, y, zoom; };

extern "C"
{
void AndroidSetFpsLayout(float x, float y, float size);
AndroidFpsPosition AndroidGetFpsPosition(int width, int height);
const AndroidMenuItem *AndroidMenuItems(AndroidMenuScreen screen, int *count);
AndroidMenuMetrics AndroidMenuMeasure(int count, int32_t top, int32_t bottom, const void *context, AndroidMenuGetRow getRow);
int AndroidMenuMove(int count, int current, AndroidMenuMovement movement, const void *context, AndroidMenuIsRowActive isActive);
int32_t AndroidMenuScrollToRow(int32_t scroll, int32_t top, int32_t bottom, int32_t rowTop, int32_t rowBottom);
int AndroidMenuFrameRates(int *rates, int capacity);
const char *AndroidMenuTextureFilterName(int index);
const char *AndroidMenuAnisotropyName(int index);
int AndroidMenuCurrentRefreshRate();
void AndroidMenuSelectFrameRate(int rate);
void AndroidMenuSelectRenderer(int current, int mode);
int AndroidMenuTakeRenderer();
void AndroidMenuReportRenderer(int mode);
}
