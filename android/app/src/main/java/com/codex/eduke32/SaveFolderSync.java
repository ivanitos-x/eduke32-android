package com.codex.eduke32;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.FileObserver;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.AtomicFile;
import java.io.*;
import java.nio.channels.FileLock;
import java.util.*;
import java.util.concurrent.*;

/** Copies ordinary game saves between the active private profile and its SAF folder. */
final class SaveFolderSync {
    private static final ScheduledExecutorService worker = Executors.newSingleThreadScheduledExecutor();
    private static final String SAVE_ROOT = "saves";
    private static final String PREVIOUS_SAVE_ROOT = "eduke32-saves";
    private static final String SESSION_OPEN = "session.open";
    // The class monitor orders start/flush only. Observer callbacks never acquire
    // it or the provider lock. Never wait for provider work inside events.
    private static final Object events = new Object();
    private static final Object io = new Object();
    private static final Object warnings = new Object();
    private static FileObserver observer;
    private static ScheduledFuture<?> pending;
    private static Binding active;
    private static String lastWarning;

    private static final class Binding {
        final Context app;
        final GamePreset game;
        final Uri selected, grant, root;
        final File profile;
        final String addon;

        Binding(Context context, GamePreset game, Uri selected, File profile) throws IOException {
            app = context.getApplicationContext();
            this.game = game;
            this.selected = selected;
            this.profile = profile.getCanonicalFile();
            File base = new File(app.getFilesDir(), ".config/eduke32/saf-profiles/" + game.id).getCanonicalFile();
            if (!this.profile.getPath().startsWith(base.getPath() + File.separator)) throw new IOException("Invalid save profile");
            addon = NativeSaveFiles.addon(game, this.profile);
            Uri access = SafReadTree.grantFor(app, selected);
            for (android.content.UriPermission candidate : app.getContentResolver().getPersistedUriPermissions()) {
                if (candidate.isReadPermission() && candidate.isWritePermission() && SafReadTree.covers(candidate.getUri(), selected)) {
                    access = candidate.getUri();
                    if (access.equals(selected)) break;
                }
            }
            if (access == null) throw new IOException("Select the game folder again to restore access");
            grant = access;
            root = DocumentsContract.buildDocumentUriUsingTree(grant, DocumentsContract.getTreeDocumentId(selected));
        }

        // A pending rename and its hashes are valid only in the folder where it started.
        AtomicFile stateFile() { return new AtomicFile(new File(profile, "android-saves-sync.properties")); }
        Properties readState() throws IOException {
            Properties state = new Properties();
            try (FileInputStream in = stateFile().openRead()) { state.load(in); }
            catch (FileNotFoundException missing) {
                Properties previous = new Properties();
                try (FileInputStream in = new FileInputStream(new File(profile, "android-save-sync.properties"))) {
                    previous.load(in);
                    if ("true".equals(previous.getProperty("legacy-recovered"))) state.setProperty("legacy-recovered", "true");
                } catch (FileNotFoundException firstUse) { /* Neither layout has a record. */ }
            }
            return state;
        }

        void writeState(Properties state) throws IOException {
            AtomicFile file = stateFile();
            FileOutputStream out = file.startWrite();
            try {
                state.store(out, "SAF save copy state");
                out.getFD().sync();
                file.finishWrite(out);
            } catch (IOException | RuntimeException error) {
                file.failWrite(out);
                throw error;
            }
            if (!state.equals(readState())) throw new IOException("Could not persist the save transaction");
        }
    }

    private static final class Entry {
        final Uri uri;
        final String name;
        final boolean directory;
        final int flags;

        Entry(Uri uri, Cursor row, int column) {
            this.uri = uri;
            name = row.getString(column);
            directory = Document.MIME_TYPE_DIR.equals(row.getString(column + 1));
            flags = row.getInt(column + 2);
        }
    }

    private static final String[] INFO = {Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE, Document.COLUMN_FLAGS};

    static final class Documents implements SaveDocumentWriter.Folder<Uri> {
        final ContentResolver resolver;
        final Uri tree, directory;

        Documents(Binding binding, Uri directory) {
            this(binding.app, binding.grant, directory);
        }

