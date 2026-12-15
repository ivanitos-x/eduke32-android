package com.codex.eduke32;

final class TouchScreenModeTest {
    public static void main(String[] args) {
        // Modes reported by Duke and NBlood for blank screens, confirmations,
        // ordinary menus and the console must leave touch handling to the game.
        for (int mode : new int[] {0, 1, 2, 3, 4, TouchScreenMode.CONSOLE, 9, 10}) {
            check(!TouchScreenMode.showsShortcutKeys(mode));
            check(!TouchScreenMode.routesShortcutKeys(mode));
        }
        check(TouchScreenMode.showsShortcutKeys(TouchScreenMode.USER_MAP));
        check(TouchScreenMode.routesShortcutKeys(TouchScreenMode.USER_MAP));
        check(TouchScreenMode.showsShortcutKeys(TouchScreenMode.GAME));
        check(TouchScreenMode.routesShortcutKeys(TouchScreenMode.GAME));
        check(TouchScreenMode.showsShortcutKeys(TouchScreenMode.AUTOMAP));
        check(!TouchScreenMode.routesShortcutKeys(TouchScreenMode.AUTOMAP));
    }

    private static void check(boolean condition) {
        if (!condition) throw new AssertionError("Unexpected shortcut visibility or input routing");
    }
}
