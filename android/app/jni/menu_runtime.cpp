#include "android_menu_runtime.h"

#include <algorithm>
#include <atomic>

namespace
{
std::atomic<uint64_t> fpsLayout{0};
}

void AndroidSetFpsLayout(float x, float y, float size)
{
    auto fixed = [](float v) { return uint64_t(v * 10000.f + .5f); };
    if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1 && size >= .65f && size <= 1.5f)) return;
    fpsLayout.store(fixed(x) | (fixed(y) << 16) | (fixed(size) << 32), std::memory_order_relaxed);
}

AndroidFpsPosition AndroidGetFpsPosition(int width, int height)
{
    uint64_t const layout = fpsLayout.load(std::memory_order_relaxed);
    if (!layout || height <= 0) return { 20, 13, 65536 };
    int const span = std::max(80, int(240LL * width / height));
    int const x = int((layout & 65535) * span / 10000);
    int const y = int(((layout >> 16) & 65535) * 200 / 10000);
    int const zoom = int((layout >> 32) * 65536 / 10000);
    int const edge = 20 * zoom / 65536;
    return { std::clamp(x, edge, span - edge), std::clamp(y, 12, 188), zoom };
}

namespace
{
using Item = AndroidMenuItem;

template <int N>
const Item *GetItems(const Item (&items)[N], int *count)
{
    *count = N;
    return items;
}
}

const AndroidMenuItem *AndroidMenuItems(AndroidMenuScreen screen, int *count)
{
    switch (screen)
    {
        case AndroidMenuScreen::Main:
        {
            static constexpr Item items[] = {
                Item::NewGame, Item::Load, Item::Options,
                Item::Help, Item::Credits, Item::Quit,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::Pause:
        {
            static constexpr Item items[] = {
                Item::NewGameInProgress, Item::Save, Item::Load,
                Item::Options, Item::Help, Item::EndGame,
                Item::QuitGame,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::Options:
        {
            static constexpr Item items[] = {
                Item::GameSetup, Item::Display, Item::Sound,
                Item::TouchSetup, Item::Cheats,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::GameSetup:
        {
            static constexpr Item items[] = {
                Item::ParentalLock, Item::AutoAim, Item::QuickSwitch,
                Item::CrouchLock, Item::SaveSetup, Item::Interactive, Item::ShowUse,
#if DIAGNOSTICS
                Item::Diagnostics,
#endif
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::Video:
        {
            static constexpr Item items[] = {
                Item::Renderer, Item::TextureFilter, Item::Anisotropy,
                Item::PolymerSetup, Item::YShearing, Item::FrameLimit, Item::FPSCounter, Item::Apply,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::TouchSetup:
        {
            static constexpr Item items[] = {
                Item::Sensitivity, Item::Buttons, Item::Arrange,
            };
            return GetItems(items, count);
        }
        case AndroidMenuScreen::TouchSensitivity:
        {
            static constexpr Item items[] = {
                Item::RunSensitivity, Item::StrafeSensitivity, Item::LookSensitivity,
                Item::TurnSensitivity, Item::Spacer, Item::Invert,
            };
            return GetItems(items, count);
        }
    }

    *count = 0;
    return nullptr;
}

const char *AndroidMenuTextureFilterName(int index)
{
    static constexpr const char *names[AndroidMenuTextureFilterCount] = {
        "Nearest", "Bilinear", "Nearest mipmap", "Bilinear mipmap", "Nearest + mip blend", "Trilinear",
    };
    return names[index];
}

const char *AndroidMenuAnisotropyName(int index)
{
    static constexpr const char *names[AndroidMenuAnisotropyCount] = { "Off", "2x", "4x", "8x", "16x" };
    return names[index];
}

AndroidMenuMetrics AndroidMenuMeasure(int count, int32_t top, int32_t bottom, const void *context, AndroidMenuGetRow getRow)
{
    int32_t spacing = 0;
    if (bottom < 0)
    {
        int32_t height = 0;
        int visible = 0;
        for (int index = 0; index < count; ++index)
        {
            const auto row = getRow(context, index);
            if (!row.visible)
                continue;

            height += row.height;
            ++visible;
        }
        spacing = (-bottom - top - height) / std::max(visible - 1, 1);
    }

    int32_t position = 0;
    int32_t height = 0;
    for (int index = 0; index < count; ++index)
    {
        const auto row = getRow(context, index);
        if (!row.visible)
            continue;

        height = position + row.height;
        position = height + (spacing ? std::min(spacing, row.margin) : row.margin);
    }
    return { height, spacing };
}

int AndroidMenuMove(int count, int current, AndroidMenuMovement movement, const void *context, AndroidMenuIsRowActive isActive)
{
    if (count <= 0)
        return -1;

    const bool backward = movement == AndroidMenuMovement::Last || movement == AndroidMenuMovement::Previous;
    const int step = backward ? -1 : 1;
    if (movement == AndroidMenuMovement::First)
        current = -1;
    else if (movement == AndroidMenuMovement::Last)
        current = count;
    else if (current < 0 || current >= count)
        current = backward ? count : -1;

    for (int checked = 0; checked < count; ++checked)
    {
        current += step;
        if (current < 0)
            current = count - 1;
        else if (current >= count)
            current = 0;

        if (isActive(context, current))
            return current;
    }
    return -1;
}

int32_t AndroidMenuScrollToRow(int32_t scroll, int32_t top, int32_t bottom, int32_t rowTop, int32_t rowBottom)
{
    if (rowBottom - scroll > bottom)
        return rowBottom - bottom;
    if (rowTop - scroll < top)
        return rowTop - top;
    return scroll;
}
