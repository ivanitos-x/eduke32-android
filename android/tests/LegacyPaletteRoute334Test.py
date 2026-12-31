"""Historical exact332 palette direct-route rehearsal (read-only).
Run before recompiling main, using the 332 main checkout and this candidate plan.
"""
import hashlib,json,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm,current_main_objects,CURRENT_MAIN_UNITS
root=Path(sys.argv[1]); stage=root/'android/build/core-332-combined-legacy'; cfg=root/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json'; rows=json.loads(cfg.read_text()); libs=library_dir(cfg)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=root/'android/build/core-311-palette-legacy/palette.cpp.o'; new=Path(current_main_objects(rows)['build/src/palette.cpp'])
assert sha(old)=='b43fa571950f6bb622fb41f79158c32490e738a6b7ed1d20b92fa2dc1bb28005'
assert sha(new)=='831868d877f310241a3b7548deaca0b8f740c62869a892f925ef9203ed16387a'
assert len(CURRENT_MAIN_UNITS)==37
pins={'redneck':'f75c21a348e5d36361dfffd328ad969faa8dbff408a8bac6c55eecd9b9065f26','exhumed':'0a02c5a5673af8c22814e6af41677478743f4edb347689878b83e701ca739abd'}
checks=0
for game,h in pins.items():
 rsp=stage/f'{game}-332.rsp'; raw=rsp.read_bytes(); assert sha(rsp)==h; tokens=split_quoted(raw.decode()); idx,=[i for i,t in enumerate(tokens) if Path(t).name=='palette.cpp.o']; assert norm(tokens[idx])==norm(old)
 model=tokens.copy(); model[idx]=new.as_posix()
 # Independently proven direct route trio is now also part of the same build.
 for unit,oldhash,newhash in (
  ('build/src/loguru.cpp','a9334b1535b32a666824840c5a79a2fef6457a490516d9fbb610bfa2a55233db','11f20921e0e4592cfdbe8d63d8164183a4126237f03ef17ccfa49c03799faa8b'),
  ('mact/src/control.cpp','52a1d3edf519d132ff6b4786c49d76f61a3869e8d77dc248d17c67a1ff1b278e','c0eff46b882bf516b7d6b76ba0772e88018c9fa15f068b44c67fd7e256e95427'),
  ('mact/src/joystick.cpp','d6f30c45661742c41fa4de1abab93eb9ae9579700b7c3d72b18e4e3e89e797c9','8c7a41bb357954e7514653a6afa5ad9a585c559e128e5b66d1556b5e7919afc6')):
  i,=[i for i,t in enumerate(tokens) if Path(t).name==Path(unit).name+'.o']
  candidate=Path(current_main_objects(rows)[unit]); assert sha(Path(tokens[i]))==oldhash and sha(candidate)==newhash;model[i]=candidate.as_posix()
 assert sum(a!=b for a,b in zip(tokens,model))==4
 opts=dict(check_files=True,session_stage=root/'android/build/core-326-combined-legacy',menu_stage=stage)
 assert validate_plan(game,model,rows,libs,**opts)['current_direct_units']==37;checks+=1
 stale=model.copy();stale[idx]=old.as_posix()
 for bad in (stale,model[:idx]+model[idx+1:],model+[old.as_posix()]):
  try:validate_plan(game,bad,rows,libs,**opts)
  except ValueError as ex:assert 'stale/ambiguous build/src/palette.cpp' in str(ex),str(ex);checks+=1
  else:raise AssertionError('Bad palette route accepted')
 assert rsp.read_bytes()==raw
print(f'PASS {checks} exact332 prospective palette route/rejection checks; 37 direct units')
