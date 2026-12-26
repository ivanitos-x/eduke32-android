"""Check actual Android APK dynamic symbol ownership against exact 243 baseline."""
from pathlib import Path
import sys,zipfile,tempfile,subprocess
old,new,ndk=map(Path,sys.argv[1:]);nm=ndk/'llvm-nm.exe';readelf=ndk/'llvm-readelf.exe'
expected={'AndroidTess_'+x for x in ('new','delete','addContour','setOption','tesselate','vertexCount','vertices','vertexIndices','elementCount','elements','createBucketAlloc','meshUnion')}
old_names={'_Z11tessNewTessP9TESSalloc','_Z14tessDeleteTessP14TESStesselator','_Z14tessAddContourP14TESStesselatoriPKvii','_Z13tessSetOptionP14TESStesselatorii','_Z13tessTesselateP14TESStesselatoriiiiPKf','_Z17createBucketAllocP9TESSallocjj','_Z13tessMeshUnionP9TESSallocP8TESSmeshS2_'}
def symbols(p,flag):
    result={}
    for l in subprocess.check_output([str(nm),'-D',flag,str(p)],text=True).splitlines():
        parts=l.split()
        if len(parts)>=2:result[parts[-1]]=parts[-2]
    return result
def needed(p):return [l.strip() for l in subprocess.check_output([str(readelf),'-d',str(p)],text=True).splitlines() if '(NEEDED)' in l or '(SONAME)' in l]
with tempfile.TemporaryDirectory(prefix='tess-abi-') as tmp,zipfile.ZipFile(old) as oz,zipfile.ZipFile(new) as nz:
    tmp=Path(tmp)
    for name in ('eduke_core','main','voidsw','nblood','redneck','exhumed'):
        path='lib/arm64-v8a/lib'+name+'.so';o=tmp/'old.so';n=tmp/'new.so';o.write_bytes(oz.read(path));n.write_bytes(nz.read(path));a=symbols(o,'--defined-only');b=symbols(n,'--defined-only');u=symbols(n,'--undefined-only');assert needed(o)==needed(n),name
        if name=='eduke_core':
            assert set(b)-set(a)==expected and all(b.get(k)==v for k,v in a.items()),(name,set(b)-set(a),set(a)-set(b))
            assert not any(k.startswith('AndroidTess_') for k in u)
        else:
            assert a==b,(name,set(a)-set(b),set(b)-set(a))
            assert old_names<=set(b),(name,old_names-set(b))
            assert expected-{'AndroidTess_vertices'}<=set(u),(name,expected-set(u))
            assert not (expected & set(b))
        print(name,'exports preserved; imports',len(expected&set(u)),'bytes delta',n.stat().st_size-o.stat().st_size)
    for name in ('SDL2','eduke_menu','c++_shared'):
        path='lib/arm64-v8a/lib'+name+'.so';assert oz.read(path)==nz.read(path),name
print('PASS exact old dynamic ABI and core-only tessellation implementation')
