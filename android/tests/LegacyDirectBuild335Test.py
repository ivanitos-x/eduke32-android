"""Exact Debug334 -> 335 direct Build route proof. No compile/link/file writes.

Run with main root and original D: checkout as arguments. Historical pins are
intentional: this certifies the five approved migration substitutions, not
arbitrary future source revisions. Future RSPs use LegacyLinkPlanTest.py.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import (validate_plan, split_quoted, library_dir, norm,
    source_path, object_from_row, compile_output, current_main_objects, CURRENT_MAIN_UNITS)

PINS={'audiolib/src/drivers.cpp': ('bf5502c1dfcd9086a3450283b069d46061bd813219b6b3b78190b3ea9cf4a54c',
                              'ef33c4645e062ce2a05223d51d082c2196e04f5467054c3db56bf464c7a66075',
                              '394ed36be894557b4e5048d330d782abd09c641f773db72b64e34047954ff61a'),
 'audiolib/src/fx_man.cpp': ('cd38bc0d85d44ab71c30cf4113fb8f999ccec560c63a96e2c6c4b0e48845da22',
                             '0a8fcbef18feb7404dafb8f2bd6d6a64c7221c1c87b7b28dfa55d2003c4dcebb',
                             'd19bea84c3f351d7a6178ceaf25f8effe084be5f4e42ced1590748d44749a4b1'),
 'audiolib/src/music.cpp': ('6f896ad01704a3ca598543891a4c8bb7eeb3c6be33c2d1b9a982225ad8e7f823',
                            '6b74231ffd7043b49f20d5905377fb4b932ad17f53851c93760b02a58637a9af',
                            '722a06ae231c0d13ee7c821c8fdc2e1da0bb32ccc85e65586711fab81090e933'),
 'audiolib/src/flac.cpp': ('a8f03605de63d6012cf72a2207f4ebbbedb3e9940f29d863c399d98bacc7b81d',
                           '6ef0ed7d611f9ebffefdbeac2fe95cd5f8ef8571bd3cf3009341724b80ad7326',
                           '44980145d1eb221169aa91b3e52a5d96b954f3518963129512b72b0bbc44f2d4'),
 'audiolib/src/xmp.cpp': ('95a2ce8dd3a1a5bdc7fe23e7b2e47e0fc2d6f1da3b03bd9ac7dce01a5299d3d8',
                          'da00c9e6c6732de7202a7ee0f3e8696991497df185a3486679274bcc676e0082',
                          'e5db305f8defdfb5384baa4607ffec72dcc0d120e7f601d7445567a720ce9479')}
RSP={'exhumed': ('dfb9887ec85d98f22b06070b87817bdc8a251736dfc4f22c6744ea819c431115',
             '43727863985a544bdd6f6c3cbfc0aa9e2db0db5d6ee7fa6efd7f834bdaa63981'),
 'redneck': ('9c72f9f47ae5dce80d78ad9dee6f07d3759809476effadc0c3fd5aa9e7ceca78',
             'b682cf93fab68940359f04a0747d728f502bbe16ab9040f9769c45a29a80f39c')}

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def unpack(fmt,b,o=0):return struct.unpack_from('<'+fmt,b,o)
def cstr(b,o):return b[o:b.index(b'\0',o)]
class Elf:
    """ELF64 AArch64 allocated data & relocation semantic comparison."""
    def __init__(self,path,source):
        b=path.read_bytes()
        assert b[:6]==b'\x7fELF\x02\x01' and unpack('H',b,18)[0]==183
        self.source=source.encode()
        off=unpack('Q',b,40)[0]; size,n,strings=unpack('HHH',b,58)
        self.s=[unpack('IIQQQQIIQQ',b,off+i*size) for i in range(n)]
        self.b=b; sn=self.data(strings)
        self.names=[cstr(sn,s[0]).decode() for s in self.s]
        self.alloc=[i for i,s in enumerate(self.s) if s[2]&2]
        assert len({self.names[i] for i in self.alloc})==len(self.alloc)
    def data(self,i):
        s=self.s[i];return self.b[s[4]:s[4]+s[5]] if s[1]!=8 else b''
    def normalized(self,i,d):
        if self.names[i]=='.rodata.str1.1' and self.source in d:
            assert d.count(self.source)==1
            return d.replace(self.source,b'<SOURCE>')
        return d
    def normalize_offset(self,i,offset):
        if self.names[i]=='.rodata.str1.1' and self.source in self.data(i):
            d=self.data(i); p=d.index(self.source); end=p+len(self.source)
            if offset>=end:return offset+len(b'<SOURCE>')-len(self.source)
            assert offset<=p,('inside source path',offset,p,end)
        return offset
    def sections(self):
        result={}
        for i in self.alloc:
            s=self.s[i];d=self.normalized(i,self.data(i))
            result[self.names[i]]=(s[1],s[2],s[8],s[9],s[5] if s[1]==8 else len(d),d)
        return result
    def relocations(self):
        out={}
        for i,s in enumerate(self.s):
            if s[1]!=4 or s[7] not in self.alloc:continue
            target=self.names[s[7]];assert target not in out
            st=s[6];symtab=self.s[st];ss=self.data(symtab[6]);syms=self.data(st)
            rel=[]
            for o in range(0,s[5],s[9]):
                offset,info,add=unpack('QQq',self.data(i),o)
                sym=info>>32;typ=info&0xffffffff
                name,attr,other,shndx,value,size=unpack('IBBHQQ',syms,sym*symtab[9])
                symbol=cstr(ss,name)
                sec=self.names[shndx] if shndx<len(self.s) else f'<{shndx}>'
                if shndx<len(self.s) and sec=='.rodata.str1.1':
                    # Resolve the target string offset even if the assembler
                    # used a named local symbol rather than a section symbol.
                    value=self.normalize_offset(shndx,value+add);add=0;size=0
                rel.append((offset,typ,symbol,attr,other,sec,value,size,add))
            out[target]=sorted(rel)
        return out

root=Path(sys.argv[1]).resolve();archive=Path(sys.argv[2]).resolve()
build=root/'android/build'; stage=build/'core-334-combined-legacy'
cfg=root/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
oldcfg=archive/'android/app/.cxx/Debug/c02qwy6a/arm64-v8a'
rows=json.loads((cfg/'compile_commands.json').read_text());oldrows=json.loads((oldcfg/'compile_commands.json').read_text())
libs=library_dir(cfg/'compile_commands.json')
llvm=build/'shade-sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin'
def row_for(rows,unit):
    row,=[r for r in rows if source_path(r['file'])==unit
          and '/cmakefiles/main.dir/' in object_from_row(r).casefold()]
    return row
def nm(path,flag):
    output=subprocess.check_output([str(llvm/'llvm-nm.exe'),flag,'--extern-only',str(path)],text=True)
    return sorted(line.split()[-2:] for line in output.splitlines() if line.split())
current={}; old={}
for unit,(srcsha,oldsha,newsha) in PINS.items():
    current_src=root/'source'/unit
    old_src=archive/'source'/unit
    assert sha(current_src)==sha(old_src)==srcsha
    r=row_for(rows,unit); rr=row_for(oldrows,unit)
    current[unit]=Path(compile_output(r));old[unit]=Path(compile_output(rr))
    assert sha(current[unit])==newsha and sha(old[unit])==oldsha
    for row in (r,rr):
        tokens=split_quoted(row['command'])
        assert {'--target=aarch64-none-linux-android24','-std=gnu++17','-O2','-funsigned-char',
                '-fno-strict-aliasing','-fexceptions','-fPIC','-DANDROID'}<=set(tokens)
    olddefs={x for x in split_quoted(rr['command']) if x.startswith('-D')}
    newdefs={x for x in split_quoted(r['command']) if x.startswith('-D')}
    assert olddefs-newdefs=={'-DDUKE_DEMO_PROBE=1'}
    assert newdefs-olddefs=={'-DEDUKE_ANDROID_DUKE_FRAME_GATE=1','-DEDUKE_PRIVATE_GL4ES_EXPERIMENT=1',
                            '-DEDUKE_TEST_SHADE_RESUME_60=1'}
    for flag in ('--defined-only','--undefined-only'):
        assert nm(current[unit],flag)==nm(old[unit],flag),unit
    a=Elf(old[unit],old_src.as_posix());b=Elf(current[unit],current_src.as_posix())
    sa=a.sections();sb=b.sections();ra=a.relocations();rb=b.relocations()
    assert sa==sb and ra==rb,unit
    print('PASS',unit,len(sa),'allocated sections',sum(len(v[-1]) for v in sa.values()),
          'bytes',sum(map(len,ra.values())),'relocations; identical external ABI and normalized code/data')

assert len(CURRENT_MAIN_UNITS)==42
checked=0
for game,(rsphash,elfhash) in RSP.items():
    rsp=stage/f'{game}-334.rsp';raw=rsp.read_bytes()
    assert sha(rsp)==rsphash and sha(stage/f'lib{game}.so')==elfhash
    tokens=split_quoted(raw.decode());model=tokens.copy()
    for unit in old:
        index,=[i for i,t in enumerate(tokens) if Path(t).name==Path(unit).name+'.o']
        assert norm(tokens[index])==norm(old[unit])
        model[index]=current[unit].as_posix()
    assert len(model)==len(tokens) and sum(a!=b for a,b in zip(model,tokens))==5
    opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=build/'core-332-combined-legacy',check_files=True)
    result=validate_plan(game,model,rows,libs,**opts)
    assert result['current_direct_units']==42;checked+=1
    for unit in old:
        idx,=[i for i,t in enumerate(model) if Path(t).name==Path(unit).name+'.o']
        for bad in ([old[unit].as_posix() if i==idx else t for i,t in enumerate(model)],
                    [t for i,t in enumerate(model) if i!=idx],
                    [*model,old[unit].as_posix()]):
            try:validate_plan(game,bad,rows,libs,**opts)
            except ValueError as ex:assert ('stale/ambiguous '+unit) in str(ex);checked+=1
            else:raise AssertionError('Accepted invalid route '+unit)
    assert rsp.read_bytes()==raw
if len(sys.argv)>3:
    link_proof=Path(sys.argv[3])
    def dynamic(path):
        result=set()
        output=subprocess.check_output([str(llvm/'llvm-readelf.exe'),'--dyn-syms','--wide',str(path)],text=True)
        import re
        for line in output.splitlines():
            m=re.match(r'^\s*\d+:\s+[0-9a-fA-F]+\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(.*)$',line)
            if m:
                size,typ,bind,vis,ndx,name=m.groups()
                name=re.sub(r' \(\d+\)$','',name.strip())
                if name:result.add((name,typ,bind,vis,ndx=='UND',int(size) if typ in ('OBJECT','TLS') and ndx!='UND' else 0))
        return result
    def needed(path):
        import re
        return set(re.findall(r'NEEDED.*?\[([^]]+)\]',subprocess.check_output([str(llvm/'llvm-readelf.exe'),'--dynamic',str(path)],text=True)))
    links={'redneck':'3525f92c96b3ed097c4bfc8ea3a97d3cbf64d6149069f99eae7b65288cbeabd6',
           'exhumed':'03fb4b3fb7ec669b4bf763d9d03fff7b94841f93dd0d57e41100dc5b2efd9830'}
    for game,h in links.items():
        result=link_proof/f'lib{game}-candidate.so';prior=stage/f'lib{game}.so'
        assert sha(result)==h and dynamic(result)==dynamic(prior) and needed(result)==needed(prior)
        print('PASS candidate linked ABI and NEEDED',game,h)
print(f'PASS {checked} exact334 prospective route/rejection checks; 42 direct units; zero files modified')