        Documents(Context context, Uri tree, Uri directory) {
            resolver = context.getContentResolver();
            this.tree = tree;
            this.directory = directory;
        }

        List<Entry> children() throws IOException {
            Uri list = DocumentsContract.buildChildDocumentsUriUsingTree(tree, DocumentsContract.getDocumentId(directory));
            String[] columns = {Document.COLUMN_DOCUMENT_ID, INFO[0], INFO[1], INFO[2]};
            List<Entry> children = new ArrayList<>();
            try (Cursor rows = resolver.query(list, columns, null, null, null)) {
                if (rows == null) throw new IOException("Cannot list the selected save folder");
                Set<String> ids = new HashSet<>();
                while (rows.moveToNext()) {
                    String id = rows.getString(0);
                    if (id == null || !ids.add(id)) continue;
                    Entry entry = new Entry(DocumentsContract.buildDocumentUriUsingTree(tree, id), rows, 1);
                    if (entry.name != null) children.add(entry);
                }
            }
            return children;
        }

        Entry info(Uri file) throws IOException {
            try (Cursor rows = resolver.query(file, INFO, null, null, null)) {
                if (rows == null || !rows.moveToFirst() || rows.isNull(0)) throw new IOException("Cannot read the save document name");
                return new Entry(file, rows, 0);
            }
        }

        Uri childDirectory(String name, boolean create) throws IOException {
            Entry match = null;
            for (Entry child : children()) {
                if (!name.equalsIgnoreCase(child.name)) continue;
                if (match != null || !child.directory) throw new IOException("Cannot use " + name + " as the save folder");
                match = child;
            }
            if (match != null) return match.uri;
            if (!create) return null;
            Uri child = DocumentsContract.createDocument(resolver, directory, Document.MIME_TYPE_DIR, name);
            if (child == null || !name.equals(info(child).name)) throw new IOException("The provider could not create the " + name + " folder");
            return child;
        }

        @Override public Map<String,Uri> files() throws IOException {
            Map<String,Uri> files = new LinkedHashMap<>();
            for (Entry child : children()) if (!child.directory && files.put(child.name, child.uri) != null)
                throw new IOException("Duplicate document name: " + child.name);
            return files;
        }

        @Override public String name(Uri file) throws IOException { return info(file).name; }
        @Override public boolean canRename(Uri file) throws IOException {
            return (info(file).flags & Document.FLAG_SUPPORTS_RENAME) != 0;
        }
        @Override public Uri create(String name) throws IOException {
            Uri file = DocumentsContract.createDocument(resolver, directory, "application/octet-stream", name);
            if (file == null) throw new IOException("Cannot create a temporary save document");
            return file;
        }
        @Override public Uri rename(Uri file, String name) throws IOException {
            Uri renamed = DocumentsContract.renameDocument(resolver, file, name);
            if (renamed == null) throw new IOException("The selected provider cannot rename " + name);
            return renamed;
        }
        @Override public InputStream read(Uri file) throws IOException {
            InputStream in = resolver.openInputStream(file);
            if (in == null) throw new IOException("Cannot read a save document");
            return in;
        }
        @Override public OutputStream write(Uri file) throws IOException {
            OutputStream out = resolver.openOutputStream(file, "wt");
            if (out == null) throw new IOException("Cannot write a save document");
            return out;
        }
        @Override public void delete(Uri file) throws IOException {
            if (!DocumentsContract.deleteDocument(resolver, file)) throw new IOException("Cannot remove a temporary save document");
        }
    }

    private static Documents storage(Binding binding, String folder, boolean create) throws IOException {
        Uri root = new Documents(binding, binding.root).childDirectory(folder, create);
        if (root == null) return null;
        Uri game = new Documents(binding, root).childDirectory(binding.game.id, create);
        if (game == null) return null;
        if (!binding.addon.isEmpty()) game = new Documents(binding, game).childDirectory(binding.addon, create);
        return game == null ? null : new Documents(binding, game);
    }

    static void prepareScoped(Context context, GamePreset game, Uri selected, File profile, boolean importRoot) throws IOException {
        synchronized (io) {
            prepareLocked(context, game, selected, profile, importRoot);
        }
    }

