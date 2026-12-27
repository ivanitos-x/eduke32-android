"""Compare exact pre-extraction and isolated shared-STBTT ARM64 APK/native zip stages."""
from argparse import ArgumentParser
from pathlib import Path
from zipfile import ZipFile
import re
from CodecElfOwnershipTest import CORE,CLIENTS,inspect,require
p=ArgumentParser(description=__doc__)
p.add_argument('baseline',type=Path)
p.add_argument('candidate',type=Path)
p.add_argument('ndk_tools',type=Path)
a=p.parse_args()
names=set(re.findall(r'\b(EdukeFont_\w+)\(', (Path(__file__).resolve().parents[1]/'app/jni/core_stbtt.h').read_text()))
require(len(names)==9,'expected exactly nine CPU font entrypoints')
old=inspect(a.baseline,a.ndk_tools,lambda _:True)
new=inspect(a.candidate,a.ndk_tools,lambda _:True)
for name in (CORE,)+CLIENTS:
    deps,exports,imports=old[name]
    require(not names&(exports|imports),f'{name}: select pre-extraction baseline')
    if name==CORE:
        exports|=names
        # This compiler enables checked memset in the moved font implementation.
        imports.add('__memset_chk@LIBC')
        require(not any('ImGui' in symbol or symbol=='GImGui' for symbol in new[name][2]-old[name][2]),'core imports a client ImGui symbol')
    else:imports|=names
    for label,x,y in zip(('dependencies','exports','imports'),(deps,exports,imports),new[name]):
        require(x==y,f'{name}: unexpected {label} delta {sorted(x^y)[:8]}')
with ZipFile(a.baseline) as before,ZipFile(a.candidate) as after:
    delta=sum(after.getinfo('lib/arm64-v8a/lib'+name+'.so').file_size-before.getinfo('lib/arm64-v8a/lib'+name+'.so').file_size for name in (CORE,)+CLIENTS)
print(f'PASS exact old client ABI and dependencies, 9 shared CPU font imports, no client ImGui state imported by core. Native delta {delta} bytes.')
