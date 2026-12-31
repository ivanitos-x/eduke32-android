"""Source-derived Exhumed name adapter test; pass pinned legacy source root and optional cl.exe."""
from pathlib import Path
import sys,subprocess,tempfile
root=Path(__file__).resolve().parents[2]; sys.path.insert(0,str(root/'android'))
from legacy_menu_source import legacy_menu_source
text=legacy_menu_source(Path(sys.argv[1]),'exhumed').decode()
a=text.index('static bool NormalizeSlotName('); b=text.index('\nint RunNewGamePage()',a)
assert 'if (names[slot][0] && !ConfirmPage("OVERWRITE SAVE?"))' in text
assert text.index('!ConfirmPage("OVERWRITE SAVE?")',b)<text.index('!NameSlot(names[slot])',b)<text.index('FILE *fp = fopen(kSaveFileName',b)
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='ex-save-') as d:
 p=Path(d); (p/'adapter.inc').write_text(text[a:b]); exe=p/'test.exe'; cl=sys.argv[2] if len(sys.argv)>2 else 'cl'; subprocess.run([cl,'/nologo','/std:c++17','/EHsc','/O2','/I'+d,str(Path(__file__).with_suffix('.cpp')),'/Fe:'+str(exe)],cwd=p,check=True); subprocess.run([str(exe)],check=True)
