"""Exact337 archived common/runtime route equivalence (no game-specific changes).
Run with verified primary checkout and isolated proof directory; --link explicitly
produces isolated output only, otherwise validates existing proof read-only.
"""
import pathlib,struct,json,re,subprocess,hashlib,sys,argparse
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm,compile_output,current_main_objects,CURRENT_MAIN_UNITS
PINS={
 'common.cpp.o': ('source/build/src/common.cpp','b2b5994d760daf6e04b119fc3fb1d636a06edd9884b5f1aa114d24ca189c7062','0fe8784cd236214c6405f0df4bc25d518537ffeb7578f6bddea8cbd1de5c0892','f899a8c6530d2ccfe1ac9246983db218fa59f9385d8cd4aa68f46ba58d0ea8f8'),
 'main.o': ('source/build/src/glbuild.cpp','e91dbfdd87dfed4afc8966fa59eb0bc32ab69547cc88b4f3a9fd9c7b114d60f6','4003f40a85464fd1045ea6531fa1f40af36ad5af2f3480d86641a34b21533ef3','47cb5b4f33a4bb1eb01517e8539250d6d6458a5bad29585362d4148536018b16'),
 'hash-main.o': ('android/app/jni/core_hash_adapter.cpp','550c3369fadc3289a82279ce352930b9b73ec202bd14d244384ca808595b8dc8','491db878d323d378b73e68725b7dba7d2882f7513dc127a9263ed4ea6069d80c','c1bdf4fc39ecf6dc1356e3542301aa21522f3465c3b066a7d5ec20bb790c8d0b'),
 'fixed-osd.cpp-main.o': ('source/build/src/osd.cpp','a06eb918d49b0a5854510879803368f9addf99b62c7ab34de6b40ae993c8c300','2f36614ee4ec0b0cc0e0df39f4affc16d712015a5347575a9adade82a3bc6999','cf54063b86bd1d43d3b92cb99c88dab751ae6c4064a3f58b599d47adee9298a6'),
 'timer.cpp.o': ('source/build/src/timer.cpp','96b14906b0909a9d891af711d07f2de2f2df44bbfc291b06fc332c5ebb46a9d5','3a9d829d7cece5236eefb308babcc3f42aa6c12efd0149cf02f1731980f4f7bb','de4fc61ffdb0362f0e27f031c0ffd2cd260e1092c0042372425c5c7aec883269'),
 'midi.cpp.o': ('source/audiolib/src/midi.cpp','911b32c50c03e0178980e16adc782128f3c122475661701dd729d6c3ee86b4a6','636365adf6c7678410e7d502443ede4988c3cf86ee52f64bd4a58a0c232a891a','6dfec713bb4bcd4fb6d1f4db84a144d6b2c82d3f32e104a6bffa4bb7faf6114f'),
 'main-xa.cpp.o': ('source/audiolib/src/xa.cpp','9920a73f72f98801f243cbd4993068aecc889d86b10bac2bf3ac6772acb96041','4991e2c67a3775627da6a8d49c8fb4f0cb7b1bedc628fb98b495cfb9607fe344','264b21ac45525f9d752989321d663f9c2e8620646cb5cc829b9ed4639c9df8af')}
RSP={'redneck':('97d99825379018bc3d49e155e551b9392e54d7580aa4556db682bc4a1182036a','2aa5f2d79ce38fff41b80a2fef9c77e72522e12a5e374692445b6580d337e37b'),
'exhumed':('f00f824766fe6d4bb9a4805841795fdfc0ec57d1dbbb92dbf1fb5e5cc3fe9c92','e1242550a3d58e16742bb832ffd9e888c74b10b7e479d3c425776c13069f153f')}

def sha(p,lf=False):
 b=p.read_bytes();return hashlib.sha256(b.replace(b'\r\n',b'\n') if lf else b).hexdigest()
def pathstring(s):
 q=s.replace(b'\\',b'/')
 for root in (b'/source/',b'/android/app/jni/'):
  if re.match(br'^[A-Za-z]:/',q) and root in q:return b'<ROOT>'+q[q.rindex(root):]
 return s
