"""Compile helper parity plus exact generated slider Event with native callback spies.
Pass current generated nblood-gamemenu.cpp and optional shared include dir for sparse proofs.
"""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]; src=Path(sys.argv[1]).read_text(); shared=Path(sys.argv[2]) if len(sys.argv)>2 else root/'source/build/include'
a=src.index('extern CGameMenuItemSliderFloat itemOptionsControlMouseSensitivity;');b=src.index('void CGameMenuItemSliderFloat::Draw(void)',a); identity=src[a:b]; a=b;b=src.index('bool CGameMenuItemSliderFloat::Event(',a);draw=src[a:b];a=b;b=src.index('CGameMenuItemZEdit::CGameMenuItemZEdit()',a);event=src[a:b]
assert draw.count('NBloodSnapMenuSensitivity')==2 and event.count('NBloodSnapMenuSensitivity')==2
assert 'case kMenuEventEnter:\n        if (pCallback)' in event
assert 'fValue = pValue ? *pValue : fValue;' in draw
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='nb-menu-') as d:
 p=Path(d);(p/'identity.inc').write_text(identity);(p/'event.inc').write_text(event)
 for f in ['NBloodMenuChoicesTest.cpp','NBloodSteppedSensitivityEventTest.cpp']:
  exe=p/(Path(f).stem+'.exe');subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/O2','/I'+d,'/I'+str(root/'source/build/include'),'/I'+str(shared),str(Path(__file__).with_name(f)),'/Fe:'+str(exe)],cwd=p,check=True);subprocess.run([str(exe)],check=True)