    private static void prepareLocked(Context context, GamePreset game, Uri selected, File profile, boolean importRoot) throws IOException {
        Binding binding = new Binding(context, game, selected, profile);
        if (!profile.isDirectory() && !profile.mkdirs()) throw new IOException("Cannot create the save profile");
        boolean canonicalReady = false;
        try (RandomAccessFile lock = profileLock(binding); FileLock ignored = lock.getChannel().lock()) {
            Properties state = binding.readState();
            Documents target = storage(binding, SAVE_ROOT, false);
            // A pending publication from a previous build is evidence of an
            // interrupted local write even if that build had no session marker.
            if(state.containsKey("pending.token"))state.setProperty(SESSION_OPEN,"true");
            if (target != null) new SaveDocumentWriter<>(target, state, binding::writeState).recover();
            Map<String,File> local = localSaves(binding);
            if (target == null) {
                if(state.containsKey("pending.token"))throw new IOException("Shared save folder is missing; retained pending transaction");
                for(String name:local.keySet())if(state.containsKey("last."+name))
                    throw new IOException("Shared save folder is missing; retained local "+name);
            }
            Set<String> occupied = new HashSet<>(local.keySet());
            File staging = File.createTempFile("eduke-progress-", ".tmp", binding.app.getCacheDir());
            try {
                if (target != null) importRaw(binding, target, staging, occupied, state);
                canonicalReady = true;
                // Once a slot has a canonical baseline, old backups cannot
                // resurrect it if the user intentionally removed that copy.
                for(String key:state.stringPropertyNames())if(key.startsWith("last."))occupied.add(key.substring(5));
                if (!"true".equals(state.getProperty("previous-root-recovered"))) {
                    Documents previous = storage(binding, PREVIOUS_SAVE_ROOT, false);
                    if (previous != null) importRaw(binding, previous, staging, occupied, null);
                    state.setProperty("previous-root-recovered", "true");
                }
                boolean firstRecovery = !"true".equals(state.getProperty("legacy-recovered"));
                boolean shadowReview = game == GamePreset.SHADOWWARRIOR && !"true".equals(state.getProperty("shadow-slot-review"));
                if (firstRecovery || shadowReview) {
                    Documents source = new Documents(binding, binding.root);
                    if (firstRecovery && importRoot) {
                        if (game == GamePreset.NBLOOD) {
                            Uri oldBlood = source.childDirectory("nblood-android", false);
                            if (oldBlood != null) importRaw(binding, new Documents(binding, oldBlood), staging, occupied, null);
                        }
                        importRaw(binding, source, staging, occupied, null);
                    }
                    recoverArchives(binding, source, staging, occupied, shadowReview ? privateShadow(binding, importRoot) : null);
                    state.setProperty("legacy-recovered", "true");
                    if (shadowReview) state.setProperty("shadow-slot-review", "true");
                }
                binding.writeState(state);
            } finally { staging.delete(); }
        } catch (IOException | RuntimeException error) {
            warn(binding.app, error);
            // A canonical conflict must not silently launch a stale private
            // copy. Optional historical recovery remains best-effort.
            if(!canonicalReady)throw new IOException("Cannot synchronize current saves: "+error.getMessage(),error);
        }
    }

    private static RandomAccessFile profileLock(Binding binding) throws FileNotFoundException {
        return new RandomAccessFile(new File(binding.profile, "android-save-sync.lock"), "rw");
    }

    private static List<File> files(File dir, GamePreset game) throws IOException {
        List<File> result = new ArrayList<>();
        File[] entries = dir.listFiles();
        if (entries == null) return result;
        File root = dir.getCanonicalFile();
        for (File file : entries) if (file.isFile() && NativeSaveFiles.allowed(game, file.getName())) {
            if (!root.equals(file.getCanonicalFile().getParentFile()) || !file.getCanonicalFile().getName().equals(file.getName()))
                throw new IOException("A save file points outside its own path");
            result.add(file);
        }
        return result;
    }

