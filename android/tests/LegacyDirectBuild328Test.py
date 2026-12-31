"""Exact Debug327 -> 328 direct Build route proof. No compile/link/file writes.

Run with main root and original D: checkout as arguments. Historical pins are
intentional: this certifies the four approved migration substitutions, not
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
    source_path, object_from_row, compile_output, CURRENT_MAIN_UNITS)

PINS={
 'hightile.cpp':('e43cd6c78adfe52f7d3d4aed859b95d8810e21c554908afa1fa99dcc38f70174',
    '7e3bb87200756bb188cc515bd0a5442aaa90171358543fa417702bccc5d7460f','f7faccf0be176c735913b8455c70d06ecc9e362b23ea9501ec5b008987138eba'),
 'cache1d.cpp':('2554849e3cfdfba215ddad43bdf9d7e957c79d3bfb3fc368341516c70d45495a',
    '5de68d17e9791c0fe6c4527422dcdca43465495ebe0a5736cee91d22ae6115cb','c458b7961f649ab76b2f43f7945b2d7e8ce2479d7e85ff4d870067b2d322c0ba'),
 '2d.cpp':('3d96c908f2eb567b8d89e69d40a1e8447abef99f2a040fd70c50fb0834201e5c',
    '9d813c5a278c61f2650c9a259c4792c64ebaea151a6e3c89e52a04e1c2c73543','79678afb4a5f5728a05dc93bc5b854a7cbdfd8546978163d1c50d8d681b9e932'),
 'a-c.cpp':('204c094de00d9ff50770670b0ab9eb478719561c3e350d9a296852b9cc4ff788',
    '3a56f18465ac31e2fd4981e7646db77dff43981ca70eb07c7f37aa1b05aa921e','ac765eb79f2d34b875f74b64e20fe48d8a7963422ef5c906bfcfea5fb6880eb8'),
}
RSP={
 'redneck':('e394c9bd0e144939f1a34dcfa61f191a0d043b2fe2f8c3cf608b9c8c5ff2a57e',
    '1ea8310dae50299cbbfdef7d75025beb97e62e937fb67a149291e59720de6856'),
 'exhumed':('0629ddb05f779fb120d0210987748c2db4a1d6774c066dcef4498fa285125c1d',
    'b00ee1d54f6a897ecfc282f87ac090f5c8d06fb06af1a9d4aab78b7b494d3711'),
}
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
        if self.names[i]=='.rodata.str1.1':
            assert d.count(self.source)==1
            return d.replace(self.source,b'<SOURCE>')
        return d
    def normalize_offset(self,i,offset):
        if self.names[i]=='.rodata.str1.1':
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
build=root/'android/build'; stage=build/'core-327-combined-legacy'
cfg=root/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
oldcfg=archive/'android/app/.cxx/Debug/c02qwy6a/arm64-v8a'
rows=json.loads((cfg/'compile_commands.json').read_text());oldrows=json.loads((oldcfg/'compile_commands.json').read_text())
libs=library_dir(cfg/'compile_commands.json')
llvm=build/'shade-sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin'
def row_for(rows,unit):
    row,=[r for r in rows if source_path(r['file'])=='build/src/'+unit
          and '/cmakefiles/main.dir/' in object_from_row(r).casefold()]
    return row
def nm(path,flag):
    output=subprocess.check_output([str(llvm/'llvm-nm.exe'),flag,'--extern-only',str(path)],text=True)
    return sorted(line.split()[-2:] for line in output.splitlines() if line.split())
current={}; old={}
for unit,(srcsha,oldsha,newsha) in PINS.items():
    current_src=root/'source/build/src'/unit
    old_src=archive/'source/build/src'/unit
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

assert len(CURRENT_MAIN_UNITS)==24
checked=0
for game,(rsphash,elfhash) in RSP.items():
    rsp=stage/f'{game}-327.rsp';raw=rsp.read_bytes()
    assert sha(rsp)==rsphash and sha(stage/f'lib{game}.so')==sha(build/'core-327-final-elf'/f'lib{game}.so')==elfhash
    tokens=split_quoted(raw.decode());model=tokens.copy()
    for unit in PINS:
        index,=[i for i,t in enumerate(tokens) if Path(t).name==unit+'.o']
        assert norm(tokens[index])==norm(old[unit])
        model[index]=current[unit].as_posix()
    assert len(model)==len(tokens) and sum(a!=b for a,b in zip(model,tokens))==4
    opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=stage,check_files=True)
    result=validate_plan(game,model,rows,libs,**opts)
    assert result['current_direct_units']==24;checked+=1
    for unit in PINS:
        idx,=[i for i,t in enumerate(model) if Path(t).name==unit+'.o']
        for bad in ([old[unit].as_posix() if i==idx else t for i,t in enumerate(model)],
                    [t for i,t in enumerate(model) if i!=idx],
                    [*model,old[unit].as_posix()]):
            try:validate_plan(game,bad,rows,libs,**opts)
            except ValueError as ex:assert ('stale/ambiguous build/src/'+unit) in str(ex);checked+=1
            else:raise AssertionError('Accepted invalid route '+unit)
    assert rsp.read_bytes()==raw
print(f'PASS {checked} exact327 prospective route/rejection checks; 24 direct units; zero files modified')

