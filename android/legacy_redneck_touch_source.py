"""Reproduce the RR touch config/input sources without rewriting reference archives."""
from pathlib import Path
import argparse,hashlib,subprocess
from legacy_menu_source import menu_hunks,normalized,patch_order,legacy_menu_source

BASE_CONFIG='1b1ed4a9d364449bef59852d16b46162b1d1912648f8ce314a587780aaa0a1a2'
ARCHIVE_CONFIG='3bfeef2ad4bf6c7adfb79fefcdf3579055676237feab3e2be8b2f938792235c2'
ARCHIVE_INPUT='3ebf52d4a2f7f76f573a351a1f8c5ede0381e0d3622e026a91b9466577303c4f'
CONFIG='5b3e8854a549a674faaf270f71ae70c5f875dd17db655b49d2fde9578db0a149'
INPUT='5e5eced5baa2065aa06e75b4f7ba604638dcd3f6f89e0ab3676943980f50e64d'
sha=lambda b:hashlib.sha256(b).hexdigest()
def unique_replace(data,old,new):
    if data.count(old)!=1:raise ValueError('Pinned RR config LUT context changed')
    return data.replace(old,new)
def apply(data,name,patches):
    contents=normalized(data).splitlines(keepends=True)
    for patch in patches:
        delta=0
        for start,old,new in menu_hunks(patch.read_bytes(),'rr',name):
            preferred=max(0,start-1)+delta
            if contents[preferred:preferred+len(old)]==old:offset=preferred
            else:
                hits=[i for i in range(len(contents)-len(old)+1) if contents[i:i+len(old)]==old]
                if len(hits)!=1:raise ValueError('Ambiguous RR input/config patch context: '+str(patch))
                offset=hits[0]
            contents[offset:offset+len(old)]=new;delta=offset-max(0,start-1)+len(new)-len(old)
    return b''.join(contents)
def config_source(reference,android):
    raw=(reference/'rr/src/config.cpp').read_bytes()
    if sha(raw)!=BASE_CONFIG:raise ValueError('Pinned RR config reference changed')
    data=normalized(raw)
    data=unique_replace(data,b'for (; sctokeylut[match].key; match++)',b'for (; match < ARRAY_SSIZE(sctokeylut); ++match)')
    data=unique_replace(data,b'sctokeylut[match].key ? sctokeylut[match].key : "<?>"',b'match < ARRAY_SSIZE(sctokeylut) ? sctokeylut[match].key : "<?>"')
    if sha(data)!=ARCHIVE_CONFIG:raise ValueError('RR config307 baseline replay changed')
    result=apply(data,'config.cpp',[android/'rednukem-touch-settings-config.patch'])
    if sha(result)!=CONFIG:raise ValueError('RR config337 output changed')
    return result
def input_source(android,data=None):
    if data is None:data=(android/'migration-0.12/redneck-shared-input.cpp').read_bytes()
    return apply(data,'in_android.cpp',[android/name for name in patch_order(android,'rebuild-rednukem-menus.ps1')])
def current_input(android):
    data=input_source(android)
    if sha(data)!=INPUT:raise ValueError('RR input343 output changed: '+sha(data))
    shared=android.parent/'source/build/include/android_duke_sdl_input.inc'
    if sha(normalized(shared.read_bytes()))!='7c3656f57ecb88991e54778ba2fdfa0a0e3914e7f20715baf8c20c42264d701a':
        raise ValueError('Revalidate shared Duke/RR input')
    return data

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--reference',required=True,type=Path);parser.add_argument('--stage',type=Path);args=parser.parse_args();android=Path(__file__).resolve().parent
    prior=subprocess.check_output(['git','show','0122fd630:android/migration-0.12/redneck-shared-input.cpp'],cwd=android.parent)
    if sha(input_source(android,prior))!=ARCHIVE_INPUT:raise ValueError('RR input334 baseline replay changed')
    cfg=config_source(args.reference,android);inp=current_input(android);menu=legacy_menu_source(args.reference,'redneck',android)
    for n,b in [('redneck-config.cpp',cfg),('in_android.cpp',inp),('menus.cpp',menu)]:
        print(n,len(b),sha(b))
        if args.stage is not None:
            args.stage.mkdir(parents=True,exist_ok=True); target=args.stage/n
            if target.exists():raise ValueError('Refusing existing stage output '+str(target))
            target.write_bytes(b)
if __name__=='__main__':main()
