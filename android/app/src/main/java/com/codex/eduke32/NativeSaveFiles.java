package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.regex.Pattern;
import java.util.zip.CRC32;

final class NativeSaveFiles {
    static final long LIMIT = 256L * 1024 * 1024;
    private static final Pattern ENGINE_SAVE = Pattern.compile("save[0-9a-z_-]*[.]esv");
    private static final Pattern BLOOD_SAVE = Pattern.compile("(?:game00|nblood-(?:blood|cryptic)-)0[0-9][.]sav");
    private static final Pattern ARCHIVE = Pattern.compile("eduke32-state-[0-9]{1,17}-[0-9a-f-]{36}[.]zip");
    private static final long BLOOD_INI = iniCrc("BLOOD.INI"), CRYPTIC_INI = iniCrc("CRYPTIC.INI");

    private NativeSaveFiles() {}

    static String name(String name) { return name.toLowerCase(Locale.ROOT); }

    static boolean allowed(GamePreset game, String filename) {
        String n = name(filename);
        if (n.length() > 128 || n.contains("/") || n.contains("\\")) return false;
        if (n.equals(game.configName) || n.equals("settings.cfg")) return true;
        switch (game) {
            case DUKE3D: return n.equals("eduke32_settings.cfg") || ENGINE_SAVE.matcher(n).matches();
            case BLOODCM: return n.equals("bloodcm-android_settings.cfg") || ENGINE_SAVE.matcher(n).matches();
            case REDNECK: return n.equals("rednukem_settings.cfg") || n.equals("rednukem_cvars.cfg") || ENGINE_SAVE.matcher(n).matches();
            case EXHUMED: return n.equals("savgamea.sav") || n.equals("pcexhumed_settings.cfg") || n.equals("pcexhumed_cvars.cfg");
            case SHADOWWARRIOR: return n.matches("game[0-9][.]sav") || n.matches("(?:sw|voidsw)_(?:settings|cvars)[.]cfg");
            case NBLOOD: return n.equals("nblood_cvars.cfg") || n.equals("nblood_settings.cfg") || BLOOD_SAVE.matcher(n).matches();
            default: return false;
        }
    }

    static boolean configuration(GamePreset game,String filename) {
        return allowed(game,filename)&&name(filename).endsWith(".cfg");
    }

    static String addon(GamePreset game, File profile) {
        if (game != GamePreset.SHADOWWARRIOR) return "";
        String leaf = profile.getName();
        return profile.getParentFile().getName().equals("addons") && (leaf.equals("wanton") || leaf.equals("dragon")) ? leaf : "original";
    }

    static List<String> legacyFolders(GamePreset game, File profile, String addon) {
        String base = "eduke32-android-" + game.id;
        List<String> names = new ArrayList<>();
        names.add(base + "-" + profile.getName());
        if (addon.isEmpty() || addon.equals("original")) {
            names.add(base);
            names.add(base + "-default");
        }
        return names;
    }

    static boolean completedArchive(String filename, java.util.Set<String> names) {
        return ARCHIVE.matcher(filename).matches() &&
            (names.contains(filename + ".complete") || names.contains(filename + ".complete.txt"));
    }

    static long archiveTime(String filename) {
        int start = "eduke32-state-".length();
        return Long.parseLong(filename.substring(start, filename.indexOf('-', start)));
    }

    static boolean preferPrivate(File previous, long archiveTime) {
        return previous != null && previous.lastModified() >= archiveTime;
    }

    // This is a bounded format/header check. The native loader still validates the game payload.
    static String checkedName(GamePreset game, String filename, File file) throws IOException {
        if (!allowed(game, filename) || file.length() == 0 || file.length() > LIMIT) return null;
        String n = name(filename);
        if (n.endsWith(".cfg")) return n;
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            switch (game) {
                case DUKE3D: case BLOODCM: case REDNECK:
                    if (in.length() <= 328) return null;
                    byte[] signature = new byte[11];
                    in.readFully(signature);
                    String magic = new String(signature, StandardCharsets.US_ASCII);
                    if (!magic.equals("E32SAVEGAME") && !(game == GamePreset.REDNECK && magic.startsWith("EDuke32SAVE"))) return null;
                    in.skipBytes(2);
                    int pointerSize = in.readUnsignedByte() & 0x7f;
                    return pointerSize == 4 || pointerSize == 8 ? n : null;
                case NBLOOD:
                    // Packed GAMEOPTIONS starts at offset 10, with the slot after its four path arrays.
                    if (in.length() <= 1354 || in.readInt() != 0x4e425356 || little16(in) != 109) return null;
                    long crc = Integer.reverseBytes(in.readInt()) & 0xffffffffL;
                    String campaign = crc == BLOOD_INI ? "blood" : crc == CRYPTIC_INI ? "cryptic" : null;
                    if (campaign == null) return null;
                    in.seek(10 + 16 + 4 * 256);
                    int slot = little16(in);
                    if (slot > 9 || n.charAt(n.length() - 5) != '0' + slot) return null;
                    String scoped = "nblood-" + campaign + "-0" + slot + ".sav";
                    return n.startsWith("game") || n.equals(scoped) ? scoped : null;
                case SHADOWWARRIOR:
                    // A four-byte version cannot compress, so the first KLZW block is always literal.
                    if (in.length() <= 110 || little16(in) != 8 || little16(in) != 4 || little16(in) != 0 ||
                            Integer.reverseBytes(in.readInt()) != 20) return null;
                    return n;
                case EXHUMED:
                    // Five 25-byte names, five packed 103-byte GameStat entries, and the existing end marker.
                    if (in.length() != 641) return null;
                    in.seek(in.length() - 1);
                    return in.readUnsignedByte() == 0x0f ? n : null;
                default: return null;
            }
        }
    }

    private static int little16(RandomAccessFile in) throws IOException {
        return in.readUnsignedByte() | in.readUnsignedByte() << 8;
    }

    private static long iniCrc(String name) {
        byte[] padded = new byte[256];
        byte[] ascii = name.getBytes(StandardCharsets.US_ASCII);
        System.arraycopy(ascii, 0, padded, 0, ascii.length);
        CRC32 crc = new CRC32();
        crc.update(padded);
        return crc.getValue();
    }
}
