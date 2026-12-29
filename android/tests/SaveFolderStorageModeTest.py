"""Regression contracts for SAF profile selection and snapshot restore."""
from pathlib import Path
java=Path(__file__).resolve().parents[1]/"app/src/main/java/com/codex/eduke32"
source=(java/"SaveFolderSync.java").read_text(encoding="utf-8")
launcher=(java/"LauncherActivity.java").read_text(encoding="utf-8")
guard='if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT && DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)'
assert source.count(guard)==3
assert 'if(DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)' not in source
assert 'if(location.isEmpty())throw new IllegalStateException("No scoped save profile bound");' in source
assert '(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT||!values.getProperty("profile","").isEmpty())' in source
assert 'restore(c,game.id,true);' in source and 'restore(c,preset,false);' in source
assert source.index('if(missingOnly && target.exists())continue;') < source.index('atomic.startWrite();')
assert 'if(n.matches("nblood-(blood|cryptic)-0[0-9][.]sav"))return GamePreset.NBLOOD.id.equals(preset);' in source
assert 'plan.game==GamePreset.NBLOOD || plan.addon.id.equals("original")' in launcher
print("SAF storage mode, campaign backup names and missing-only recovery guards verified")
