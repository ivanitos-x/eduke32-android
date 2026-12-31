"""Exact335-to-336 historical ART route proof, no main or archive writes.
Args: current main root; isolated stage with legacy-art-metadata/tiles.cpp.o;
optional old baseline replay object (same original flags, relocated filename).
"""
from pathlib import Path
import ast,collections,hashlib,json,re,struct,subprocess,sys
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'android'))
from legacy_art_metadata_source import legacy_art_metadata_source,generate,OLD_COMMIT
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm
main=Path(sys.argv[1]);stage=Path(sys.argv[2]);src=stage/'legacy-art-metadata/tiles.cpp';obj=stage/'legacy-art-metadata/tiles.cpp.o';sha=lambda b:hashlib.sha256(b).hexdigest()
assert src.read_bytes()==legacy_art_metadata_source(root)
assert sha(src.read_bytes())=='deb81e63aa1484b9dfb2b76e727af62db992af6c8ec2830b9bed3d892302ae6d'
old=main/'android/build/core-309-texture-legacy/tiles.cpp.o'
assert sha(old.read_bytes())=='d1e0aedb3b82cd103f674ebc2aa49a6f240c15ae74398265c6f1073bd31976bf'
# Reuse the prior exact ELF semantic parser, never execute its historical main.
mod=ast.parse((root/'android/tests/LegacyDirectBuild334Test.py').read_text())
subset=ast.Module(body=[n for n in mod.body if getattr(n,'name',None) in ('sha','unpack','cstr','Elf')],type_ignores=[])
ns={'hashlib':hashlib,'struct':struct};exec(compile(subset,'ELF parity parser','exec'),ns);Elf=ns['Elf']
a=Elf(old,r'D:\IVAN\Programming\CODEX Projects\EDuke32-Android\source\build\src\tiles.cpp');b=Elf(obj,str(src))
sa,sb=a.sections(),b.sections();ra,rb=a.relocations(),b.relocations();assert sa.keys()==sb.keys() and ra.keys()==rb.keys()
changed={k for k in sa if sa[k]!=sb[k]};assert changed=={'.text.tileConvertAnimFormat','.eh_frame','.text.artReadHeaderFromBuffer','.text.artCheckUnitFileHeader','.text.artReadManifest'},changed
changed_rel={k for k in ra if ra[k]!=rb[k]};assert changed_rel==changed|{'.text._ZL18artReadIndexedFilei'},changed_rel
r=' .text._ZL18artReadIndexedFilei'.strip();aa=collections.Counter(ra[r]);bb=collections.Counter(rb[r]);oldrel,=[x for x in (aa-bb).elements()];newrel,=[x for x in (bb-aa).elements()];assert oldrel[2]==newrel[2]==b'artReadManifest' and oldrel[:7]==newrel[:7] and oldrel[8:]==newrel[8:] and (oldrel[7],newrel[7])==(1864,1852)
if len(sys.argv)>3:
 replay=Path(sys.argv[3]);q=Elf(replay,str(replay.parent/'tiles.cpp'));assert q.sections()==sa and q.relocations()==ra
print('PASS historical ART exact allocated code/data except intended metadata/inline callers; indexed load unchanged')
llvm=main/'android/build/shade-sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-nm.exe'
def nm(p,flag):return {tuple(l.split()[-2:]) for l in subprocess.check_output([str(llvm),flag,'--extern-only',str(p)],text=True).splitlines() if l.split()}
assert nm(old,'--defined-only')==nm(obj,'--defined-only');u,v=nm(old,'--undefined-only'),nm(obj,'--undefined-only');assert not u-v and {n for t,n in v-u}=={'AndroidArtDecodeHeader','AndroidArtDecodeAnimation'}
print('PASS preserved native definitions, exactly two new ART core imports')
config=main/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json';rows=json.loads(config.read_text());libs=library_dir(config)
checks=0
for game in ('redneck','exhumed'):
 rsp=main/f'android/build/core-335-combined-legacy/{game}-335.rsp';raw=rsp.read_bytes();tokens=split_quoted(raw.decode());idx,=[i for i,t in enumerate(tokens) if norm(t)==norm(old)];new=tokens.copy();new[idx]=obj.as_posix();opts=dict(check_files=True,art_metadata_stage=stage)
 assert validate_plan(game,new,rows,libs,**opts)['routes']['art_metadata']==norm(obj);checks+=1
 for wrong in (tokens,new[:idx]+new[idx+1:],new+[old.as_posix()]):
  try:validate_plan(game,wrong,rows,libs,**opts)
  except ValueError as e:assert 'ART metadata' in str(e) or 'tiles.cpp.o' in str(e);checks+=1
  else:raise AssertionError('stale or duplicate ART archive accepted')
 assert rsp.read_bytes()==raw
print('PASS',checks,'exact legacy ART route and adversarial checks; original RSP unchanged')
