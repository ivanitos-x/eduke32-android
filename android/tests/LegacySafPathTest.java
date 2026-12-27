package com.codex.eduke32;
public final class LegacySafPathTest {
    static int n;
    static void check(String p,String expected){
        if(!java.util.Objects.equals(LegacySafPath.documentId(p),expected))throw new AssertionError(p);
        n++;
    }
    public static void main(String[] args){
        check("/storage/emulated/0/Games/Duke3D","primary:Games/Duke3D");
        check("/sdcard/Games/Shadow Warrior/","primary:Games/Shadow Warrior");
        check("/storage/self/primary/Games/SW","primary:Games/SW");
        check("/mnt/sdcard/Games/Blood","primary:Games/Blood");
        check("/storage/1234-abCD/Mods/Imperium","1234-ABCD:Mods/Imperium");
        check("/storage/emulated/0",null);
        check("/sdcard/",null);
        check("/storage/emulated/01/Games",null);
        check("/sdcard/Games/../Other",null);
        check("/sdcard/Games//Other",null);
        check("/storage/AAAA-BBBB",null);
        check("/data/local/tmp/Games",null);
        check("Games/foo",null);
        check("/sdcard/foo:bar",null);
        System.out.println(n+" legacy path checks passed");
    }
}
