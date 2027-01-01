"""Run the native-save validation, ZIP recovery, and provider transaction fixtures."""

from pathlib import Path
import os
import subprocess
import tempfile


test = Path(__file__).with_name('NativeSaveSyncTest.java')
java = test.parents[1] / 'app/src/main/java/com/codex/eduke32'
folder = (java / 'SaveFolderSync.java').read_text(encoding='utf-8')
launch = (java / 'LauncherActivity.java').read_text(encoding='utf-8')
activity = (java / 'GameActivity.java').read_text(encoding='utf-8')
assert 'ZipOutputStream' not in folder and 'application/zip' not in folder
assert 'if (occupied.contains(name)) return false;' in folder and 'if (target.exists()) return false;' in folder
assert 'plan.game==GamePreset.NBLOOD || plan.addon.id.equals("original")' in launch
assert 'getIntent().getStringExtra("saf_tree"),getIntent().getStringExtra("saf_profile")' in activity
assert 'SaveFolderSync.flush();' in activity
assert 'SAVE_ROOT = "saves"' in folder and 'PREVIOUS_SAVE_ROOT = "eduke32-saves"' in folder
assert folder.count('storage(binding, PREVIOUS_SAVE_ROOT, false)') == 1
assert folder.index('importRaw(binding, target, staging, occupied, state)') < folder.index('importRaw(binding, previous, staging, occupied, null)')
assert 'storage(binding, SAVE_ROOT, !local.isEmpty())' in folder
assert 'android-saves-sync.properties' in folder
assert 'previous.getProperty("legacy-recovered")' in folder and 'state.putAll(previous)' not in folder
backup = (java / 'ScopedLauncherBackup.java').read_text(encoding='utf-8')
layout = (java / 'TouchLayoutBackup.java').read_text(encoding='utf-8')
saf = (java / 'SafReadTree.java').read_text(encoding='utf-8')
assert 'validateValues(values);' in backup and 'presetValues(data)' in backup and 'SharedSnapshotPolicy.decide(' in backup
assert 'restoreBytes(bytes,false)' in layout and 'CustomTouchButtons.hasSavedLayout(activity)' in layout
assert 'GameSession.pid(c)!=0' in backup and 'GameSession.pid(activity)!=0' in layout
assert 'activateScopedBackup())showLauncher();' in launch
assert 'ScopedLauncherBackup.store(' not in saf and 'backupBatch(' not in saf
assert 'ScopedLauncherBackup.saveExistingBatRecovery' not in launch
assert 'ScopedBackupPolicy.name(' not in backup
assert 'legacy-recovered' in folder and 'shadow-slot-review' in folder
assert 'NativeSaveFiles.preferPrivate(previous, NativeSaveFiles.archiveTime(archive.getKey()))' in folder
assert 'recoverShadowSlot(binding, name, file.getValue(), archive.getKey(), occupied, conflicts)' in folder

jdk = Path(os.environ['JAVA_HOME']) / 'bin' if 'JAVA_HOME' in os.environ else None
javac = str(jdk / 'javac') if jdk else 'javac'
runtime = str(jdk / 'java') if jdk else 'java'
with tempfile.TemporaryDirectory(prefix='eduke-save-sync-') as temp:
    subprocess.run([javac, '-encoding', 'UTF-8', '-d', temp, str(test), *[
        str(java / f'{name}.java') for name in ('GamePreset', 'NativeSaveFiles', 'LegacySaveArchive', 'SaveDocumentWriter', 'ScopedBackupPolicy', 'StorageText')
    ], str(test.with_name('ScopedBackupPolicyTest.java'))], check=True)
    subprocess.run([runtime, '-ea', '-cp', temp, 'com.codex.eduke32.ScopedBackupPolicyTest'], cwd=temp, check=True)
    subprocess.run([runtime, '-ea', '-cp', temp, 'com.codex.eduke32.NativeSaveSyncTest'], cwd=temp, check=True)
