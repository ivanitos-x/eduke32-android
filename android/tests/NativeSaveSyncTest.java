package com.codex.eduke32;

import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

final class NativeSaveSyncTest {
    static final byte[] FIRST = {1, 2, 3}, SECOND = {4, 5, 6};
    static final String SLOT = "game0.sav";

    static final class PowerLoss extends Error {
        private static final long serialVersionUID = 1;
    }

    static final class Doc {
        String name;
        byte[] bytes;
        boolean canRename = true;
        Doc(String name, byte[] bytes) { this.name = name; this.bytes = bytes.clone(); }
    }

    static final class Provider implements SaveDocumentWriter.Folder<Doc> {
        final List<Doc> docs = new ArrayList<>();
        String publishedName = SLOT;
        boolean interruptedWrite, noRename, refusePublish, refuseRollback, alias, crashAfterPublish, crashAfterRotate;
        int writes, renames;

        @Override public Map<String,Doc> files() {
            Map<String,Doc> result = new HashMap<>();
            for (Doc doc : docs) if (result.put(doc.name, doc) != null) throw new AssertionError("duplicate exact name");
            return result;
        }
        @Override public String name(Doc doc) { return doc.name; }
        @Override public boolean canRename(Doc doc) { return doc.canRename && !noRename; }
        @Override public Doc create(String name) {
            Doc result = new Doc(name + ".bin", new byte[0]);
            docs.add(result);
            return result;
        }
        @Override public InputStream read(Doc doc) { return new ByteArrayInputStream(doc.bytes); }
        @Override public OutputStream write(Doc doc) {
            ++writes;
            return new OutputStream() {
                final ByteArrayOutputStream written = new ByteArrayOutputStream();
                @Override public void write(int b) throws IOException {
                    written.write(b);
                    if (interruptedWrite) throw new IOException("provider write interrupted");
                }
                @Override public void close() { doc.bytes = written.toByteArray(); }
            };
        }
        @Override public Doc rename(Doc doc, String name) throws IOException {
            ++renames;
            boolean publishing = doc.name.contains("-ready.") && name.equals(publishedName);
            boolean rollingBack = doc.name.contains("-previous.") && name.equals(publishedName);
            if ((publishing && refusePublish) || (rollingBack && refuseRollback)) throw new IOException("provider refused rename");
            docs.remove(doc);
            Doc renamed = new Doc(publishing && alias ? "game0 (1).sav" : name, doc.bytes);
            docs.add(renamed); // Document IDs can change after a successful rename.
            if ((publishing && crashAfterPublish) || (name.contains("-previous.") && crashAfterRotate)) throw new PowerLoss();
            return renamed;
        }
        @Override public void delete(Doc file) { assert docs.remove(file); }
        byte[] bytes(String name) { Doc doc = files().get(name); return doc == null ? null : doc.bytes; }
        void assertClean() {
            assert docs.stream().noneMatch(doc -> doc.name.startsWith("eduke32-write-") || doc.name.endsWith(".zip") || doc.name.contains(".complete"));
        }
    }

    static final class Journal {
        final Properties disk = new Properties();
        SaveDocumentWriter<Doc> restart(Provider provider) {
            Properties memory = new Properties();
            memory.putAll(disk);
            return new SaveDocumentWriter<>(provider, memory, state -> { disk.clear(); disk.putAll(state); });
        }
    }

    interface Try { void run() throws IOException; }
    static void fails(Try run) throws IOException {
        try { run.run(); throw new AssertionError("expected a failed provider operation"); }
        catch (IOException expected) { assert expected.getMessage() != null; }
    }

