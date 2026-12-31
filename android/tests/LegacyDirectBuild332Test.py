"""Exact Debug331 -> 332 direct Build route proof. No compile/link/file writes.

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

PINS={'cpuid.cpp': ('08456aefd94379948d59af3a15d14bd47b16580f3f6b83c7175a1bd023b2c768',
               '22838ddeb8285d56ada586581898f3fe1ce690ce5172732fa143146cc9b4a7e6',
               '2cd7c5c5570c71ef89939e5c290b57f93f90624d61c1ae18af5b2215f044e6de'),
 'animvpx.cpp': ('6fa13ad166fbd9141d2ffd66abf1916d086ce76bbd66efca37604a0d67dfd289',
                 'f63aed54208c6739d6b3e85f88021ca49b789649c02db38d520350da6a960621',
                 'f63aed54208c6739d6b3e85f88021ca49b789649c02db38d520350da6a960621'),
 'smmalloc.cpp': ('9b31693a2fe2ba21a6958505a117db0ff551d27d9bf7ad3953b30e535f3b4332',
                  'dc2b11568b9ddb6b0e4f9afe9d66fb06b422c34e3542742d225b91ae844eb466',
                  '5f6037032b3175fe5c3a0944b60f953921acf9acc1678bb072fa915c6e887301'),
 'smmalloc_generic.cpp': ('a415327b028a0554fb9bfcd640d6a9c622ea0e5cd01917ad38f43ca5c739ca44',
                          '69b4c1afcc066038a4b06a9c28ca63f15c8948d0103ad5f7e2dcad9943946441',
                          '3298031b53b22fb3795b739ca9567f1f307fa6b4fd95c63d636e76b6af41115f'),
 'smmalloc_tls.cpp': ('c5a5c3d70aa3755c614008417106abb0957aa80e1a2654573a112414a22c59e7',
                      'bbf79ad3f3955da750e8dcd64a4fabb213d647fb0c8697169143a91d1ba0f966',
                      'b5c1cf88484f51534fcb55b7a53f5fb36add7cf53d559e678eb532da17e94e9f')}
RSP={'exhumed': ('bbe8da7fc2be87b5258f0cfddc4187f6a625d0ce93aba147ddb56fe8a32063f6',
             'bcdcfb3c3640a843063d9baa9e4b2e1d0de08a2ae78131a6570862cf39c20eb7'),
 'redneck': ('9d53bff964af466718ab27849d14902a3cf7cbfb6add7bcc1f512d07bc8118d1',
             '273e32a11f83b94b503386c5d6ef791cc488ade2382eb5f65e265bc2600b38f6')}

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
build=root/'android/build'; stage=build/'core-331-combined-legacy'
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

assert len(CURRENT_MAIN_UNITS)==33
checked=0
for game,(rsphash,elfhash) in RSP.items():
    rsp=stage/f'{game}-331.rsp';raw=rsp.read_bytes()
    assert sha(rsp)==rsphash and sha(stage/f'lib{game}.so')==elfhash
    tokens=split_quoted(raw.decode());model=tokens.copy()
    for unit in PINS:
        index,=[i for i,t in enumerate(tokens) if Path(t).name==unit+'.o']
        assert norm(tokens[index])==norm(old[unit])
        model[index]=current[unit].as_posix()
    assert len(model)==len(tokens) and sum(a!=b for a,b in zip(model,tokens))==5
    opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=build/'core-327-combined-legacy',check_files=True)
    result=validate_plan(game,model,rows,libs,**opts)
    assert result['current_direct_units']==33;checked+=1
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
    links={'redneck':'4ce032d300845dbe3e20cf0a95d1a99a7fdc7915bdb46f4a301dcfa9c383dc67',
           'exhumed':'d2467fec500a57ee0500b4046169eecf49438ae9b21292ba1d2a5c92e76f7ab4'}
    for game,h in links.items():
        result=link_proof/f'lib{game}-candidate.so';prior=stage/f'lib{game}.so'
        assert sha(result)==h and dynamic(result)==dynamic(prior) and needed(result)==needed(prior)
        print('PASS candidate linked ABI and NEEDED',game,h)
print(f'PASS {checked} exact331 prospective route/rejection checks; 33 direct units; zero files modified')
