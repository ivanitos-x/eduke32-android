"""Exact335 -> 336 thin wrapper route proof; read-only actual source/ELF/RSP.

RR/Ex keep local wrapper ownership. Run against the exact335 baseline before
relinking, and provide the isolated candidate proof directory as third argument.
"""
import hashlib,json,struct,subprocess,sys,re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm,source_path,compile_output,object_from_row,current_main_objects,CURRENT_MAIN_UNITS

PINS={'core_sjson_adapter.cpp': ('public-245-combined-cpu',
                            'android/build/combined/cxx',
                            '1d1bf09e39438237e6b8e50fbe56479d5a529ef315c18e4d8d030dc901e023da',
                            'fc2a89f723192fbede54bdf79e15f8a82d9be697ddd9e3677cf1bbf2d4478ecf',
                            '30b99d0aaba93f85a1606fd170c0ed3102a6f160d08aafe9f5a7d8f939d726d8'),
 'core_miniz_adapter.c': ('public-245-combined-cpu',
                          'android/build/combined/cxx',
                          'dbe8c5e4977cef1bb3dda9a9f074e7d5f6fc033f75cc60d4216a3d0345742518',
                          '7a575977cdb1c8d4a7e21763a7472997700fbacea0ad7525dd647141ac06e013',
                          '324e003de5ded7899e0a8ca5b922e131014a31fcc89396713e4b7a7ceaf82681'),
 'core_stbtt_adapter.cpp': ('public-245-combined-cpu',
                            'android/build/combined/cxx',
                            '249fa26ad83f64ea8c4de637bc3ab1fc08a6214283803519ab110fa3f5e2525f',
                            '653f1cecb4bf0da9f3beb41da6ce12da479a5b525132ed6980ac8bca5e0a4d44',
                            '7a7e3b4b7e83e310d5a85b3ce5b64d9120e7a1533db6c25dd80f75758b08cb66'),
 'core_md4_adapter.cpp': ('saf-batch-262',
                          'android/build/config262',
                          '88f466679a6139fde6b489a58508de740d3d2b8a497cce8f3c902cb9b41795aa',
                          'c1648029d169e4e8272ea10a2845ec15ab15d79361ecec74f88342c60d01c23f',
                          '4ee22562dc2b93c0ff8b6d610b28e8544b5451ceecd1abea9be7cb0758737f93')}
RSP={'exhumed': ('ab817961df4fbb02ebc15e7f036de2a8b0f3a9929afdc7c85cac1f5b2589b5aa',
             '19e6973112393ec56d736e6bc8d5252cf84f3df60378241e9d70664cdfdb9159'),
 'redneck': ('fadb3df66004b64a77f57dcf680f0a5ead088dd9dcb8816651f10d3bf2a71bf3',
             '7b96d61f0b43b6c5a7b4b03277156ece856f5b76b939ed0ee5abb3e599157acb')}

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

root=Path(sys.argv[1]).resolve();archive=Path(sys.argv[2]).resolve();proof=Path(sys.argv[3]).resolve()
build=root/'android/build';stage=build/'core-335-combined-legacy';cfg=root/'android/app/.cxx/Debug/431k4g16/arm64-v8a';rows=json.loads((cfg/'compile_commands.json').read_text());libs=library_dir(cfg/'compile_commands.json');llvm=build/'shade-sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin'
def row_for(rows,n):
    row,=[r for r in rows if source_path(r['file'])=='android/app/jni/'+n and '/cmakefiles/main.dir/' in object_from_row(r).casefold()];return row
def nm(path,flag):
    return sorted(line.split()[-2:] for line in subprocess.check_output([str(llvm/'llvm-nm.exe'),flag,'--extern-only',str(path)],text=True).splitlines() if line.split())
def cu(path):
    text=subprocess.check_output([str(llvm/'llvm-dwarfdump.exe'),'--debug-info',str(path)],text=True)
    return norm(re.search(r'DW_AT_name\s+\("([^"]+)"\)',text)[1].replace('\\\\','\\'))