    static void transactions() throws IOException {
        Provider provider = new Provider();
        provider.docs.add(new Doc("sw.grp", FIRST));
        Journal journal = new Journal();
        File local = Files.write(Path.of("local"), FIRST).toFile();
        assert journal.restart(provider).publish(local, SLOT);
        assert !journal.restart(provider).publish(local, SLOT);
        assert provider.writes == 1;
        assert Arrays.equals(provider.bytes(SLOT), FIRST);
        provider.assertClean();

        Files.write(local.toPath(), SECOND);
        provider.interruptedWrite = true;
        fails(() -> journal.restart(provider).publish(local, SLOT));
        provider.interruptedWrite = false;
        provider.noRename = true;
        fails(() -> journal.restart(provider).publish(local, SLOT));
        provider.noRename = false;
        provider.refusePublish = true;
        fails(() -> journal.restart(provider).publish(local, SLOT));
        provider.refusePublish = false;
        provider.alias = true;
        fails(() -> journal.restart(provider).publish(local, SLOT));
        provider.alias = false;
        assert Arrays.equals(provider.bytes(SLOT), FIRST) && provider.bytes("game0 (1).sav") == null;
        provider.assertClean();

        provider.crashAfterRotate = true;
        try { journal.restart(provider).publish(local, SLOT); throw new AssertionError("expected simulated power loss"); }
        catch (PowerLoss expected) { assert provider.bytes(SLOT) == null; }
        provider.crashAfterRotate = false;
        journal.restart(provider).recover();
        assert Arrays.equals(provider.bytes(SLOT), FIRST);
        provider.assertClean();

        provider.refusePublish = provider.refuseRollback = true;
        fails(() -> journal.restart(provider).publish(local, SLOT));
        assert provider.docs.stream().anyMatch(doc -> doc.name.contains("-previous.") && Arrays.equals(doc.bytes, FIRST));
        assert Arrays.equals(Files.readAllBytes(local.toPath()), SECOND);
        provider.refusePublish = provider.refuseRollback = false;
        journal.restart(provider).recover();
        assert Arrays.equals(provider.bytes(SLOT), FIRST);
        provider.assertClean();

        provider.crashAfterPublish = true;
        try { journal.restart(provider).publish(local, SLOT); throw new AssertionError("expected simulated power loss"); }
        catch (PowerLoss expected) { assert Arrays.equals(provider.bytes(SLOT), SECOND); }
        provider.crashAfterPublish = false;
        journal.restart(provider).recover();
        assert !journal.restart(provider).publish(local, SLOT);
        provider.assertClean();

        Files.write(local.toPath(), FIRST);
        assert journal.restart(provider).publish(local, SLOT);
        assert Arrays.equals(provider.bytes(SLOT), FIRST);
        provider.docs.add(new Doc("GAME0.SAV", SECOND));
        int writes = provider.writes;
        fails(() -> journal.restart(provider).publish(local, SLOT));
        assert provider.writes == writes;
        assert Arrays.equals(provider.bytes("sw.grp"), FIRST);
        assert Arrays.equals(provider.bytes("GAME0.SAV"), SECOND);
        assert Arrays.equals(provider.bytes(SLOT), FIRST);
        provider.docs.remove(provider.files().get("GAME0.SAV"));
        fails(() -> new Journal().restart(provider).publish(Files.write(Path.of("other"), SECOND).toFile(), SLOT));
        assert Arrays.equals(provider.bytes(SLOT), FIRST);
        provider.assertClean();
    }

    static byte[] blood(String ini, int slot) {
        CRC32 crc = new CRC32();
        crc.update(Arrays.copyOf(ini.getBytes(StandardCharsets.US_ASCII), 256));
        ByteBuffer data = ByteBuffer.allocate(1500).order(ByteOrder.LITTLE_ENDIAN);
        data.putInt(0x5653424e).putShort((short) 109).putInt((int) crc.getValue());
        data.position(1050);
        data.putShort((short) slot);
        return data.array();
    }

