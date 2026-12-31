#pragma once

#include <cstdint>

enum class AndroidMenuScreen : uint8_t { Main, Pause, Options, GameSetup, TouchSetup, TouchSensitivity, Video, ConfirmQuit };

enum class AndroidMenuItem : uint8_t
{
    NewGame, Load, Options, Help, Credits, Quit,
    NewGameInProgress, Save, EndGame, QuitGame,
    GameSetup, Display, Sound, TouchSetup,
    ParentalLock, AutoAim, QuickSwitch, CrouchLock, SaveSetup, Cheats,
    Sensitivity, Buttons, Arrange,
    RunSensitivity, StrafeSensitivity, LookSensitivity, TurnSensitivity, Spacer, Invert,
    Renderer, FrameLimit, Apply, TextureFilter, Anisotropy, PolymerSetup, FPSCounter, YShearing, Diagnostics, Interactive, ShowUse, ConfirmYes, ConfirmNo,
};

// Only runtime Game Setup rows with equivalent Android semantics. Native
// game-specific rows (aim, crosshair, gameplay flags) retain their own adapters.
inline constexpr unsigned AndroidGameRuntimeInteractive=1u, AndroidGameRuntimeShowUse=2u,
                          AndroidGameRuntimeDiagnostics=4u;
struct AndroidGameSetupRuntimeRow {
    AndroidMenuItem item;
    unsigned capability;
    const char *title, *upperTitle, *plainTitle, *onText, *offText;
};
const AndroidGameSetupRuntimeRow *AndroidGameSetupRuntimeGet(AndroidMenuItem item);
int AndroidGameSetupRuntimeRows(unsigned capabilities, bool interactive, bool includeHidden,
    const AndroidGameSetupRuntimeRow **out, int capacity);
inline bool AndroidGameSetupRuntimeVisible(AndroidMenuItem item,bool interactive)
{
    return item!=AndroidMenuItem::ShowUse||interactive;
}

// Stable Android renderer protocol: id 1 is reserved for the 16-bit mode.
struct AndroidMenuRendererChoice { int protocol; const char *title, *upperTitle; };
inline constexpr AndroidMenuRendererChoice AndroidMenuRenderers[] = {
    {0, "Classic", "CLASSIC"},
    {2, "Polymost", "POLYMOST"},
    {3, "Polymer", "POLYMER"},
};
inline constexpr int AndroidMenuRendererCount = sizeof(AndroidMenuRenderers) / sizeof(AndroidMenuRenderers[0]);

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
struct AndroidMenuHitBox { int left, top, right, bottom; bool active; };
using AndroidMenuGetHitBox = AndroidMenuHitBox (*)(const void *, int);
// Common 320x200 list presentation. Game adapters supply only text, state,
// and native tile/font painting; geometry and visibility live here.
using AndroidMenuDrawRow = void (*)(void *, int, AndroidMenuHitBox, bool);
AndroidMenuHitBox AndroidMenuListRow(int count, int current, int index, const void *context, AndroidMenuIsRowActive visible);
void AndroidMenuDrawList(int count, int current, void *context, AndroidMenuIsRowActive visible, AndroidMenuDrawRow draw);
int32_t AndroidMenuAdvanceRow(int32_t height, int32_t margin, int32_t spacing);
struct AndroidMenuDragState { int offset=0,origin=0,pressX=0,pressY=0; bool active=false,dragged=false; int sliderRow=-1; bool sliderDragging=false; };
void AndroidMenuDragBegin(AndroidMenuDragState &state,int x,int y);
bool AndroidMenuDragMove(AndroidMenuDragState &state,int x,int y,int maxOffset);
bool AndroidMenuDragEnd(AndroidMenuDragState &state,int x,int y,int maxOffset);
// One common gesture state machine: focus follows motion, lists scroll, and
// only a stationary tap activates an action. Adapters supply visible hit boxes.
struct AndroidMenuSliderRange { int step=0,maxStep=0; };
using AndroidMenuGetSlider = AndroidMenuSliderRange (*)(const void *,int);
struct AndroidMenuSliderTrack { int left,right,y,knob; };
double AndroidMenuSliderFraction(int x,int left,int right);
int AndroidMenuSliderStepAt(int x,int left,int right,int maxStep);
AndroidMenuSliderTrack AndroidMenuSliderLayout(AndroidMenuHitBox row,AndroidMenuSliderRange range);
struct AndroidMenuGestureResult { int focus=-1; bool activate=false, back=false; int sliderStep=-1; };
AndroidMenuGestureResult AndroidMenuListGesture(AndroidMenuDragState &state,int phase,int x,int y,int count,
    int maxOffset,bool allowBack,const void *context,AndroidMenuGetHitBox getBox,AndroidMenuGetSlider getSlider=nullptr);
