package com.codex.eduke32;

import java.io.*;
import java.util.*;
import java.util.zip.*;

/** Stages and validates a completed legacy snapshot before any entry is imported. */
final class LegacySaveArchive {
    private LegacySaveArchive() {}

    static Map<String,File> stage(GamePreset game, File archive, File staging, Set<String> occupied) throws IOException {
        Map<String,File> saves = new LinkedHashMap<>();
        Map<String,String> sources = new HashMap<>();
        Set<String> names = new HashSet<>();
        try (ZipFile zip = new ZipFile(archive)) {
            Enumeration<? extends ZipEntry> entries = zip.entries();
            long remaining = NativeSaveFiles.LIMIT;
            int index = 0;
            while (entries.hasMoreElements()) {
                ZipEntry entry = entries.nextElement();
                String filename = entry.getName();
                if (++index > 128 || entry.isDirectory() || filename.contains("/") || filename.contains("\\") ||
                        !names.add(filename) || entry.getSize() < 0 || entry.getSize() > remaining)
                    throw new IOException("Invalid save archive entry");
                remaining -= entry.getSize();
                if (!NativeSaveFiles.allowed(game, filename)) continue;
                File staged = new File(staging, "entry-" + index);
                CRC32 crc = new CRC32();
                try (InputStream in = new CheckedInputStream(zip.getInputStream(entry), crc);
                        OutputStream out = new FileOutputStream(staged)) {
                    if (SaveDocumentWriter.copy(in, out, entry.getSize()) != entry.getSize() || crc.getValue() != entry.getCrc())
                        throw new IOException("Invalid save archive checksum for " + filename);
                }
                String canonical = NativeSaveFiles.checkedName(game, filename, staged);
                if (canonical == null || occupied.contains(canonical)) continue;
                File previous = saves.get(canonical);
                if (previous != null) {
                    String old = sources.get(canonical);
                    boolean explicit = NativeSaveFiles.name(filename).equals(canonical);
                    boolean oldExplicit = NativeSaveFiles.name(old).equals(canonical);
                    if (explicit == oldExplicit) {
                        try (InputStream a = new FileInputStream(previous); InputStream b = new FileInputStream(staged)) {
                            if (!SaveDocumentWriter.digest(a).equals(SaveDocumentWriter.digest(b)))
                                throw new IOException("Conflicting versions of " + canonical + " in one archive");
                        }
                        continue;
                    }
                    if (!explicit) continue;
                }
                sources.put(canonical, filename);
                saves.put(canonical, staged);
            }
        }
        return saves;
    }
}