    private static Map<String,File> localSaves(Binding binding) throws IOException {
        Map<String,File> result = new TreeMap<>();
        for (File file : files(binding.profile, binding.game)) {
            String name = NativeSaveFiles.checkedName(binding.game, file.getName(), file);
            if (name == null) continue;
            File prior = result.get(name);
            if (prior == null || file.getName().equals(name)) result.put(name, file);
            else if (!prior.getName().equals(name)) throw new IOException("Multiple local files match " + name);
        }
        return result;
    }

    private static boolean importMissing(Binding binding, String name, File source, Set<String> occupied) throws IOException {
        if (occupied.contains(name)) return false;
        File target = new File(binding.profile, name);
        if (target.exists()) return false;
        AtomicFile atomic = new AtomicFile(target);
        FileOutputStream out = atomic.startWrite();
        try (InputStream in = new FileInputStream(source)) {
            SaveDocumentWriter.copy(in, out, NativeSaveFiles.LIMIT);
            out.getFD().sync();
            atomic.finishWrite(out);
        } catch (IOException | RuntimeException error) {
            atomic.failWrite(out);
            throw error;
        }
        if (!target.isFile() || target.length() != source.length()) throw new IOException("Could not recover " + name);
        occupied.add(name);
        return true;
    }

    private static String fileDigest(File file) throws IOException {
        try (InputStream in = new FileInputStream(file)) { return SaveDocumentWriter.digest(in); }
    }

    // Only the canonical saves/<game>/<addon> entry can advance a known clean cache.
    // The caller owns the profile lock, before the engine starts.
    private static void refreshSynced(GamePreset game,File local, File staging, String name, Properties state) throws IOException {
        String key = "last." + name;
        String shared = fileDigest(staging);
        String baseline = state.getProperty(key);
        String current = fileDigest(local);
        if (shared.equals(baseline)) return; // Known local changes are pending publication.
        if (!shared.equals(current)) {
            if (!current.equals(baseline)) {
                // Before native startup, a legacy/non-open private CFG is a
                // working cache, not a separately authoritative configuration.
                // The shared copy was already validated and read twice. Native
                // progress slots and interrupted local session writes are not caches.
                if(!NativeSaveFiles.configuration(game,name))
                    throw new IOException("Different local and shared progress slot "+name+"; both retained");
                if("true".equals(state.getProperty(SESSION_OPEN)))
                    throw new IOException("Interrupted session has a different local configuration "+name+"; both retained");
            }
            try (FileOutputStream out = new FileOutputStream(staging, true)) { out.getFD().sync(); }
            try { android.system.Os.rename(staging.getPath(), local.getPath()); }
            catch (android.system.ErrnoException error) { throw new IOException("Cannot refresh " + name, error); }
            if(!shared.equals(fileDigest(local)))throw new IOException("Could not verify refreshed "+name);
        }
        state.setProperty(key, shared);
    }

    private static void importRaw(Binding binding, Documents from, File staging, Set<String> occupied, Properties state) throws IOException {
        Map<String,Uri> documents = from.files();
        if (state != null) SaveDocumentWriter.requireSettled(documents.keySet());
        Map<String,File> local = state == null ? Collections.emptyMap() : localSaves(binding);
        if(state!=null)for(String name:local.keySet())
            if(state.containsKey("last."+name)&&ScopedBackupPolicy.currentFile(documents,name)==null)
                throw new IOException("Shared copy of "+name+" is missing; local copy retained");
        Set<String> names = new HashSet<>();
        for (String name : documents.keySet()) {
            String lower = NativeSaveFiles.name(name);
            if (NativeSaveFiles.allowed(binding.game, lower) && !names.add(lower))
                throw new IOException("Multiple save documents match " + lower);
        }
        for (Map.Entry<String,Uri> file : documents.entrySet()) {
            String name = file.getKey();
            String key = NativeSaveFiles.name(name);
            if (!NativeSaveFiles.allowed(binding.game, name) || (state == null && occupied.contains(key))) continue;
            try (InputStream in = from.read(file.getValue()); OutputStream out = new FileOutputStream(staging)) {
                SaveDocumentWriter.copy(in, out, NativeSaveFiles.LIMIT);
            }
            String checked = NativeSaveFiles.checkedName(binding.game, name, staging);
            if(state!=null) {
                if(checked==null) {
                    // An unrelated damaged slot (or zero-byte CFG) is retained
                    // untouched, not a reason to prevent all game launches.
                    // Never advance a known baseline or overwrite valid local data.
                    if(local.containsKey(key)||state.containsKey("last."+key))
                        throw new IOException("Invalid shared save or CFG with a local/baseline copy: "+name);
                    continue;
                }
                Map<String,Uri> latest=from.files();
                SaveDocumentWriter.requireSettled(latest.keySet());
                Uri same=ScopedBackupPolicy.currentFile(latest,name);
                if(same==null)throw new IOException("Shared copy of "+name+" disappeared while reading");
                String shared=fileDigest(staging);
                try(InputStream in=from.read(same)) {
                    if(!shared.equals(SaveDocumentWriter.digest(in)))
                        throw new IOException("Shared copy of "+name+" changed while reading");
                }
                SaveDocumentWriter.requireSettled(from.files().keySet());
                if(checked.equals(key)&&local.containsKey(checked)) {
                    refreshSynced(binding.game,local.get(checked),staging,checked,state);
                    binding.writeState(state);
                    continue;
                }
            }
            if (checked != null && importMissing(binding, checked, staging, occupied) && state != null && key.equals(checked)) {
                state.setProperty("last."+checked,fileDigest(staging));
                binding.writeState(state);
            }
        }
    }

