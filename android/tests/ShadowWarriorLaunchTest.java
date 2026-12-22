package com.codex.eduke32;

import java.io.File;
import java.io.IOException;

final class ShadowWarriorLaunchTest {
    public static void main(String[] args) throws Exception {
        GamePreset sw = GamePreset.fromId("shadowwarrior");
        if (sw != GamePreset.SHADOWWARRIOR || !sw.nativeLibrary().equals("voidsw")
                || !sw.configName.equals("voidsw.cfg") || !sw.directoryMarker.equals("android-shadowwarrior-dir.txt"))
            throw new AssertionError("Shadow Warrior must select the separate native engine and profile");
        if (!BatchLaunch.read("", new File("."), sw).args.isEmpty())
            throw new AssertionError("Classic launch unexpectedly contains additional arguments");
        for (String command : new String[] {"eduke32 -d demo.dmo", "eduke32 -music song.mid", "voidsw -g addon.grp"}) {
            try {
                BatchLaunch.read(command, new File("."), sw);
                throw new AssertionError("Accepted unsupported Shadow Warrior arguments: " + command);
            } catch (IOException expected) {
                if (expected.getMessage()==null || expected.getMessage().isEmpty()) throw expected;
            }
        }
        if (!GamePreset.DUKE3D.nativeLibrary().equals("main") || !GamePreset.NBLOOD.nativeLibrary().equals("nblood"))
            throw new AssertionError("Changed an existing engine route");
        System.out.println("Shadow Warrior dispatches to VoidSW and rejects missing demos, MIDI tracks and add-on groups.");
    }
}
