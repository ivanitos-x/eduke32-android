package com.codex.eduke32;

public final class ShadowRendererTest {
    public static void main(String[] args) {
        assert "voidsw.log".equals(GameDiagnostics.logName(GamePreset.SHADOWWARRIOR.id));
        assert "nblood.log".equals(GameDiagnostics.logName(GamePreset.NBLOOD.id));
        assert !GameDiagnostics.matchesAttempt("new-sw","old-blood");
        assert GameDiagnostics.matchesAttempt("new-sw","new-sw");
        String cfg="[Screen Setup]\nScreenBPP = 8\nPolymer = 0\n[Other]\nVolume = 220\n";
        for (RendererMode mode:new RendererMode[]{RendererMode.POLYMOST, RendererMode.POLYMER, RendererMode.CLASSIC}) {
            cfg=RendererConfig.setConfigValue(cfg,"Screen Setup","Polymer",mode.polymer?"1":"0");
            cfg=RendererConfig.setConfigValue(cfg,"Screen Setup","ScreenBPP",Integer.toString(mode.colorDepth));
            assert cfg.contains("Polymer = "+(mode==RendererMode.POLYMER?1:0)+"\n");
            assert cfg.contains("ScreenBPP = "+(mode==RendererMode.CLASSIC?8:32)+"\n");
            assert cfg.contains("[Other]\nVolume = 220");
        }
        System.out.println("VoidSW renderer config and session routing passed");
    }
}
