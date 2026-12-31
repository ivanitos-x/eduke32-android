"""Actual Debug340 / prospective Release route checks, never linking."""
from pathlib import Path
import hashlib,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan,split_quoted,norm,library_dir
from legacy_redneck_selection_source import legacy_redneck_selection_source,ARCHIVE_SHA,FINAL_SHA

base,stage,reference=map(Path,sys.argv[1:4])
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json'
rows=json.loads(config.read_text())
libs=library_dir(config)
rsp=base/'android/build/core-340-combined-legacy/redneck-340.rsp'
original=rsp.read_bytes()
tokens=split_quoted(original.decode())
old,=[t for t in tokens if norm(t).endswith('/sector.o')]
assert norm(old).endswith('/3bca/eduke32-android/android/app/build/shared-menus/sector.o')
sha=lambda b:hashlib.sha256(b).hexdigest()
normalized=lambda b:b.replace(b'\r\n',b'\n')
assert sha(Path(old).read_bytes())=='e5b08f1c6222702f897e5d6713b520dd92b2ef0ec9daf75c0dcef9b4cf42fdf8'
assert sha(normalized(Path(old).with_name('sector.cpp').read_bytes()))==ARCHIVE_SHA
assert legacy_redneck_selection_source(reference,baseline_only=True)==normalized(Path(old).with_name('sector.cpp').read_bytes())
assert sha(legacy_redneck_selection_source(reference))==FINAL_SHA
new=stage/'shared-menus/sector.o'
assert new.is_file() and sha(normalized(new.with_suffix('.cpp').read_bytes()))==FINAL_SHA
updated=[str(new) if t==old else t for t in tokens]
assert sum(a!=b for a,b in zip(tokens,updated))==1
opts=dict(session_stage=base/'android/build/core-326-combined-legacy',
          menu_stage=base/'android/build/core-338-combined-legacy',
          art_metadata_stage=base/'android/build/core-336-combined-legacy',
          selection_stage=stage)
good=validate_plan('redneck',updated,rows,libs,check_files=True,**opts)
assert good['objects']==118 and good['current_direct_units']==53
assert good['routes']['selection']==norm(new)
def reject(seq,reason,**kwargs):
    try:validate_plan('redneck',seq,rows,libs,**kwargs)
    except ValueError as exc:assert reason in str(exc),(reason,str(exc))
    else:raise AssertionError('Accepted '+reason)
reject(tokens,'stale selection object',**opts)
reject([str(stage/'wrong/sector.o') if t==str(new) else t for t in updated],'stale selection object',**opts)
reject([*updated,old],'missing/ambiguous game adapter',**opts)
model=stage/'release-model'
rel=model/'objects/redneck/sector.o'
release=[str(rel) if t==old else t for t in tokens]
inp,=[t for t in release if norm(t).endswith('/in_android.o')]
mapped={inp:model/'redneck-input/in_android.cpp',str(rel):reference/'rr/src/sector.cpp'}
ropts=dict(sources=mapped,planned=True,legacy_reference=reference,selection_stage=model)
assert validate_plan('redneck',release,rows,libs,**ropts)['routes']['selection']==norm(rel)
reject(release,'stale selection source',**dict(ropts,sources=dict(mapped,**{str(rel):Path(old).with_suffix('.cpp')})))
reject(release,'stale selection source',**dict(ropts,planned=False))
mapped[str(rel)]=model/'shared-menus/sector.cpp'
assert validate_plan('redneck',release,rows,libs,**dict(ropts,planned=False))['routes']['selection']==norm(rel)
reject(release,'missing pinned legacy sector source',**dict(ropts,legacy_reference=None))
assert rsp.read_bytes()==original
assert sha(Path(old).read_bytes())=='e5b08f1c6222702f897e5d6713b520dd92b2ef0ec9daf75c0dcef9b4cf42fdf8'
print('PASS: one exact Debug RSP substitution; 118 objects, 53 direct units; five stale routes rejected; Release planned/generated provenance; archived inputs unchanged')
