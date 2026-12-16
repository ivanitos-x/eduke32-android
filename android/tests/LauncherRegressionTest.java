package com.codex.eduke32;

final class LauncherRegressionTest {
    public static void main(String[] args) {
        for (String initial : new String[]{"", "[Screen Setup]\r\nPolymer = 0\r\n[Other]\r\nKeep = 1\r\n", "[Screen Setup]\n\n"}) {
            String cfg = update(initial);
            String next = cfg;
            for (int i = 0; i < 100; i++) next = update(next);
            if (!cfg.equals(next) || !cfg.contains("Polymer = 1\nScreenBPP = 32")
                    || (initial.contains("Keep") && !cfg.contains("Keep = 1"))) throw new AssertionError(next);
        }
        for (GamePreset p : GamePreset.values()) {
            java.util.List<String> names = java.util.Arrays.asList(p.resetFiles());
            if (!names.contains(p.configName) || names.contains("nblood_cvars.cfg") != (p == GamePreset.NBLOOD)
                    || names.contains("eduke32_settings.cfg") != (p == GamePreset.DUKE3D)
                    || (p == GamePreset.BLOODCM && names.contains("settings.cfg"))) throw new AssertionError(p);
        }
    }
    static String update(String cfg) {
        cfg = RendererConfig.setConfigValue(cfg, "Screen Setup", "Polymer", "1");
        return RendererConfig.setConfigValue(cfg, "Screen Setup", "ScreenBPP", "32");
    }
}
