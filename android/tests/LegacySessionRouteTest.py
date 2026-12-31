"""Actual Debug326 RSP route and modeled Release provenance regression tests."""
import json
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan, split_quoted, library_dir, norm

base=Path(sys.argv[1]).resolve()
stage=base/'android/build/core-326-combined-legacy'
prior=base/'android/build/core-325-combined-legacy'
release=base/'android/build/model-session-route'
ref=Path(sys.argv[2]).resolve()
commands=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json'
rows=json.loads(commands.read_text())
libs=library_dir(commands)
checks=0

def reject(game,tokens,reason,**kw):
    global checks
    try:validate_plan(game,tokens,rows,libs,**kw)
    except ValueError as ex:assert reason in str(ex),(reason,str(ex));checks+=1
    else:raise AssertionError('Unexpected accepted route '+reason)

def select(tokens,name):
    obj,=[t for t in tokens if Path(t).name==name]
    return obj

for game in ('redneck','exhumed'):
    rsp=stage/f'{game}-326.rsp'
    raw=rsp.read_bytes(); tokens=split_quoted(raw.decode()); original=tokens.copy()
    old=split_quoted((prior/f'{game}-325.rsp').read_text())
    boot=select(tokens,'bootstrap.o'); scanner=select(tokens,game+'-grpscan.o')
    bootold=select(old,'bootstrap.o'); scannerold=select(old,game+'-grpscan.o')
    good=validate_plan(game,tokens,rows,libs,session_stage=stage,check_files=True)
    assert good['routes']['bootstrap']==norm(boot) and good['routes']['grpscan']==norm(scanner)
    checks+=1
    for target,stale,label in [(boot,bootold,'stale bootstrap object'),(scanner,scannerold,'stale group scanner object')]:
        modified=[stale if x==target else x for x in tokens]
        # Demonstrate the previous gap on real archived build inputs.
        validate_plan(game,modified,rows,libs,check_files=True)
        reject(game,modified,label,session_stage=stage,check_files=True)
        reject(game,[x for x in tokens if x!=target],'missing/ambiguous game adapter',session_stage=stage)
        reject(game,[*tokens,stale],'missing/ambiguous game adapter',session_stage=stage)
    other='exhumed' if game=='redneck' else 'redneck'
    reject(game,[*tokens,str(stage/'saf-adapters'/f'{other}-grpscan.o')],'cross-game',session_stage=stage)
    # Model Release object and source provenance in memory using the actual
    # current direct link graph. Historical Release CMake cache is stale and is
    # deliberately not rebuilt merely to execute a planner unit test.
    rb=release/'objects/shared/bootstrap.o'
    rs=release/'objects'/game/(game+'-grpscan.o')
    mapped=[str(rb) if t==boot else str(rs) if t==scanner else t for t in tokens]
    sources={rb:base/'android/app/jni/main.cpp',rs:release/'grpscan'/f'{game}-grpscan.cpp'}
    sources[good['routes']['input']]=(release/'redneck-input/in_android.cpp' if game=='redneck'
        else base/'android/migration-0.12/exhumed-android-input.cpp')
    if game=='exhumed':sources[good['routes']['map']]=release/'map-gestures/map.cpp'
    validate_plan(game,mapped,rows,libs,sources=sources,session_stage=release,legacy_reference=ref);checks+=1
    for key,wrong,reason in [(rb,base/'old/android/app/jni/main.cpp','stale bootstrap source'),
                             (rs,ref/('rr' if game=='redneck' else 'exhumed')/'src/grpscan.cpp','stale group scanner source')]:
        reject(game,mapped,reason,sources=sources|{key:wrong},session_stage=release,legacy_reference=ref)
        reject(game,mapped,reason,sources={k:v for k,v in sources.items() if k!=key},session_stage=release,legacy_reference=ref)
    planned=sources|{rs:ref/('rr' if game=='redneck' else 'exhumed')/'src/grpscan.cpp'}
    validate_plan(game,mapped,rows,libs,sources=planned,session_stage=release,legacy_reference=ref,planned=True);checks+=1
    reject(game,mapped,'stale group scanner source',sources=sources,session_stage=release,legacy_reference=ref,planned=True)
    reject(game,mapped,'missing pinned legacy reference',sources=sources,session_stage=release)
    assert tokens==original and rsp.read_bytes()==raw
assert not release.exists()
print(f'PASS {checks} actual326 and modeled Release route checks; RSP bytes unchanged')

