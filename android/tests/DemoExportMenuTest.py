"""Compile the Android demo-menu table and transition blocks as host assertions."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DUKE = ROOT / "source/duke3d/src"
menus = (DUKE / "menus.cpp").read_text(encoding="utf-8")
header = (DUKE / "menus.h").read_text(encoding="utf-8")
demo = (DUKE / "demo.cpp").read_text(encoding="utf-8")

def between(source, start, end):
    first = source.index(start)
    return source[first:source.index(end, first)]

ids = between(header, "enum MenuIndex_t {", "\n};") + "\n};"
table = between(menus, "static Menu_t Menus[]", "\n};") + "\n};"
objects = set(re.findall(r"&\s*(M_\w+)", table))
table = table.replace("static Menu_t", "static constexpr Menu_t")
lookup = between(menus, "static Menu_t* Menu_BinarySearch", "static Menu_t* Menu_FindFiltered")
lookup = lookup.replace("static Menu_t*", "static constexpr Menu_t const*")
pause_and_open = between(demo, "if (demoExportMenu.exchange(false)", "const int pause")
resume = between(demo, "if (exportMenuPaused &&", "if (!Demo_ExportOwnsGame()")
back = re.search(r"static MenuLink_t DemoClose = \{ ([^,]+),", menus)[1]

assert re.search(r"DemoBackEntry\s*=.*&DemoClose, Link", menus)
assert re.search(r"DemoFrame\s*=.*&demoExportFrame", menus)
assert re.search(r"DemoFrameEntry\s*=.*&DemoFrame, Option", menus)
assert re.search(r"static MenuLink_t DemoStart\s*=\s*\{ MENU_MAIN, MA_None \}", menus)
assert re.search(r"DemoStartEntry\s*=.*&DemoStart, Link", menus)
schedule = between(demo, "int const encoded = exportJob.progress()", "totalclock = TICSPERFRAME")
assert "!exportJob.acceptsFrame()" in schedule
assert "Demo_PresentExportMenu()" in schedule and "continue;" in schedule
capture = between(demo, "G_DisplayRest(ratio, false)", "stop_export:")
assert capture.index("Demo_DrawRecFrame") < capture.index("exportJob.write()") < capture.index("Demo_PresentExportMenu()")
assert "videoClearScreen(0)" in between(demo, "int const ratio = int(totalclock - lockclock)", "G_DisplayRest(ratio, false)")
assert "SPINNINGNUKEICON + ((timer120() >> 3) % 7)" in menus
reopen = between(demo, "bool const explicitDemo", "//    OSD_Printf(\"ticcnt")
assert reopen.index("G_EnterLevel(MODE_DEMO)") < reopen.index("exportJob.prepareReplay()")
prepare = between(demo, "bool prepareReplay()", "bool write()")
assert prepare.index("validate replay renderer") < prepare.index("beginDemoExport")
assert "beginDemoExport" not in between(demo, "bool begin()", "bool prepareReplay()")
assert "I_EscapeTrigger" not in between(demo, "int const encoded = exportJob.progress()", "totalclock = TICSPERFRAME")
cancel_input = between(menus, "static void Menu_RunDemoExportInput", "static void Menu_DrawDemoExportStatus")
cancel_input = cancel_input.replace("static void", "static constexpr void", 1)
mouse_bounds = between(menus, "static int32_t Menu_MouseOutsideBounds", "static void Menu_RunScrollbar")
mouse_bounds = mouse_bounds.replace("static int32_t", "static constexpr int32_t", 1)
preview = between(demo, "j = calc_smoothratio(g_demo_paused", "//                    totalclocklock")
assert preview.index("G_DisplayRest(j)") < preview.index("Demo_DrawRecFrame")
assert "if (!demoExportFrame)" in demo
assert "GameActivity::nativeDemoExportAction" in (
    ROOT / "android/app/src/main/java/com/codex/eduke32/GameActivity.java"
).read_text(encoding="utf-8")

source = """
#define __ANDROID__ 1
#define EDUKE32_ANDROID_MENU 1
using MenuID_t = int;
using uint16_t = unsigned short;
#define NULL nullptr
#define INT32_MIN (-2147483647 - 1)
""" + ids + """
enum Animation { MA_Return, MA_None, MA_Advance };
enum Type { Menu, Verify, Message, Panel, Password, FileSelect, TextForm, List };
struct Menu_t { int* object; MenuID_t menuID, parentID; Animation animation; Type type; };
""" + "\n".join("static int " + name + ";" for name in sorted(objects)) + "\n" + table + """
constexpr auto numMenus = sizeof(Menus) / sizeof(Menus[0]);
""" + lookup + """
constexpr bool ordered()
{
    for (unsigned i = 1; i < numMenus; ++i)
        if (Menus[i - 1].menuID >= Menus[i].menuID)
            return false;
    return true;
}
static_assert(ordered(), "Android menu descriptors must be strictly sorted");
static_assert(Menu_Find(MENU_DEMO_EXPORT)->object == &M_DEMO_EXPORT);
static_assert(Menu_Find(MENU_DEMO_EXPORT)->parentID == MENU_CLOSE);
static_assert(""" + back + """ == MENU_CLOSE);

