package com.codex.eduke32;

public final class LaunchIdentityTest {
    static void check(boolean value) {
        if (!value) throw new AssertionError();
    }
    public static void main(String[] unused) {
        for (String folder : new String[]{null, "test folder"})
        for (boolean debug : new boolean[]{false,true})
        for (boolean emergency : new boolean[]{false,true})
        for (String[] args : new String[][]{{},{"-dexample one.dmo"},{"-map","example one.map"}}) {
            String delivered=folder==null?"":folder;
            Object[] wire=LaunchIdentity.fields("duke3d","custom",folder,"profile",emergency,debug,args);
            // Build 164's reader counted the debug boolean as an argument.
            check(wire.length-5 != args.length);
            check(LaunchIdentity.matches(wire,"duke3d",delivered,emergency,debug,args.clone()));
            check(!LaunchIdentity.matches(wire,"duke3d",delivered,emergency,!debug,args));
            check(!LaunchIdentity.matches(wire,"duke3d",delivered,!emergency,debug,args));
            check(!LaunchIdentity.matches(wire,"duke3d","different",emergency,debug,args));
            check(!LaunchIdentity.matches(wire,"bloodcm",delivered,emergency,debug,args));
            check(!LaunchIdentity.matches(wire,"duke3d",delivered,emergency,debug,null));
            check(!LaunchIdentity.matches(wire,"duke3d",delivered,emergency,debug,new String[]{"changed"}));
            check(!LaunchIdentity.matches(java.util.Arrays.copyOf(wire,5),"duke3d",delivered,emergency,debug,args));
        }
    }
}
