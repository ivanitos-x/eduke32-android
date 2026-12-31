// Native Blood widgets; owner, semantic axis order, steps, and persistence are shared.
#include "../../../source/build/include/android_touch_settings.h"

__attribute__((visibility("hidden"))) int NBloodTouchGetStep(int axis);
__attribute__((visibility("hidden"))) int NBloodTouchSetStep(int axis, int step);
__attribute__((visibility("hidden"))) bool NBloodTouchGetInvert();
__attribute__((visibility("hidden"))) bool NBloodTouchSetInvert(bool invert);

namespace {
struct NBloodTouchSlider final : CGameMenuItemSlider
{
    using CGameMenuItemSlider::CGameMenuItemSlider;
    bool Event(CGameMenuEvent &event) override
    {
        // Enter/focus is not an edit, unlike an actual slider track press or drag.
        if (event.at0 == kMenuEventEnter) return false;
        return CGameMenuItemSlider::Event(event);
    }
};
static NBloodTouchSlider touchRows[4];
static int touchRowIndex(CGameMenuItemSlider const *item)
{
    for (int i = 0; i < 4; ++i) if (item == &touchRows[i]) return i;
    return -1;
}
static void touchSliderChange(CGameMenuItemSlider *row)
{
    int const axis = touchRowIndex(row);
    if (axis >= 0) row->nValue = NBloodTouchSetStep(axis, row->nValue);
}
static void touchSliderRead(CGameMenuItem *item)
{
    auto *row = static_cast<CGameMenuItemSlider *>(item);
    int const axis = touchRowIndex(row);
    if (axis >= 0) row->nValue = NBloodTouchGetStep(axis);
}
}

__attribute__((visibility("hidden"))) bool NBloodIsTouchSensitivitySlider(CGameMenuItemSlider const *item)
{
    return touchRowIndex(item) >= 0;
}

static void addBloodTouchSetup()
{
    using Axis = CoreInput::TouchAxis;
    static CGameMenu setup, sensitivity;
    static CGameMenuItemTitle setupTitle("TOUCH SETUP", 1, 160, 20, 2038);
    static CGameMenuItemTitle sensitivityTitle("TOUCH SENSITIVITY", 1, 160, 20, 2038);
    static CGameMenuItemChain setupLink("TOUCH SETUP", 1, 0, 150, 320, 1, &setup, -1, nullptr, 0);
    static CGameMenuItemChain sensitivityLink("SENSITIVITY", 1, 0, 70, 320, 1, &sensitivity, -1, nullptr, 0);
    static CGameMenuItemChain arrangeLink("ARRANGE TOUCH CONTROLS", 1, 0, 95, 320, 1, nullptr, -1,
        [](CGameMenuItemChain *) { AndroidOpenControlLayout(); }, 0);
    static CGameMenuItemZBool invert("INVERT LOOK", 3, 48, 151, 224, false,
        [](CGameMenuItemZBool *it) { it->at20 = NBloodTouchSetInvert(it->at20); }, "ON", "OFF");
    invert.pPreDrawCallback = [](CGameMenuItem *) { invert.at20 = NBloodTouchGetInvert(); };
    setup.Add(&setupTitle, false);
    int count;
    auto const rows = AndroidMenuItems(AndroidMenuScreen::TouchSetup, &count);
    for (int i = 0; i < count; ++i)
    {
        if (rows[i] == AndroidMenuItem::Sensitivity) setup.Add(&sensitivityLink, true);
        else if (rows[i] == AndroidMenuItem::Arrange) setup.Add(&arrangeLink, false);
    }
    sensitivity.Add(&sensitivityTitle, false);
    auto const axes = AndroidMenuItems(AndroidMenuScreen::TouchSensitivity, &count);
    int line = 0;
    bool first = true;
    for (int i = 0; i < count; ++i)
    {
        Axis axis = Axis::Forward;
        const char *label = nullptr;
        switch (axes[i])
        {
            case AndroidMenuItem::RunSensitivity: axis=Axis::Forward; label="RUNNING"; break;
            case AndroidMenuItem::StrafeSensitivity: axis=Axis::Strafe; label="STRAFING"; break;
            case AndroidMenuItem::LookSensitivity: axis=Axis::Pitch; label="LOOKING"; break;
            case AndroidMenuItem::TurnSensitivity: axis=Axis::Yaw; label="TURNING"; break;
            case AndroidMenuItem::Invert: sensitivity.Add(&invert, false); break;
            default: break;
        }
        if (!label) continue;
        auto &row = touchRows[unsigned(axis)];
        row = NBloodTouchSlider(label, 3, 48, 55 + line++ * 22, 224, NBloodTouchGetStep(unsigned(axis)),
            0, CoreInput::TouchSliderSteps-1, 1, touchSliderChange, -1, -1, kMenuSliderValue);
        row.pPreDrawCallback = touchSliderRead;
        sensitivity.Add(&row, first);
        first = false;
    }
    menuOptions.Add(&setupLink, false);
}
