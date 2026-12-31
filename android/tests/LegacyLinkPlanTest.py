"""Exact323 RSP fixture and adversarial provenance validation (no builds)."""
from pathlib import Path
import json,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm,CURRENT_MAIN_UNITS

base=Path(sys.argv[1]).resolve()
code=sys.argv[2] if len(sys.argv)>2 else '323'
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json'
rows=json.loads(config.read_text())
libs=library_dir(config)
legacy=base/f'android/build/core-{code}-combined-legacy'
count=0

def reject(game,tokens,reason,**kwargs):
    global count
    try:validate_plan(game,tokens,kwargs.pop('rows',rows),libs,**kwargs)
    except ValueError as ex:assert reason in str(ex),(reason,str(ex));count+=1
    else:raise AssertionError('Accepted invalid plan '+reason)

for game in ('redneck','exhumed'):
    rsp=legacy/f'{game}-{code}.rsp';original=rsp.read_bytes();tokens=split_quoted(original.decode());snapshot=tokens.copy()
    good=validate_plan(game,tokens,rows,libs,check_files=True)
    assert good['current_direct_units']==len(CURRENT_MAIN_UNITS)
    assert tokens==snapshot and rsp.read_bytes()==original
    count+=1
    # A different directory with the same current source basename is stale.
    fmt=next(t for t in tokens if t.replace('\\','/').endswith('/formats.cpp.o'))
    reject(game,[t if t!=fmt else str(base/'archived/formats.cpp.o') for t in tokens],'stale/ambiguous audiolib/src/formats.cpp')
    reject(game,[t for t in tokens if t!=fmt],'stale/ambiguous audiolib/src/formats.cpp')
    reject(game,[*tokens,fmt.replace('/','\\')],'duplicate exact link input path')
    reject(game,[*tokens,str(base/'archived/formats.cpp.o')],'stale/ambiguous audiolib/src/formats.cpp')
    reject(game,[*tokens,str(base/'archived/textfont.cpp.o')],'duplicate shared-core objects')
    reject(game,[*tokens,str(base/'archived/smalltextfont.cpp.o')],'duplicate shared-core objects')
    lib=next(t for t in tokens if t.endswith('/libeduke_core.so'))
    reject(game,[t if t!=lib else str(base/'archived/libeduke_core.so') for t in tokens],'expected exact current shared library')
    reject(game,[*tokens,str(base/'archived/libeduke_core.so')],'expected exact current shared library')
    reject(game,[t for t in tokens if t!='-Wl,--no-undefined'],'missing no-undefined')
    missing=[r for r in rows if not r['file'].replace('\\','/').endswith('/audiolib/src/formats.cpp')]
    reject(game,tokens,'Missing current main compile commands',rows=missing)
    # Validate the Release generated-source provenance on an equivalent
    # in-memory plan, and forbid ungenerated source in an actual link audit.
    before=next(t for t in tokens if norm(t)==good['routes']['input'])
    if game=='redneck':
        bad=str(base/'archived/shared-menus/in_android.o')
        reject(game,[t if t!=before else bad for t in tokens],'missing current Debug input staging route')
        generated=str(base/'stage/redneck-input/in_android.cpp')
        original_source=str(base/'android/migration-0.12/redneck-shared-input.cpp')
        validate_plan(game,tokens,rows,libs,sources={before:generated});count+=1
        validate_plan(game,tokens,rows,libs,sources={before:original_source},planned=True);count+=1
        reject(game,tokens,'stale input source',sources={before:original_source})
        reject(game,tokens,'stale input source',sources={before:str(base/'archived/shared-menus/in_android.cpp')})
    else:
        mp=next(t for t in tokens if norm(t)==good['routes']['map'])
        generated=str(base/'stage/map-gestures/map.cpp')
        original_source=str(base/'archive/exhumed/src/map.cpp')
        input_source=str(base/'android/migration-0.12/exhumed-android-input.cpp')
        validate_plan(game,tokens,rows,libs,sources={before:input_source,mp:generated});count+=1
        validate_plan(game,tokens,rows,libs,sources={before:input_source,mp:original_source},planned=True);count+=1
        reject(game,tokens,'missing current map source',sources={before:input_source,mp:original_source})
        reject(game,tokens,'stale input source',sources={before:str(base/'archived/android-input.cpp'),mp:generated})
        reject(game,[t if t!=mp else str(base/'archive/exhumed-menu/map.o') for t in tokens],'missing current Debug map/input staging route')
    assert tokens==snapshot and rsp.read_bytes()==original
# Historical actual Release322 manifest is a useful regression fixture: local
# fonts and RR's old shared-menus source were valid then, stale under 323's
# policy. Model only the now-required ownership/source route in memory.
release_code=sys.argv[3] if len(sys.argv)>3 else '322'
release_stage=base/f'android/build/release-adapters-{release_code}'
if release_stage.exists():
    release_config=base/'android/app/.cxx/RelWithDebInfo/185v2d1b/arm64-v8a/compile_commands.json'
    release_rows=json.loads(release_config.read_text())
    release_libs=library_dir(release_config)
    manifest=json.loads((release_stage/'compile-manifest.json').read_text())
    source_map={release_stage/k:v['source'] for k,v in manifest.items()}
    for game in ('redneck','exhumed'):
        rsp=release_stage/f'{game}-release.rsp';original=rsp.read_bytes();tokens=split_quoted(original.decode())
        try:validate_plan(game,tokens,release_rows,release_libs,sources=source_map)
        except ValueError as ex:assert 'duplicate shared-core objects' in str(ex);count+=1
        else:raise AssertionError('Historical font objects were not rejected')
        clean=[t for t in tokens if norm(t).rsplit('/',1)[-1] not in ('textfont.cpp.o','smalltextfont.cpp.o')]
        mapped=source_map.copy()
        if game=='redneck':
            try:validate_plan(game,clean,release_rows,release_libs,sources=mapped)
            except ValueError as ex:assert 'stale input source' in str(ex);count+=1
            else:raise AssertionError('Historical RR input source was not rejected')
            key=next(k for k in mapped if norm(k).endswith('/objects/redneck/in_android.o'))
            mapped[key]=str(release_stage/'redneck-input/in_android.cpp')
        validate_plan(game,clean,release_rows,release_libs,sources=mapped);count+=1
        assert rsp.read_bytes()==original
print(f'Legacy link plans: {count} exact real-RSP and mutation checks passed; source RSP bytes unchanged')
