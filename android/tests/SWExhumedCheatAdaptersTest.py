"""Exercise actual shared cheat descriptors and SW/Ex menu adapter source, with native handler spies.
Run in VS Developer environment: python android/tests/SWExhumedCheatAdaptersTest.py [shared-root] [cl.exe].
The Ex adapter is read from its canonical patch, not from archived generated files.
"""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2];here=Path(__file__).resolve().parent
shared=Path(sys.argv[1]) if len(sys.argv)>1 else root
sw=(root/'source/sw/src/menus.cpp').read_text();common=(shared/'android/app/jni/menu_runtime.cpp').read_text();patch=(root/'android/exhumed-cheats.patch').read_text()
def select(text,start,end):
 p=text.index(start);return text[p:text.index(end,p)]
swbody=select(sw,'static constexpr AndroidCheatMask SW_CheatCapabilities','extern "C" void AndroidOpenControlLayout();')
assert 'case SW_OPT_CHEAT_MAP:return SW_CanCheat()?(!automapping?"ON":"OFF"):nullptr;' in sw
assert 'AndroidCheatRows(SW_CheatCapabilities,cheats,ARRAY_SIZE(cheats))' in sw
ex='\n'.join(line[1:] for line in patch.splitlines() if line.startswith('+') and not line.startswith('+++'))
exbody=select(ex,'static constexpr AndroidCheatMask ExhumedCheatCapabilities','            case AndroidMenuItem::Cheats: RunCheatsPage(inLevel);break;')
commonbody=select(common,'namespace\n{\nusing Cheat = AndroidCheat;','const char *AndroidMenuTextureFilterName')
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='cheat-adapters-') as temp:
 p=Path(temp)
 for name,text in [('sw-adapter.inc',swbody),('ex-adapter.inc',exbody),('common-cheats.inc',commonbody)]: (p/name).write_text(text)
 exe=p/'test.exe';cl=sys.argv[2] if len(sys.argv)>2 else 'cl'
 subprocess.run([cl,'/nologo','/std:c++17','/EHsc','/O2','/I'+str(shared/'source/build/include'),'/I'+str(p),str(here/'SWExhumedCheatAdaptersTest.cpp'),'/Fe:'+str(exe)],cwd=p,check=True)
 subprocess.run([str(exe)],cwd=p,check=True)