class Elf:
 def __init__(self,p):
  b=p.read_bytes();assert b[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',b,18)[0]==183
  self.b=b;off=struct.unpack_from('<Q',b,40)[0];ents,num,strings=struct.unpack_from('<HHH',b,58);assert ents==64
  self.rows=[struct.unpack_from('<IIQQQQIIQQ',b,off+i*ents) for i in range(num)];names=self.content(strings);self.names=[names[x[0]:names.index(0,x[0])].decode() for x in self.rows]
 def content(self,i):
  row=self.rows[i];return self.b[row[4]:row[4]+row[5]] if row[1]!=8 else b''
 def alloc(self):
  out=[]
  for i,(_,typ,fl,addr,pos,size,link,info,align,ent) in enumerate(self.rows):
   if not fl&2:continue
   name=self.names[i];data=self.content(i)
   if name=='.rodata.str1.1':data=tuple(pathstring(s) for s in data.split(b'\0'));size=0
   out.append((name,typ,fl,size,align,ent,data))
  return out
 def relocations(self):
  out=[]
  for ri,row in enumerate(self.rows):
   n,typ,flags,addr,pos,size,link,info,align,ent=row
   if typ!=4 or not self.rows[info][2]&2:continue
   symbols=self.content(link);names=self.content(self.rows[link][6]);target=self.names[info]
   for offset,rel,add in struct.iter_unpack('<QQq',self.content(ri)):
    sid=rel>>32;rtype=rel&0xffffffff;sname,sinfo,sother,ssidx,svalue,ssize=struct.unpack_from('<IBBHQQ',symbols,sid*24);name=names[sname:names.index(0,sname)].decode();sec=self.names[ssidx] if ssidx<len(self.names) else str(ssidx)
    if sec=='.rodata.str1.1':
     data=self.content(ssidx)
     # Named symbols preserve addend, e.g. PREL32 jump table PC compensation.
     # Only section symbol relocation offsets identify merged string addresses.
     o=svalue if name else svalue+add;assert 0<=o<len(data)
     svalue=pathstring(data[o:data.index(0,o)])
     if not name:add=0
    out.append((target,offset,rtype,name,sinfo,sother,sec,svalue,ssize,add))
  return sorted(out,key=repr)

def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('root',type=pathlib.Path);ap.add_argument('proof',type=pathlib.Path);ap.add_argument('--link',action='store_true');a=ap.parse_args()
 root,proof=a.root.resolve(),a.proof.resolve();assert not proof.is_relative_to(root)
 build=root/'android/build';base=build/'core-337-combined-legacy';cfg=root/'android/app/.cxx/Debug/431k4g16/arm64-v8a';rows=json.loads((cfg/'compile_commands.json').read_text());libs=library_dir(cfg/'compile_commands.json');llvm=build/'shade-sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin'
 def run(tool,*args):return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True,errors='replace',cwd=root)
 def cu(p):return pathlib.Path(re.search(r'DW_AT_name\s+\("([^"]+)"\)',run('llvm-dwarfdump.exe','--debug-info',p))[1].replace('\\\\','\\'))
 def nm(p,flag):return sorted(line.split()[-2:] for line in run('llvm-nm.exe',flag,'--extern-only',p).splitlines() if line.split())
 def abi(p):
  rows=set()
  for line in run('llvm-readelf.exe','--dyn-syms','--wide',p).splitlines():
   m=re.match(r'^\s*\d+:\s+[0-9a-fA-F]+\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(.*)$',line)
   if m:
    size,typ,bind,vis,ndx,name=m.groups();name=re.sub(r' \(\d+\)$','',name.strip())
    if name:rows.add((name,typ,bind,vis,ndx=='UND',int(size) if typ in ('OBJECT','TLS') and ndx!='UND' else 0))
  return rows,set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',p)))
 old={};new={};totalsec=totalrel=0;base_tokens=split_quoted((base/'redneck-337.rsp').read_text());current=current_main_objects(rows)
 assert len(CURRENT_MAIN_UNITS)==53
 for alias,(path,sh,oh,nh) in PINS.items():
  old[alias],=[pathlib.Path(t) for t in base_tokens if pathlib.Path(t).name==alias];key=path.removeprefix('source/');new[alias]=pathlib.Path(current[key]);osrc=cu(old[alias]);nsrc=cu(new[alias]);assert norm(nsrc)==norm(root/path)
  assert sha(osrc,True)==sha(nsrc,True)==sh and sha(old[alias])==oh and sha(new[alias])==nh
  for flag in ('--defined-only','--undefined-only'):assert nm(old[alias],flag)==nm(new[alias],flag)
  e1,e2=Elf(old[alias]),Elf(new[alias]);s1,s2=e1.alloc(),e2.alloc();r1,r2=e1.relocations(),e2.relocations();assert s1==s2 and r1==r2,(path,'semantic drift',list(set(r1)-set(r2))[:3],list(set(r2)-set(r1))[:3]);totalsec+=len(s1);totalrel+=len(r1)
  print('PASS',path,len(s1),'allocated sections;',len(r1),'semantic relocs',flush=True)
 checked=0
 if a.link:proof.mkdir(parents=True,exist_ok=False)
 for game,(rh,eh) in RSP.items():
  rsp=base/f'{game}-337.rsp';raw=rsp.read_bytes();prior=base/f'lib{game}.so';assert sha(rsp)==rh and sha(prior)==eh
  tokens=split_quoted(raw.decode());model=tokens.copy()
  for alias in PINS:
   i,=[i for i,t in enumerate(tokens) if norm(t)==norm(old[alias])];model[i]=new[alias].as_posix()
  assert sum(x!=y for x,y in zip(tokens,model))==7
  opts=dict(session_stage=build/'core-326-combined-legacy',menu_stage=base,art_metadata_stage=build/'core-336-combined-legacy',check_files=True)
  assert validate_plan(game,model,rows,libs,**opts)['current_direct_units']==53;checked+=1
  def reject(seq):
   nonlocal checked
   try:validate_plan(game,seq,rows,libs,**dict(opts,check_files=False))
   except ValueError:checked+=1
   else:raise AssertionError('accepted stale/missing/spoof route')
  for alias in PINS:
   idx,=[i for i,t in enumerate(model) if norm(t)==norm(new[alias])];bad=model.copy();bad[idx]=old[alias].as_posix();reject(bad);reject(model[:idx]+model[idx+1:]);reject(model+[old[alias].as_posix()])
  if game=='exhumed':
   ref=pathlib.Path(r'D:\IVAN\Programming\CODEX Projects\EDuke32-Android\android\build\repro168\migration\Rednukem-reference\source')
   release=model.copy();source_map={t:(ref/'exhumed/src/map.cpp') for t in model if pathlib.Path(t).name in ('map.o','map.cpp.o')}
   source_map.update({t:root/'android/migration-0.12/exhumed-android-input.cpp' for t in model if pathlib.Path(t).name in ('android-input.o','android-input.cpp.o')})
   game_pins={'common.cpp.o':'db4a54fdd85bb46a45ec62ba62779b73c5ca489ae5056c3d69ed61937f3bc572','timer.cpp.o':'4b7c3c5cfce39b003fab5456f4ca5ac3e05ed6c843c87dbde6c7917fb75257e6'}
   for name,game_sha in game_pins.items():
    idx,=[i for i,t in enumerate(model) if pathlib.Path(t).name==name and '/exhumed-android-objects/' in norm(t)];original=model[idx];assert original in tokens and sha(pathlib.Path(original))==game_sha
    release[idx]=(proof/'release/objects/exhumed'/name).as_posix();source_map[release[idx]]=ref/'exhumed/src'/name[:-2]
    reject(model[:idx]+model[idx+1:]);bad=model.copy();bad[idx]='D:/spoof/android/build/repro168/migration/exhumed-android-objects/'+name;reject(bad)
   planned=dict(sources=source_map,planned=True,legacy_reference=ref,check_files=False)
   assert validate_plan(game,release,rows,libs,**planned)['current_direct_units']==53;checked+=1
   for obj in tuple(source_map):
    if pathlib.Path(obj).name not in game_pins:continue
    bad=dict(source_map);bad[obj]=root/'source/build/src'/pathlib.Path(obj).name[:-2]
    try:validate_plan(game,release,rows,libs,**dict(planned,sources=bad))
    except ValueError:checked+=1
    else:raise AssertionError('accepted spoof game-specific Release source')
  out_rsp=proof/f'{game}-candidate.rsp';full=proof/f'lib{game}-candidate-full.so';out=proof/f'lib{game}-candidate.so'
  if a.link:
   out_rsp.write_text('\n'.join('"'+x+'"' if ' ' in x else x for x in model)+'\n');run('clang++.exe','--target=aarch64-none-linux-android24','@'+str(out_rsp),'-Wl,-soname,'+prior.name,'-o',full);run('llvm-strip.exe','--strip-unneeded','-o',out,full)
  assert split_quoted(out_rsp.read_text())==model and abi(prior)==abi(out);assert rsp.read_bytes()==raw
  print('PASS actual client ELF exact dynamic ABI/NEEDED',game,sha(out),out.stat().st_size,flush=True)
 print('PASS',totalsec,'allocated sections;',totalrel,'semantic relocs;',checked,'route/rejection tests; 53 current units')
if __name__=='__main__':main()