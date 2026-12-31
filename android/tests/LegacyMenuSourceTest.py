"""Exact actual326 menu source replay and strict Debug/Release plan provenance."""
import json
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_menu_source import legacy_menu_source,normalized,sha,PINS
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm
base=Path(sys.argv[1]).resolve()
ref=Path(sys.argv[2]).resolve()
archive=Path(sys.argv[3]).resolve()
stage=base/'android/build/core-326-combined-legacy'
debug_menu=base/'android/build/model-menu-stage'
release=base/'android/build/model-menu-release'
commands=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json'
rows=json.loads(commands.read_text())
libs=library_dir(commands)
checks=0
def reject(game,tokens,reason,**kw):
    global checks
    try:validate_plan(game,tokens,rows,libs,**kw)
    except ValueError as ex:assert reason in str(ex),(reason,str(ex));checks+=1
    else:raise AssertionError('Unexpected accepted route '+reason)
for game in PINS:
    folder,name,_,_,expected=PINS[game]
    subdir='shared-menus' if game=='redneck' else 'exhumed-menu'
    objname='menus.o' if game=='redneck' else 'menu.cpp.o'
    source=legacy_menu_source(ref,game,base/'android')
    assert source==normalized((archive/subdir/name).read_bytes()) and sha(source)==expected
    checks+=1
    rsp=stage/f'{game}-326.rsp'
    raw=rsp.read_bytes();tokens=split_quoted(raw.decode());orig=tokens.copy()
    old,=[t for t in tokens if Path(t).name==objname]
    assert norm(old)==norm(archive/subdir/objname)
    good=validate_plan(game,tokens,rows,libs,check_files=True)
    reject(game,tokens,'stale menu object',menu_stage=debug_menu)
    target=debug_menu/subdir/objname
    model=[str(target) if t==old else t for t in tokens]
    assert validate_plan(game,model,rows,libs,menu_stage=debug_menu)['routes']['menu']==norm(target);checks+=1
    reject(game,[*model,old],'missing/ambiguous game adapter',menu_stage=debug_menu)
    reject(game,[t for t in model if t!=str(target)],'missing/ambiguous game adapter',menu_stage=debug_menu)
    # Model exact Release generated-vs-planned source mapping without writing
    # an actual output stage or recompiling a stale Release CMake cache.
    robj=release/'objects'/game/objname
    rmodel=[str(robj) if t==old else t for t in tokens]
    sources={robj:release/subdir/name}
    sources[good['routes']['input']]=(release/'redneck-input/in_android.cpp' if game=='redneck'
        else base/'android/migration-0.12/exhumed-android-input.cpp')
    if game=='exhumed':sources[good['routes']['map']]=release/'map-gestures/map.cpp'
    validate_plan(game,rmodel,rows,libs,sources=sources,menu_stage=release,legacy_reference=ref);checks+=1
    reject(game,rmodel,'stale menu source',sources=sources|{robj:archive/subdir/name},menu_stage=release,legacy_reference=ref)
    reject(game,rmodel,'stale menu source',sources=sources|{robj:ref/folder/'src'/name},menu_stage=release,legacy_reference=ref)
    planned=sources|{robj:ref/folder/'src'/name}
    validate_plan(game,rmodel,rows,libs,sources=planned,menu_stage=release,legacy_reference=ref,planned=True);checks+=1
    reject(game,rmodel,'stale menu source',sources=sources,menu_stage=release,legacy_reference=ref,planned=True)
    assert tokens==orig and rsp.read_bytes()==raw
assert not debug_menu.exists() and not release.exists()
print(f'PASS {checks} exact source, actual326 and modeled Debug/Release menu route checks')
