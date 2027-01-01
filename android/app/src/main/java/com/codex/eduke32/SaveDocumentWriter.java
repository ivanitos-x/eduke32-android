package com.codex.eduke32;

import java.io.*;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.*;

/** Publishes one verified file at a time using the rename operations offered by the provider. */
final class SaveDocumentWriter<T> {
    interface Folder<T> {
        Map<String,T> files() throws IOException;
        String name(T file) throws IOException;
        boolean canRename(T file) throws IOException;
        T create(String name) throws IOException;
        InputStream read(T file) throws IOException;
        OutputStream write(T file) throws IOException;
        T rename(T file, String name) throws IOException;
        void delete(T file) throws IOException;
    }

    interface Persist { void write(Properties state) throws IOException; }

    private static final String TOKEN = "pending.token", NAME = "pending.name", PREVIOUS = "pending.previous",
        OLD = "pending.old", NEXT = "pending.next";
    private final Folder<T> folder;
    private final Properties state;
    private final Persist persist;

    SaveDocumentWriter(Folder<T> folder, Properties state, Persist persist) {
        this.folder = folder;
        this.state = state;
        this.persist = persist;
    }

    static long copy(InputStream in, OutputStream out, long limit) throws IOException {
        byte[] buffer = new byte[65536];
        long total = 0;
        int count;
        while ((count = in.read(buffer)) != -1) {
            total += count;
            if (total > limit) throw new IOException("Save exceeds the copy limit");
            out.write(buffer, 0, count);
        }
        return total;
    }

    static String digest(InputStream in) throws IOException {
        MessageDigest digest;
        try { digest = MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException e) { throw new IllegalStateException(e); }
        byte[] buffer = new byte[65536];
        long total = 0;
        int count;
        while ((count = in.read(buffer)) != -1) {
            total += count;
            if (total > NativeSaveFiles.LIMIT) throw new IOException("Save exceeds the copy limit");
            digest.update(buffer, 0, count);
        }
        StringBuilder hex = new StringBuilder(64);
        for (byte value : digest.digest()) {
            hex.append(Character.forDigit((value & 0xff) >>> 4, 16));
            hex.append(Character.forDigit(value & 0xf, 16));
        }
        return hex.toString();
    }

    private String digest(T file) throws IOException {
        try (InputStream in = folder.read(file)) { return digest(in); }
    }

    private T find(Map<String,T> files, String name) throws IOException {
        T match = null;
        for (Map.Entry<String,T> entry : files.entrySet()) {
            if (!entry.getKey().equalsIgnoreCase(name)) continue;
            if (match != null) throw new IOException("Multiple documents match " + name);
            match = entry.getValue();
        }
        return match;
    }

    private void remember(String name, String hash) throws IOException {
        if (!hash.equals(state.getProperty("last." + name))) {
            state.setProperty("last." + name, hash);
            persist.write(state);
        }
    }

    private String prefix() { return "eduke32-write-" + state.getProperty(TOKEN) + "-"; }

    private T auxiliary(Map<String,T> files, String role) throws IOException {
        T match = null;
        for (Map.Entry<String,T> item : files.entrySet()) {
            // Some providers append a MIME extension or a unique-name suffix.
            if (!item.getKey().startsWith(prefix() + role + ".")) continue;
            if (match != null) throw new IOException("Multiple documents match a pending save transaction");
            match = item.getValue();
        }
        return match;
    }

    void recover() throws IOException {
        String token = state.getProperty(TOKEN);
        if (token == null) return;
        String name = state.getProperty(NAME), old = state.getProperty(OLD), next = state.getProperty(NEXT);
        if (!token.matches("[0-9a-f-]{36}") || name == null || name.contains("/") || name.contains("\\") || old == null || next == null)
            throw new IOException("Invalid private save transaction record");
        Map<String,T> files = folder.files();
        T current = find(files, name), backup = auxiliary(files, "previous");
        String actual = current == null ? "" : digest(current);
        if (backup != null) {
            if (old.isEmpty() || !old.equals(digest(backup))) throw new IOException("Could not verify the preserved copy of " + name);
            if (current == null) {
                String previousName = state.getProperty(PREVIOUS);
                T restored = folder.rename(backup, previousName);
                if (!folder.name(restored).equals(previousName) || !old.equals(digest(restored)))
                    throw new IOException("Could not restore the original filename for " + name);
                actual = old;
            } else if (actual.equals(next) || actual.equals(old)) {
                folder.delete(backup);
            } else {
                throw new IOException("The provider changed " + name + "; the previous copy was retained");
            }
        } else if (!old.isEmpty() && current == null) {
            throw new IOException("Could not locate the previous copy of " + name);
        }
        for (String role : new String[]{"staging", "ready"}) {
            T item = auxiliary(files, role);
            if (item != null) folder.delete(item);
        }
        if (actual.equals(next) || (!old.isEmpty() && actual.equals(old))) state.setProperty("last." + name, actual);
        for (String key : new String[]{TOKEN, NAME, PREVIOUS, OLD, NEXT}) state.remove(key);
        persist.write(state);
    }

