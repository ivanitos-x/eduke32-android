"""Exact Debug330 -> 331 direct Build route proof. No compile/link/file writes.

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

PINS={
 'screentext.cpp':('34750c284fdef609075856f20edbb884c60b0373d9da0417239c7cb8af227155',
    '883905a40a561cf0dba6015ac6073ca97ec591ebfa82d254b4e73c514d1db448','13e3f300c70793ca68e673de70942bf2201a376757fd4ef75b36b889b243ba31'),
 'dxtfilter.cpp':('e358d23064c1d10dc23a828d5ba41ab6d34e84629054b3a834b2e89dfc09ed99',
    '74e2ca4e63f4d095ae3f4eff6529840a3fd1a5d6a36fa2611d88c7ce50360a6d','984092a90931f32bc4e0bac41c0a2c6e6af750de92389f8a751fa2d337d7913e'),
 'mutex.cpp':('be358cd70bbfec2ecd25428f79d4efe9687f19db4e7ef749b9c22ff9d89e9d00',
    '155bc4907527824fb29073d342133262845fcd3e367bcde4a42f860b3c347f0c','2db8fd193ba92d04915c8090257f491a13764dbd6b8e2ff50d4efc78bc975b52'),
}
RSP={
 'redneck':('b481f8d774f5cec227481742300ca99d35e489d416f107613e9ec1f1de6ac532',
    '290d3d8e3c3308b84bf19b2ba7b76878cd9d7be538d7af60d1c6d686ffb36535'),
 'exhumed':('99c11412f933fe1364fcda9527fd383cdcf203907b5beaf1cdc334d5d1bab86c',
    '45491c0125a2c6d5f4bce0617c5e5ee27290a0578c5e42031cf3228922832a32'),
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
build=root/'android/build'; stage=build/'core-330-combined-legacy'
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

assert len(CURRENT_MAIN_UNITS)==28
checked=0
for game,(rsphash,elfhash) in RSP.items():
    rsp=stage/f'{game}-330.rsp';raw=rsp.read_bytes()
    assert sha(rsp)==rsphash and sha(stage/f'lib{game}.so')==elfhash
    tokens=split_quoted(raw.decode());model=tokens.copy()
    for unit in PINS:
        index,=[i for i,t in enumerate(tokens) if Path(t).name==unit+'.o']
        assert norm(tokens[index])==norm(old[unit])
        model[index]=current[unit].as_posix()
    # The separately proven texture-cache candidate is also integrated in
    # 331. Route its exact archived token to the current compile output in
    # this in-memory plan, but keep the three-object ABI proof independent.
    tex,=[i for i,t in enumerate(tokens) if Path(t).name=='texcache.cpp.o']
    assert sha(Path(tokens[tex]))=='36c4c61107d80d67ce2ec5bf6eec60da7b738fa247d323b1de329be9794a82f1'
    model[tex]=Path(current_main_objects(rows)['build/src/texcache.cpp']).as_posix()
    assert len(model)==len(tokens) and sum(a!=b for a,b in zip(model,tokens))==4
    opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=build/'core-327-combined-legacy',check_files=True)
    result=validate_plan(game,model,rows,libs,**opts)
    assert result['current_direct_units']==28;checked+=1
    for unit in PINS:
        idx,=[i for i,t in enumerate(model) if Path(t).name==unit+'.o']
        for bad in ([old[unit].as_posix() if i==idx else t for i,t in enumerate(model)],
                    [t for i,t in enumerate(model) if i!=idx],
                    [*model,old[unit].as_posix()]):
            try:validate_plan(game,bad,rows,libs,**opts)
            except ValueError as ex:assert ('stale/ambiguous build/src/'+unit) in str(ex);checked+=1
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
    links={'redneck':'64516543a53dbb1d09e30e7ca6574b72b8b40c9b5121952dd52f0bb91f4e8fe3',
           'exhumed':'7a55dbbaa37dc210ab4facc953eaf536b03ec7e53ac660b27b6833a2768dfda0'}
    for game,h in links.items():
        result=link_proof/f'lib{game}-candidate.so';prior=stage/f'lib{game}.so'
        assert sha(result)==h and dynamic(result)==dynamic(prior) and needed(result)==needed(prior)
        print('PASS candidate linked ABI and NEEDED',game,h)
print(f'PASS {checked} exact330 prospective route/rejection checks; 28 direct units; zero files modified')


