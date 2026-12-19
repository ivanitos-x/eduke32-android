package com.codex.eduke32;

import java.util.Arrays;

/** One wire layout for the launcher and :game. Renderer changes are live. */
final class LaunchIdentity {
    static final int CUSTOM = 1, PROFILE = 3;
    static Object[] fields(String game, String custom, String folder, String profile,
                           boolean emergency, boolean debug, String[] args) {
        Object[] header = {game, custom, folder == null ? "" : folder, profile, emergency, debug};
        Object[] result = Arrays.copyOf(header, header.length + args.length);
        System.arraycopy(args, 0, result, header.length, args.length);
        return result;
    }

    static boolean matches(Object[] wire, String game, String folder, boolean emergency,
                           boolean debug, String[] args) {
        if (args == null || wire.length <= PROFILE || !(wire[CUSTOM] instanceof String)
                || !(wire[PROFILE] instanceof String)) return false;
        return Arrays.equals(wire, fields(game, (String)wire[CUSTOM], folder,
                (String)wire[PROFILE], emergency, debug, args));
    }
}