    private static Map<String,File> privateShadow(Binding binding, boolean original) throws IOException {
        Map<String,File> slots = new TreeMap<>();
        if (!"com.android.externalstorage.documents".equals(binding.selected.getAuthority())) return slots;
        File prior = DirectGameStorage.selected(binding.app, binding.game);
        if (prior == null || !Objects.equals(LegacySafPath.documentId(prior.getPath()), DocumentsContract.getTreeDocumentId(binding.selected))) return slots;
        File old = new File(binding.app.getFilesDir(), ".config/eduke32/presets/shadowwarrior");
        if (!original) old = new File(old, "addons/" + binding.addon);
        for (File source : files(old, binding.game)) {
            String name = NativeSaveFiles.checkedName(binding.game, source.getName(), source);
            if (name != null) {
                File previous = slots.get(name);
                if (previous == null || source.lastModified() > previous.lastModified()) slots.put(name, source);
            }
        }
        return slots;
    }

    private static void recoverArchives(Binding binding, Documents root, File stagedZip, Set<String> occupied,
                                        Map<String,File> privateSlots) throws IOException {
        Map<String,Uri> archives = new TreeMap<>(Comparator.comparingLong(NativeSaveFiles::archiveTime)
                .thenComparing(Comparator.naturalOrder()).reversed());
        boolean review = privateSlots != null;
        Set<String> considered = review ? new HashSet<>() : occupied;
        List<String> conflicts = new ArrayList<>();
        for (String folder : NativeSaveFiles.legacyFolders(binding.game, binding.profile, binding.addon)) {
            Uri child = root.childDirectory(folder, false);
            if (child == null) continue;
            Map<String,Uri> entries = new Documents(binding, child).files();
            for (String name : entries.keySet()) if (NativeSaveFiles.completedArchive(name, entries.keySet())) archives.putIfAbsent(name, entries.get(name));
        }
        for (Map.Entry<String,Uri> archive : archives.entrySet()) {
            try (InputStream in = root.read(archive.getValue()); OutputStream out = new FileOutputStream(stagedZip)) {
                SaveDocumentWriter.copy(in, out, NativeSaveFiles.LIMIT + 1024 * 1024);
            }
            File entries = new File(binding.app.getCacheDir(), "eduke-recover-" + UUID.randomUUID());
            if (!entries.mkdir()) throw new IOException("Cannot stage legacy saves");
            try {
                Map<String,File> recovered;
                try { recovered = LegacySaveArchive.stage(binding.game, stagedZip, entries, considered); }
                catch (IOException invalid) {
                    DiagnosticApp.stage("Skipped invalid legacy save archive " + archive.getKey() + ": " + invalid.getMessage());
                    continue;
                }
                for (Map.Entry<String,File> file : recovered.entrySet()) {
                    String name = file.getKey();
                    if (!review) {
                        importMissing(binding, name, file.getValue(), occupied);
                        continue;
                    }
                    File previous = privateSlots.remove(name);
                    if (NativeSaveFiles.preferPrivate(previous, NativeSaveFiles.archiveTime(archive.getKey()))) {
                        recoverShadowSlot(binding, name, previous, "old private profile", occupied, conflicts);
                    } else {
                        recoverShadowSlot(binding, name, file.getValue(), archive.getKey(), occupied, conflicts);
                    }
                    considered.add(name);
                }
            } finally {
                File[] local = entries.listFiles();
                if (local != null) for (File file : local) file.delete();
                entries.delete();
            }
        }
        if (review) for (Map.Entry<String,File> entry : privateSlots.entrySet())
            recoverShadowSlot(binding, entry.getKey(), entry.getValue(), "old private profile", occupied, conflicts);
        if (!conflicts.isEmpty()) {
            String message = "Kept current Shadow Warrior saves. Other recovery copies exist for " + String.join(", ", conflicts) + ". See Send log for their sources.";
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> android.widget.Toast.makeText(
                    binding.app, message, android.widget.Toast.LENGTH_LONG).show());
        }
    }

    private static void recoverShadowSlot(Binding binding, String name, File source, String origin, Set<String> occupied,
                                          List<String> conflicts) throws IOException {
        if (importMissing(binding, name, source, occupied) || !name.endsWith(".sav")) return;
        File current = new File(binding.profile, name);
        if (current.isFile()) try (InputStream before = new FileInputStream(current); InputStream candidate = new FileInputStream(source)) {
            if (SaveDocumentWriter.digest(before).equals(SaveDocumentWriter.digest(candidate))) return;
        }
        conflicts.add(name);
        DiagnosticApp.stage("Shadow Warrior " + binding.addon + " recovery candidate: " + name + " from " + origin
                + " (" + source.length() + " bytes). Kept current slot.");
    }

    static synchronized boolean start(Context context, String preset, String tree, String profile) {
        detach();
        if (tree == null || profile == null) return false;
        Binding binding=null;
        boolean introducedMarker=false;
        try {
            binding = new Binding(context, GamePreset.fromId(preset), Uri.parse(tree), new File(profile));
            final Binding watched=binding;
            observer = new FileObserver(binding.profile.getPath(), FileObserver.CLOSE_WRITE | FileObserver.MOVED_TO) {
                @Override public void onEvent(int event, String path) {
                    if (path != null && NativeSaveFiles.allowed(watched.game, path)) schedule(watched);
                }
            };
            observer.startWatching();
            // Called only after the exclusive session START was granted, before
            // SDL enters native code. Persist in the existing profile journal.
            introducedMarker=markSessionOpen(binding);
            synchronized (events) { active = binding; }
            schedule(binding);
            return true;
        } catch (IOException | RuntimeException error) {
            detach();
            // A successfully introduced marker may be cleared only if native
            // was never entered. Preserve a marker from an older interrupted game.
            if(introducedMarker&&binding!=null)try{clearUnstartedMarker(binding);}
            catch(IOException failure){error.addSuppressed(failure);}
            warn(context.getApplicationContext(), error);
            return false;
        }
    }

    private static void schedule(Binding binding) {
        synchronized (events) {
            if (active != binding) return;
            if (pending != null) pending.cancel(false);
            pending = worker.schedule(() -> sync(binding), 800, TimeUnit.MILLISECONDS);
        }
    }

    // Called under the class monitor. Invalidate callbacks before stopping the watch.
    private static Binding detach() {
        Binding binding;
        synchronized (events) {
            binding = active;
            active = null;
            if (pending != null) pending.cancel(false);
            pending = null;
        }
        FileObserver previous = observer;
        observer = null;
        if (previous != null) {
            try { previous.stopWatching(); }
            catch (RuntimeException error) { DiagnosticApp.stage("Save observer stop failed: " + error); }
        }
        return binding;
    }

    static boolean recoverClosed(Context context,GamePreset game,Uri selected,File profile)throws IOException {
        if(GameSession.pid(context)!=0||SessionLeaseClient.localLaunching()||!profile.isDirectory())return false;
        Binding binding=new Binding(context,game,selected,profile);
        synchronized(io){
            if(GameSession.pid(context)!=0||SessionLeaseClient.localLaunching())return false;
            return syncLocked(binding,true)&&GameSession.pid(context)==0&&!SessionLeaseClient.localLaunching();
        }
    }
    static boolean flush() {
        Binding binding;
        synchronized (SaveFolderSync.class) { binding = detach(); }
        // GameActivity kills the process immediately after this returns.
        if (binding != null) synchronized (io) { return syncLocked(binding,true); }
        return false;
    }

    private static void sync(Binding binding) {
        synchronized (io) {
            synchronized (events) {
                if (active != binding) return;
            }
            syncLocked(binding,false);
        }
    }

    private static boolean markSessionOpen(Binding binding)throws IOException {
        synchronized(io){
            try(RandomAccessFile lock=profileLock(binding);FileLock ignored=lock.getChannel().lock()){
                Properties state=binding.readState();
                if("true".equals(state.getProperty(SESSION_OPEN)))return false;
                state.setProperty(SESSION_OPEN,"true");binding.writeState(state);return true;
            }
        }
    }
    private static void clearUnstartedMarker(Binding binding)throws IOException {
        synchronized(io){
            try(RandomAccessFile lock=profileLock(binding);FileLock ignored=lock.getChannel().lock()){
                Properties state=binding.readState();
                if(!state.containsKey("pending.token")){state.remove(SESSION_OPEN);binding.writeState(state);}
            }
        }
    }
    private static boolean finishSynced(Binding binding,Properties state,boolean finalizing)throws IOException {
        if(state.containsKey("pending.token"))return false;
        if(finalizing&&state.remove(SESSION_OPEN)!=null)binding.writeState(state);
        return true;
    }

    private static boolean syncLocked(Binding binding,boolean finalizing) {
        try (RandomAccessFile lock = profileLock(binding); FileLock ignored = lock.getChannel().lock()) {
            Properties state = binding.readState();
            Map<String,File> local = localSaves(binding);
            Documents folder = storage(binding, SAVE_ROOT, !local.isEmpty());
            if (folder == null) return local.isEmpty()&&finishSynced(binding,state,finalizing);
            if(state.containsKey("pending.token"))state.setProperty(SESSION_OPEN,"true");
            SaveDocumentWriter<Uri> writer = new SaveDocumentWriter<>(folder, state, binding::writeState);
            writer.recover();
            SaveDocumentWriter.requireSettled(folder.files().keySet());
            boolean copied = false, failed = false;
            for (Map.Entry<String,File> file : local.entrySet()) {
                try { copied |= writer.publish(file.getValue(), file.getKey(), true); }
                catch (IOException error) {
                    failed = true;
                    warn(binding.app, error);
                    if (state.getProperty("pending.token") != null) break;
                }
            }
            if (copied) DiagnosticApp.stage("Saved game files copied to " + SAVE_ROOT + "/" + binding.game.id);
            if(!failed)SaveDocumentWriter.requireSettled(folder.files().keySet());
            if (!failed) synchronized (warnings) { lastWarning = null; }
            return !failed&&finishSynced(binding,state,finalizing);
        } catch (IOException | RuntimeException error) { warn(binding.app, error); return false; }
    }

    private static void warn(Context app, Exception error) {
        String detail = error.getMessage();
        DiagnosticApp.stage("Save files kept locally; SAF sync: " + error);
        synchronized (warnings) {
            if (Objects.equals(lastWarning, detail)) return;
            lastWarning = detail;
        }
        String action = detail != null && detail.contains("different copy")
                ? "Move the other copy out of the saves folder before retrying."
                : "Check folder access or select a writable on-device folder that supports renaming.";
        new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> android.widget.Toast.makeText(app,
                "Saves kept on this device. " + (detail == null ? "Cannot copy to the game folder." : detail + ".") +
                " " + action, android.widget.Toast.LENGTH_LONG).show());
    }

    static List<File> previousFiles(Context context, GamePreset game) throws IOException { return files(previousRoot(context, game), game); }
    static File previousRoot(Context context, GamePreset game) {
        return new File(context.getFilesDir(), ".config/eduke32" + (game == GamePreset.BLOODCM ? "/presets/bloodcm" : ""));
    }
}