enum { MODE_DEMO = 1, MODE_MENU = 2 };
struct PlayerState { int gm = MODE_DEMO; };
struct Player { PlayerState* ps; };
struct Request {
    bool pending = true;
    constexpr bool exchange(bool value) {
        bool old = pending;
        pending = value;
        return old;
    }
};
constexpr bool tapThenBack(bool alreadyPaused)
{
    PlayerState state;
    Player g_player[] = { { &state } };
    int myconnectindex = 0;
    int g_currentMenu = MENU_MAIN;
    bool g_demo_paused = alreadyPaused, pauseBeforeMenu = false;
    bool exportMenuPaused = false, soundPaused = alreadyPaused;
    struct { bool pause_on = false; } ud;
    Request demoExportMenu;
    auto Menu_Change = [&](int id) {
        if (id == MENU_CLOSE) state.gm &= ~MODE_MENU;
        else if (auto descriptor = Menu_Find(id)) g_currentMenu = descriptor->menuID;
        return 0;
    };
    auto S_PauseSounds = [&](bool paused) { soundPaused = paused; };
    auto Menu_AnimateChange = [&](int id, Animation) { Menu_Change(id); };
    auto Menu_Open = [&](int) { state.gm |= MODE_MENU; };
    auto S_MenuSound = [] {};
""" + pause_and_open + """
    if (state.gm != (MODE_DEMO | MODE_MENU) || g_currentMenu != MENU_DEMO_EXPORT ||
        !g_demo_paused || !soundPaused)
        return false;
    Menu_Change(Menu_Find(g_currentMenu)->parentID);
""" + resume + """
    return state.gm == MODE_DEMO && g_demo_paused == alreadyPaused &&
           soundPaused == alreadyPaused && !exportMenuPaused;
}
static_assert(tapThenBack(false));
static_assert(tapThenBack(true));
"""

source += """
using int32_t = int;
struct vec2_t { int x, y; };
""" + mouse_bounds + """
struct CancelPanelInput {
    static constexpr int DemoPanelWidth = 86 << 16, DemoPanelHeight = 61 << 16, DemoCancelHeight = 23 << 16;
    static constexpr int MOUSE_RELEASED = 1, sc_Tab = 1;
    bool demoCancelFocused = false, m_mousecaught = false, cancelled = false;
    bool back = false, select = false, focusNext = false;
    int g_mouseClickState = 0;
    vec2_t m_mousedownpos{}, m_mousepos{};
    constexpr vec2_t Menu_DemoPanelOrigin() const { return {100 << 16, 100 << 16}; }
    constexpr void Demo_CancelExport() { cancelled = true; }
    constexpr bool I_ReturnTrigger() const { return back; }
    constexpr bool I_EscapeTrigger() const { return back; }
    constexpr bool I_AdvanceTrigger() const { return select; }
    constexpr bool I_MenuRight() const { return focusNext; }
    constexpr bool I_MenuLeft() const { return false; }
    constexpr bool I_MenuUp() const { return false; }
    constexpr bool I_MenuDown() const { return false; }
    constexpr bool KB_KeyPressed(int) const { return false; }
    constexpr void I_ReturnTriggerClear() { back = false; }
    constexpr void I_EscapeTriggerClear() { back = false; }
    constexpr void I_AdvanceTriggerClear() { select = false; }
    constexpr void I_ClearLast() { focusNext = false; }
    constexpr void KB_ClearKeyDown(int) {}
""" + cancel_input.replace("static constexpr void", "constexpr void", 1) + """
};
constexpr bool cancelRequiresItsOwnFocusOrTap()
{
    CancelPanelInput panel;
    panel.select = true;
    panel.Menu_RunDemoExportInput(false);
    if (panel.cancelled) return false;
    panel.focusNext = true;
    panel.Menu_RunDemoExportInput(false);
    if (!panel.demoCancelFocused) return false;
    panel.back = true;
    panel.Menu_RunDemoExportInput(false);
    if (panel.cancelled || panel.demoCancelFocused) return false;
    panel.focusNext = true;
    panel.Menu_RunDemoExportInput(false);
    panel.select = true;
    panel.Menu_RunDemoExportInput(false);
    if (!panel.cancelled) return false;

    CancelPanelInput touch;
    touch.g_mouseClickState = CancelPanelInput::MOUSE_RELEASED;
    touch.m_mousedownpos = {30 << 16, 30 << 16};
    touch.m_mousepos = {130 << 16, 150 << 16};
    touch.Menu_RunDemoExportInput(true);
    if (touch.cancelled) return false;
    touch.m_mousecaught = false;
    touch.m_mousedownpos = touch.m_mousepos;
    touch.Menu_RunDemoExportInput(true);
    return touch.cancelled;
}
static_assert(cancelRequiresItsOwnFocusOrTap());
"""

with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / "demo-menu.cpp"
    path.write_text(source, encoding="utf-8")
    subprocess.run([sys.argv[1], "-std=c++17", "-fsyntax-only", str(path)], check=True)
print("Android menu route, REC preview wiring, and explicit Cancel tap/focus passed.")
