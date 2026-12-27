"""Regression contract: old direct folder markers cannot block SAF profiles."""
from pathlib import Path
import re
source=(Path(__file__).resolve().parents[1]/"app/src/main/java/com/codex/eduke32/SaveFolderSync.java").read_text(encoding="utf-8")
guard='if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT && DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)'
assert source.count(guard)==3
assert 'if(DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)' not in source
assert 'if(location.isEmpty())throw new IllegalStateException("No scoped save profile bound");' in source
assert '(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT||!values.getProperty("profile","").isEmpty())' in source
print("4 SAF storage-mode regression guards verified")