int AndroidMenuListScrollMax(int count,const void *context,AndroidMenuIsRowActive visible);
int AndroidMenuListEnsureVisible(int count,int current,int scroll,const void *context,AndroidMenuIsRowActive visible);
AndroidMenuHitBox AndroidMenuListRowScrolled(int count,int index,int scroll,const void *context,AndroidMenuIsRowActive visible);
void AndroidMenuDrawListScrolled(int count,int current,int scroll,void *context,AndroidMenuIsRowActive visible,AndroidMenuDrawRow draw);
// Raw pointer events are queued from Android independently of SDL mouse coalescing.
struct AndroidMenuPointer { int phase; float x,y; }; // 0 down, 1 move, 2 up, 3 cancel
void AndroidMenuPushPointer(AndroidMenuPointer event);
bool AndroidMenuTakePointer(AndroidMenuPointer &event);
void AndroidMenuClearPointers();
// Common Duke-style save slot geometry and one-shot save-name transactions.
AndroidMenuHitBox AndroidMenuSaveSlotRow(int index,int count,bool enabled);
struct AndroidMenuSaveNameResult { int status=0; char name[80]{}; }; // 0 pending, 1 accepted, -1 cancelled
int AndroidMenuBeginSaveName();
int AndroidMenuBeginSaveName(int maxLength, bool allowEmpty);
bool AndroidMenuSaveNamePending(int request);
// Owner invalidation takes precedence over an unconsumed accepted result.
bool AndroidMenuAbortSaveName(int request);
void AndroidMenuUpdateSaveName(int request,const char *name);
void AndroidMenuSubmitSaveName(int request,const char *name,bool accepted);
AndroidMenuSaveNameResult AndroidMenuPollSaveName(int request);
int AndroidMenuRequestSaveName(const char *initial,bool overwrite,int maxLength);
int AndroidMenuRequestSaveName(const char *initial,bool overwrite,int maxLength,bool allowEmpty);
// Retire this native owner and dismiss only its matching Java editor.
void AndroidMenuCancelSaveName(int request);
void AndroidMenuTextKeyboard(bool enabled);


// RS_AUTO | RS_ALIGN_L coordinates, relative to the physical left edge.
struct AndroidFpsPosition { int x, y, zoom; };

extern "C"
{
void AndroidSetFpsLayout(float x, float y, float size);
AndroidFpsPosition AndroidGetFpsPosition(int width, int height);
const AndroidMenuItem *AndroidMenuItems(AndroidMenuScreen screen, int *count);
AndroidMenuMetrics AndroidMenuMeasure(int count, int32_t top, int32_t bottom, const void *context, AndroidMenuGetRow getRow);
int AndroidMenuMove(int count, int current, AndroidMenuMovement movement, const void *context, AndroidMenuIsRowActive isActive);
int AndroidMenuPickRow(int count, int pressX, int pressY, int releaseX, int releaseY, const void *context, AndroidMenuGetHitBox getBox);
int AndroidMenuSwipeRows(int pressX, int pressY, int releaseX, int releaseY);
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

// The JNI bridge returns at least one display rate (60 on failure).
// Keep the unsorted Unlimited entry last. Adapters decide what to do
// when an existing setting isn't supported by the current display.
struct AndroidMenuFrameLimits
{
    static constexpr int MaxRates = 16;
    int values[MaxRates + 1];
    int rateCount;

    void read()
    {
        rateCount = AndroidMenuFrameRates(values, MaxRates);
        values[rateCount] = -2;
    }

    // Only advertised refresh rates participate. Equal distances keep the
    // first entry; Unlimited is handled by indexOf, not this fallback.
    int nearestIndex(int target) const
    {
        int best = 0;
        auto distance = [target](int rate) {
            int64_t const delta = int64_t(rate) - target;
            return delta < 0 ? -delta : delta;
        };
        for (int i = 1; i < rateCount; ++i)
            if (distance(values[i]) < distance(values[best])) best = i;
        return best;
    }

    int indexOf(int rate) const
    {
        for (int i = 0; i <= rateCount; ++i)
            if (values[i] == rate) return i;
        return -1;
    }
};