old={};current={};checked=0
base_tokens=split_quoted((stage/'redneck-335.rsp').read_text())
for n,(folder,cfgname,sh,oh,nh) in PINS.items():
    src=root/'android/app/jni'/n;priorroot=archive/'android/build'/folder;oldsrc=priorroot/'android/app/jni'/n
    assert hashlib.sha256(src.read_bytes().replace(b'\r\n',b'\n')).hexdigest()==sh
    assert src.read_bytes().replace(b'\r\n',b'\n')==oldsrc.read_bytes().replace(b'\r\n',b'\n')
    oldname=('main-' if n=='core_md4_adapter.cpp' else '')+n+'.o'
    old[n]=Path(next(t for t in base_tokens if Path(t).name==oldname));pinrow=row_for(rows,n);current[n]=Path(compile_output(pinrow));oldrow=row_for(json.loads((priorroot/cfgname/'compile_commands.json').read_text()),n)
    assert sha(old[n])==oh and sha(current[n])==nh
    assert cu(old[n])==norm(oldsrc) and cu(current[n])==norm(src)
    if n!='core_md4_adapter.cpp':assert norm(compile_output(oldrow))==norm(old[n])
    for row in (pinrow,oldrow):
        tokens=split_quoted(row['command']);assert {'--target=aarch64-none-linux-android24','-O2','-fPIC','-DANDROID'}<=set(tokens)
    adefs={t for t in split_quoted(oldrow['command']) if t.startswith('-D')};bdefs={t for t in split_quoted(pinrow['command']) if t.startswith('-D')};assert not adefs-bdefs
    add={'-DEDUKE_ANDROID_DUKE_FRAME_GATE=1','-DEDUKE_TEST_SHADE_RESUME_60=1'}
    if n!='core_md4_adapter.cpp':add.add('-DEDUKE_PRIVATE_GL4ES_EXPERIMENT=1')
    assert bdefs-adefs==add
    for flag in ('--defined-only','--undefined-only'):assert nm(old[n],flag)==nm(current[n],flag)
    a=Elf(old[n],oldsrc.as_posix());b=Elf(current[n],src.as_posix());sa,sb=a.sections(),b.sections();ra,rb=a.relocations(),b.relocations();assert sa==sb and ra==rb
    print('PASS exact wrapper',n,len(sa),'allocated sections',sum(len(v[-1]) for v in sa.values()),'bytes',sum(map(len,ra.values())),'relocations')
assert len(CURRENT_MAIN_UNITS)==46
for game,(rh,eh) in RSP.items():
    rsp=stage/f'{game}-335.rsp';raw=rsp.read_bytes();assert sha(rsp)==rh and sha(stage/f'lib{game}.so')==eh
    tokens=split_quoted(raw.decode());model=tokens.copy()
    for n in PINS:
        i,=[i for i,t in enumerate(tokens) if norm(t)==norm(old[n])];model[i]=current[n].as_posix()
    assert len(model)==len(tokens) and sum(a!=b for a,b in zip(model,tokens))==4
    opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=build/'core-332-combined-legacy',check_files=True)
    assert validate_plan(game,model,rows,libs,**opts)['current_direct_units']==46;checked+=1
    for n in PINS:
        i,=[i for i,t in enumerate(model) if norm(t)==norm(current[n])];bad_old=model.copy();bad_old[i]=old[n].as_posix()
        for bad in (bad_old,model[:i]+model[i+1:],model+[old[n].as_posix()]):
            try:validate_plan(game,bad,rows,libs,**opts)
            except ValueError as e:assert 'stale/ambiguous android/app/jni/'+n in str(e),str(e);checked+=1
            else:raise AssertionError('Accepted stale wrapper')
        row=row_for(rows,n)
        for badrow in (dict(row,file=str(archive/'old/android/app/jni'/n)),dict(row,directory=str(archive/'old'))):
            try:validate_plan(game,model,[badrow if x==row else x for x in rows],libs,**opts)
            except ValueError as e:assert 'Stale JNI wrapper compile row' in str(e),str(e);checked+=1
            else:raise AssertionError('Accepted stale wrapper compile row')
    assert rsp.read_bytes()==raw
    result=proof/f'lib{game}-candidate.so';assert sha(result)==eh and result.read_bytes()==(stage/f'lib{game}.so').read_bytes()
    assert split_quoted((proof/f'{game}-candidate.rsp').read_text())==model
    print('PASS bit-identical actual legacy ELF',game,eh)
print(f'PASS {checked} exact335 prospective route/rejection checks; 46 direct units')
