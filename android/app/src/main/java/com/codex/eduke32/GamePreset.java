package com.codex.eduke32;

/** Launcher profiles; game resources are always supplied by the user. */
enum GamePreset {
    DUKE3D("duke3d", "Duke Nukem 3D", "android-game-dir.txt", "eduke32.cfg", "enable_polymer"),
    BLOODCM("bloodcm", "BloodCM", "android-bloodcm-dir.txt", "bloodcm-android.cfg", "enable_polymer_bloodcm"),
    NBLOOD("nblood", "Blood (NBlood)", "android-nblood-dir.txt", "nblood.cfg", "enable_polymer_nblood"),
    REDNECK("redneck", "Redneck Rampage", "android-redneck-dir.txt", "rednukem.cfg", "enable_polymer_redneck"),
    EXHUMED("exhumed", "Exhumed / PowerSlave", "android-exhumed-dir.txt", "pcexhumed.cfg", "enable_polymer_exhumed"),
    SHADOWWARRIOR("shadowwarrior", "Shadow Warrior (VoidSW)", "android-shadowwarrior-dir.txt", "voidsw.cfg", "renderer_shadowwarrior");

    final String id, title, directoryMarker, configName, rendererKey;
    GamePreset(String id, String title, String directoryMarker, String configName, String rendererKey) {
        this.id = id;
        this.title = title;
        this.directoryMarker = directoryMarker;
        this.configName = configName;
        this.rendererKey = rendererKey;
    }
    String nativeLibrary() {
        switch (this) {
            case NBLOOD: return "nblood";
            case REDNECK: return "redneck";
            case EXHUMED: return "exhumed";
            case SHADOWWARRIOR: return "voidsw";
            default: return "main";
        }
    }
    String[] resetFiles() {
        switch (this) {
            case NBLOOD: return new String[] {configName, "nblood_cvars.cfg"};
            case BLOODCM: return new String[] {configName, "bloodcm-android_settings.cfg"};
            case DUKE3D: return new String[] {configName, "settings.cfg", "eduke32_settings.cfg"};
            case SHADOWWARRIOR: return new String[] {configName, "voidsw_settings.cfg"};
            default: return new String[] {configName, "settings.cfg"};
        }
    }
    static GamePreset fromId(String id) {
        for (GamePreset preset : values()) if (preset.id.equals(id)) return preset;
        return DUKE3D;
    }
}
