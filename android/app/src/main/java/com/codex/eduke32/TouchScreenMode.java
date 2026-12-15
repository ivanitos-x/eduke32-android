package com.codex.eduke32;

final class TouchScreenMode {
    static final int GAME = 5, AUTOMAP = 6, CONSOLE = 7, USER_MAP = 8;

    private TouchScreenMode() {}

    static boolean showsShortcutKeys(int mode) {
        return mode == GAME || mode == AUTOMAP || mode == USER_MAP;
    }

    static boolean routesShortcutKeys(int mode) {
        return mode == GAME || mode == USER_MAP;
    }
}