    static byte[] shadow() {
        return ByteBuffer.allocate(400).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 8)
                .putShort((short) 4).putShort((short) 0).putInt(20).array();
    }

    static byte[] duke() {
        ByteBuffer data = ByteBuffer.allocate(500);
        data.put("E32SAVEGAME".getBytes(StandardCharsets.US_ASCII)).put((byte) 1).put((byte) 7).put((byte) 8);
        return data.array();
    }

    static void formats() throws IOException {
        byte[] exhumed = new byte[641];
        exhumed[640] = 15;
        File file = Files.write(Path.of("format"), exhumed).toFile();
        assert NativeSaveFiles.checkedName(GamePreset.EXHUMED, "savgamea.sav", file).equals("savgamea.sav");
        assert NativeSaveFiles.checkedName(GamePreset.SHADOWWARRIOR, SLOT, file) == null;
        Files.write(file.toPath(), shadow());
        assert NativeSaveFiles.checkedName(GamePreset.SHADOWWARRIOR, SLOT, file).equals(SLOT);
        Files.write(file.toPath(), duke());
        for (GamePreset game : List.of(GamePreset.DUKE3D, GamePreset.BLOODCM, GamePreset.REDNECK))
            assert NativeSaveFiles.checkedName(game, "save0000.esv", file).equals("save0000.esv");
        Files.write(file.toPath(), blood("CRYPTIC.INI", 2));
        assert NativeSaveFiles.checkedName(GamePreset.NBLOOD, "game0002.sav", file).equals("nblood-cryptic-02.sav");
        assert NativeSaveFiles.checkedName(GamePreset.NBLOOD, "game0003.sav", file) == null;
        assert NativeSaveFiles.checkedName(GamePreset.NBLOOD, "nblood-blood-02.sav", file) == null;
        assert !NativeSaveFiles.allowed(GamePreset.DUKE3D, "BLOOD.INI");
        assert !NativeSaveFiles.allowed(GamePreset.NBLOOD, "sw.grp");
        assert !NativeSaveFiles.allowed(GamePreset.SHADOWWARRIOR, "rednukem.cfg");
        File wanton = new File("profile/addons/wanton");
        assert NativeSaveFiles.addon(GamePreset.SHADOWWARRIOR, wanton).equals("wanton");
        assert NativeSaveFiles.addon(GamePreset.SHADOWWARRIOR, new File("profile/addons/dragon")).equals("dragon");
        assert NativeSaveFiles.addon(GamePreset.SHADOWWARRIOR, new File("profiles/base")).equals("original");
        assert NativeSaveFiles.legacyFolders(GamePreset.SHADOWWARRIOR, wanton, "wanton").equals(List.of("eduke32-android-shadowwarrior-wanton"));
        assert NativeSaveFiles.legacyFolders(GamePreset.SHADOWWARRIOR, new File("profiles/base"), "original")
                .equals(List.of("eduke32-android-shadowwarrior-base", "eduke32-android-shadowwarrior", "eduke32-android-shadowwarrior-default"));
    }

    static void layoutChange() throws IOException {
        Provider oldFolder = new Provider(), newFolder = new Provider();
        Journal oldJournal = new Journal(), newJournal = new Journal();
        File oldLocal = Files.write(Path.of("old-layout"), FIRST).toFile();
        assert oldJournal.restart(oldFolder).publish(oldLocal, SLOT);
        File newLocal = Files.write(Path.of("new-layout"), SECOND).toFile();
        assert newJournal.restart(newFolder).publish(newLocal, SLOT);
        fails(() -> new Journal().restart(newFolder).publish(oldLocal, SLOT));
        assert !newJournal.restart(newFolder).publish(newLocal, SLOT);
        assert Arrays.equals(oldFolder.bytes(SLOT), FIRST);
        assert Arrays.equals(newFolder.bytes(SLOT), SECOND);
        oldFolder.assertClean();
        newFolder.assertClean();
    }

    static void launcherBackup() throws IOException {
        String name=ScopedBackupPolicy.currentName("presets");
        Provider release=new Provider(), debug=new Provider();
        debug.publishedName=name;
        Journal releaseJournal=new Journal(), debugJournal=new Journal();
        File source=Files.write(Path.of("launcher-metadata"),FIRST).toFile();
        assert releaseJournal.restart(release).publish(source,name);
        assert debugJournal.restart(debug).publish(source,name);
        assert debugJournal.restart(debug).publish(source,ScopedBackupPolicy.currentName("layout"));
        assert !new Journal().restart(debug).publish(source,name); // Matching backup after reinstall and regrant.
        Files.write(source.toPath(),SECOND);
        fails(()->new Journal().restart(debug).publish(source,name)); // Different local data after regrant.
        debug.refusePublish=true;
        fails(()->debugJournal.restart(debug).publish(source,name));
        debug.refusePublish=false;
        debug.crashAfterRotate=true;
        try { debugJournal.restart(debug).publish(source,name); throw new AssertionError("expected simulated power loss"); }
        catch(PowerLoss expected) { assert debug.bytes(name)==null; }
        debug.crashAfterRotate=false;
        debugJournal.restart(debug).recover();
        assert Arrays.equals(debug.bytes(name),FIRST);
        assert debugJournal.restart(debug).publish(source,name);
        assert Arrays.equals(release.bytes(name),FIRST);
        assert debug.files().keySet().equals(Set.of("presets.json","touch-layout.json"));
        debug.assertClean();

        File bat=new File("user.bat");
        StorageText.saveBatch(bat,"eduke32 -usecwd\n");
        StorageText.saveBatch(bat,"eduke32 -nosetup\n");
        assert StorageText.read(bat).equals("eduke32 -nosetup\n");
        assert !new File("BAT Recovery").exists();
    }

    static void zip(File file, Map<String,byte[]> entries) throws IOException {
        try (ZipOutputStream out = new ZipOutputStream(new FileOutputStream(file))) {
            for (Map.Entry<String,byte[]> entry : entries.entrySet()) {
                out.putNextEntry(new ZipEntry(entry.getKey()));
                out.write(entry.getValue());
                out.closeEntry();
            }
        }
    }

    static void archives() throws IOException {
        File stage = Files.createDirectory(Path.of("staging")).toFile();
        String name = "eduke32-state-1798500000000-b9977646-7163-455a-a2db-ececb60101fe.zip";
        assert NativeSaveFiles.completedArchive(name, Set.of(name, name + ".complete.txt"));
        assert NativeSaveFiles.completedArchive(name, Set.of(name, name + ".complete"));
        assert !NativeSaveFiles.completedArchive(name, Set.of(name));
        long archivedAt=NativeSaveFiles.archiveTime(name);
        assert archivedAt==1798500000000L;
        File previous=Files.write(Path.of("previous-wanton"),shadow()).toFile();
        assert previous.setLastModified(archivedAt-5*86400000L);
        assert !NativeSaveFiles.preferPrivate(previous,archivedAt);
        assert previous.setLastModified(archivedAt+3600000L);
        assert NativeSaveFiles.preferPrivate(previous,archivedAt);
        File file = new File(name);
        zip(file, Map.of("game0002.sav", blood("CRYPTIC.INI", 2), "nblood-blood-02.sav", blood("BLOOD.INI", 2),
                "nblood-blood-03.sav", blood("BLOOD.INI", 5), "BLOOD.INI", FIRST));
        assert LegacySaveArchive.stage(GamePreset.NBLOOD, file, stage, Set.of("nblood-blood-02.sav")).keySet().equals(Set.of("nblood-cryptic-02.sav"));
        byte[] nativeSave = blood("BLOOD.INI", 2);
        nativeSave[1499] = 100;
        zip(file, Map.of("game0002.sav", blood("BLOOD.INI", 2), "nblood-blood-02.sav", nativeSave));
        File recovered = LegacySaveArchive.stage(GamePreset.NBLOOD, file, stage, Set.of()).get("nblood-blood-02.sav");
        assert Arrays.equals(Files.readAllBytes(recovered.toPath()), nativeSave);
        zip(file, Map.of("../game0.sav", FIRST));
        fails(() -> LegacySaveArchive.stage(GamePreset.SHADOWWARRIOR, file, stage, Set.of()));
        zip(file, Map.of("voidsw.cfg", FIRST, "VOIDSW.CFG", SECOND));
        fails(() -> LegacySaveArchive.stage(GamePreset.SHADOWWARRIOR, file, stage, Set.of()));
        zip(file, Map.of("game0.sav", shadow()));
        try (RandomAccessFile truncate = new RandomAccessFile(file, "rw")) { truncate.setLength(truncate.length() - 16); }
        fails(() -> LegacySaveArchive.stage(GamePreset.SHADOWWARRIOR, file, stage, Set.of()));
    }

    // Optional native-generated synthetic stream from KlzwParityTest.py.
    static void sharedNativeStream(File file) throws IOException {
        byte[] bytes = Files.readAllBytes(file.toPath());
        assert NativeSaveFiles.checkedName(GamePreset.SHADOWWARRIOR, SLOT, file).equals(SLOT);
        assert NativeSaveFiles.checkedName(GamePreset.NBLOOD, "game0002.sav", file) == null;
        for (String addon : List.of("original", "wanton", "dragon")) {
            File home = new File("profiles/" + addon);
            if (!addon.equals("original")) home = new File("profiles/addons/" + addon);
            assert NativeSaveFiles.addon(GamePreset.SHADOWWARRIOR, home).equals(addon);
            Provider provider = new Provider();
            Journal journal = new Journal();
            assert journal.restart(provider).publish(file, SLOT);
            assert Arrays.equals(bytes, provider.bytes(SLOT));
            assert !journal.restart(provider).publish(file, SLOT);
            assert provider.writes == 1;
            provider.assertClean();
        }
        assert Arrays.equals(bytes, Files.readAllBytes(file.toPath()));
        System.out.println("PASS shared native KLZW stream accepted and copied unchanged by SAF save policy for three SW campaigns");
    }

    public static void main(String[] args) throws IOException {
        if (args.length == 1) sharedNativeStream(new File(args[0]));
        formats();
        archives();
        transactions();
        layoutChange();
        launcherBackup();
        System.out.println("Six preset formats, legacy markers and ZIP validation, ordinary-file restart and provider failure tests passed");
    }
}