    boolean publish(File source, String name) throws IOException {
        return publish(source, name, false);
    }

    // Another package's journal is private. Never adopt or clean up its work.
    static void requireSettled(Collection<String> names) throws IOException {
        for (String name : names) if (name.startsWith("eduke32-write-"))
            throw new IOException("Unfinished save transaction in the selected folder");
    }

    boolean publish(File source, String name, boolean scopedSave) throws IOException {
        recover();
        String next;
        try (InputStream in = new FileInputStream(source)) { next = digest(in); }
        Map<String,T> existing = folder.files();
        if (scopedSave) requireSettled(existing.keySet());
        T previous = find(existing, name);
        if (scopedSave && previous == null && state.containsKey("last." + name))
            throw new IOException("The shared copy of " + name + " is missing; kept the local copy");
        String old = previous == null ? "" : digest(previous);
        if (old.equals(next)) {
            remember(name, next);
            return false;
        }
        if (previous != null) {
            if (!old.equals(state.getProperty("last." + name))) throw new IOException("A different copy of " + name + " exists in the selected folder");
            if (!folder.canRename(previous)) throw new IOException("This provider cannot safely replace " + name);
        }

        state.setProperty(TOKEN, UUID.randomUUID().toString());
        state.setProperty(NAME, name);
        state.setProperty(PREVIOUS, previous == null ? "" : folder.name(previous));
        state.setProperty(OLD, old);
        state.setProperty(NEXT, next);
        persist.write(state);
        try {
            T candidate = folder.create(prefix() + "staging.tmp");
            if (!folder.name(candidate).startsWith(prefix() + "staging.")) {
                folder.delete(candidate);
                throw new IOException("This provider changed the temporary document name");
            }
            try (InputStream in = new FileInputStream(source); OutputStream out = folder.write(candidate)) {
                copy(in, out, NativeSaveFiles.LIMIT);
            }
            if (!next.equals(digest(candidate))) throw new IOException("The save changed while being copied");
            if (!folder.canRename(candidate)) throw new IOException("This provider cannot safely publish " + name);
            candidate = folder.rename(candidate, prefix() + "ready.tmp");
            if (!folder.name(candidate).startsWith(prefix() + "ready.") || !next.equals(digest(candidate)))
                throw new IOException("The provider could not verify the staged copy of " + name);

            Map<String,T> currentFiles = folder.files();
            if (scopedSave) {
                String own = prefix();
                for (String entry : currentFiles.keySet())
                    if (entry.startsWith("eduke32-write-") && !entry.startsWith(own))
                        throw new IOException("Another package is publishing a document");
            }
            T current = find(currentFiles, name);
            if (current != null ? !old.equals(digest(current)) : !old.isEmpty())
                throw new IOException("The selected folder changed while copying " + name);
            if (current != null) {
                T backup = folder.rename(current, prefix() + "previous.tmp");
                if (!folder.name(backup).startsWith(prefix() + "previous.") || !old.equals(digest(backup)))
                    throw new IOException("The provider could not preserve the previous copy of " + name);
            }

            T published = folder.rename(candidate, name);
            if (!folder.name(published).equals(name) || !next.equals(digest(published))) {
                folder.delete(published); // Only the just-created copy, while the original is preserved.
                throw new IOException("The provider could not publish " + name + " with its original filename");
            }
        } catch (IOException | RuntimeException failure) {
            try { recover(); }
            catch (IOException | RuntimeException recovery) { failure.addSuppressed(recovery); }
            throw failure;
        }
        recover();
        return true;
    }
}
