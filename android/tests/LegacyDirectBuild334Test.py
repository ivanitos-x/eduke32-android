"""Exact Debug332 -> 334 direct Build route proof. No compile/link/file writes.

Run with main root and original D: checkout as arguments. Historical pins are
intentional: this certifies the three approved migration substitutions, not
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

PINS={'build/src/loguru.cpp': ('471e46e9cc0b5e7cc4216cfc2952830f9908fc09eabf25e54b05519eb1a7a80b',
                          'a9334b1535b32a666824840c5a79a2fef6457a490516d9fbb610bfa2a55233db',
                          '11f20921e0e4592cfdbe8d63d8164183a4126237f03ef17ccfa49c03799faa8b'),
 'mact/src/control.cpp': ('bb0d4b8108823e3dc66c719394c1bd65666a097adf0cddd057e8a7b04f9a3161',
                          '52a1d3edf519d132ff6b4786c49d76f61a3869e8d77dc248d17c67a1ff1b278e',
                          'c0eff46b882bf516b7d6b76ba0772e88018c9fa15f068b44c67fd7e256e95427'),
 'mact/src/joystick.cpp': ('a5cfcc82e0e3449b33d191339ca2ce6b7e6f70bfe42223dbc7d7ce7f6ddedd33',
                           'd6f30c45661742c41fa4de1abab93eb9ae9579700b7c3d72b18e4e3e89e797c9',
                           '8c7a41bb357954e7514653a6afa5ad9a585c559e128e5b66d1556b5e7919afc6')}
RSP={'exhumed': ('0a02c5a5673af8c22814e6af41677478743f4edb347689878b83e701ca739abd',
             '65088d5b3195e04d1ef038ec3ea802281c8ea6391b8356f9632eb350ce2ea42c'),
 'redneck': ('f75c21a348e5d36361dfffd328ad969faa8dbff408a8bac6c55eecd9b9065f26',
             'ab3f390b7889a49e30dca8aa0abf6a97f5991ac0c4afcec11ee1717fd595a8f5')}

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
build=root/'android/build'; stage=build/'core-332-combined-legacy'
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

# The separately developed cold palette policy changes behavior ownership only.
# Prove its archived adapter was exactly the old main implementation before the
# change, while the three other direct object proofs above remain independent.
palette='build/src/palette.cpp'
palette_src=root/'source'/palette
assert sha(palette_src)=='f6d2d63f63cff55debb62296c6e4dda7dd8bcc17142ae54846d3d5512b2dc73f'
old[palette]=build/'core-311-palette-legacy/palette.cpp.o'
current[palette]=Path(current_main_objects(rows)[palette])
assert sha(old[palette])=='b43fa571950f6bb622fb41f79158c32490e738a6b7ed1d20b92fa2dc1bb28005'
assert sha(current[palette])=='831868d877f310241a3b7548deaca0b8f740c62869a892f925ef9203ed16387a'
for flag in ('--defined-only','--undefined-only'):
    assert nm(current[palette],flag)==nm(old[palette],flag)
a=Elf(old[palette],str(palette_src));b=Elf(current[palette],palette_src.as_posix())
sa=a.sections();sb=b.sections();ra=a.relocations();rb=b.relocations()
assert sa==sb and ra==rb
print('PASS exact old palette route',len(sa),'allocated sections',sum(len(v[-1]) for v in sa.values()),sum(map(len,ra.values())),'relocations; slash spelling only')
assert len(CURRENT_MAIN_UNITS)==37
checked=0
for game,(rsphash,elfhash) in RSP.items():
    rsp=stage/f'{game}-332.rsp';raw=rsp.read_bytes()
    assert sha(rsp)==rsphash and sha(stage/f'lib{game}.so')==elfhash
    tokens=split_quoted(raw.decode());model=tokens.copy()
    for unit in old:
        index,=[i for i,t in enumerate(tokens) if Path(t).name==Path(unit).name+'.o']
        assert norm(tokens[index])==norm(old[unit])
        model[index]=current[unit].as_posix()
    assert len(model)==len(tokens) and sum(a!=b for a,b in zip(model,tokens))==4
    opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=build/'core-332-combined-legacy',check_files=True)
    result=validate_plan(game,model,rows,libs,**opts)
    assert result['current_direct_units']==37;checked+=1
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
    links={'redneck':'6a9c3e95f85b9f1391b82f196ce04a30d374507f96806a9b3761a7264b0e3c8c',
           'exhumed':'d985436061ae3749a5a41639ba7b55ceb03b8f7421e74c55eac02a9fa17624a9'}
    for game,h in links.items():
        result=link_proof/f'lib{game}-candidate.so';prior=stage/f'lib{game}.so'
        assert sha(result)==h and dynamic(result)==dynamic(prior) and needed(result)==needed(prior)
        print('PASS candidate linked ABI and NEEDED',game,h)
print(f'PASS {checked} exact332 prospective route/rejection checks; 37 direct units; zero files modified')
