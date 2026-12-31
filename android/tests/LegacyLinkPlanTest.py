"""Current RSP fixture and adversarial provenance validation (no builds)."""
from pathlib import Path
import json,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import validate_plan,split_quoted,library_dir,norm,CURRENT_MAIN_UNITS,shared_build_routes,archive_build_route,verify_shared_font_compile_graph

base=Path(sys.argv[1]).resolve()
code=sys.argv[2] if len(sys.argv)>2 else '325'
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json'
rows=json.loads(config.read_text())
libs=library_dir(config)
legacy=base/f'android/build/core-{code}-combined-legacy'
count=0
# Actual current Debug graph: fonts exclusively owned by one core row each.
assert verify_shared_font_compile_graph(rows)=={'textfont.cpp':['eduke_core'],'smalltextfont.cpp':['eduke_core']}
count+=1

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
    clip=next(t for t in tokens if t.replace('\\','/').endswith('/clip.cpp.o'))
    reject(game,[t if t!=clip else str(base/'archived/clip.cpp.o') for t in tokens],'stale/ambiguous build/src/clip.cpp')
    routes=shared_build_routes(rows)
    assert len(routes)==6 and sum(obj is None for obj in routes.values())==4
    for name,obj in routes.items():
        archive=str(base/'old/CMakeFiles/main.dir/source/build/src'/name)
        assert archive_build_route(archive,routes)==name
        try:archive_build_route(str(base/'archived'/name),routes)
        except ValueError as ex:assert 'Unexpected archived' in str(ex);count+=1
        else:raise AssertionError('Accepted wrong archived route')
        reject(game,[*tokens,archive],'duplicate shared-core objects')
        core=next(r for r in rows if Path(r['file']).name+'.o'==name)
        reject(game,tokens,'no game-local rows',rows=[r for r in rows if r!=core])
        reject(game,tokens,'no game-local rows',rows=[*rows,core])
        reject(game,tokens,'Stale shared Build compile row',rows=[dict(r,directory=str(base/'old')) if r==core else r for r in rows])
        if obj is None:continue
        try:archive_build_route(obj,routes)
        except ValueError as ex:assert 'Unexpected archived state adapter' in str(ex);count+=1
        else:raise AssertionError('Unexpected pre-routed state adapter')
        actual=next(t for t in tokens if norm(t)==norm(obj))
        stale=str(base/'archived'/Path(obj).name)
        reject(game,[stale if t==actual else t for t in tokens],'stale/ambiguous state adapter')
        reject(game,[t for t in tokens if t!=actual],'stale/ambiguous state adapter')
        reject(game,[*tokens,stale],'stale/ambiguous state adapter')
        row=next(r for r in rows if Path(r['file']).name+'.o'==Path(obj).name)
        reject(game,tokens,'Missing current state adapters',rows=[r for r in rows if r!=row])
        reject(game,tokens,'adapter row',rows=[*rows,row])
        reject(game,tokens,'adapter row',rows=[dict(r,directory=str(base/'old')) if r==row else r for r in rows])
    # Exact current Build resource/Classic primitives are now required.
    for unit in ('2d.cpp','a-c.cpp','cache1d.cpp','hightile.cpp','screentext.cpp','dxtfilter.cpp','mutex.cpp'):
        actual=next(t for t in tokens if norm(t).endswith('/'+unit+'.o'))
        stale=str(base/'archived'/(unit+'.o'))
        reason='stale/ambiguous build/src/'+unit
        reject(game,[stale if t==actual else t for t in tokens],reason)
        reject(game,[t for t in tokens if t!=actual],reason)
        reject(game,[*tokens,stale],reason)
    # A different directory with the same current source basename is stale.
    fmt=next(t for t in tokens if t.replace('\\','/').endswith('/formats.cpp.o'))
    reject(game,[t if t!=fmt else str(base/'archived/formats.cpp.o') for t in tokens],'stale/ambiguous audiolib/src/formats.cpp')
    reject(game,[t for t in tokens if t!=fmt],'stale/ambiguous audiolib/src/formats.cpp')
    reject(game,[*tokens,fmt.replace('/','\\')],'duplicate exact link input path')
    reject(game,[*tokens,str(base/'archived/formats.cpp.o')],'stale/ambiguous audiolib/src/formats.cpp')
    vorbis=next(t for t in tokens if t.replace('\\','/').endswith('/vorbis.cpp.o'))
    reject(game,[t if t!=vorbis else str(base/'archived/vorbis.cpp.o') for t in tokens],'stale/ambiguous audiolib/src/vorbis.cpp')
    reject(game,[t for t in tokens if t!=vorbis],'stale/ambiguous audiolib/src/vorbis.cpp')
    reject(game,[*tokens,str(base/'archived/vorbis.cpp.o')],'stale/ambiguous audiolib/src/vorbis.cpp')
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
        # The common Build and game-specific Exhumed common.cpp/timer.cpp
        # now coexist by basename. A Release-style source manifest must
        # identify the latter against the actual pinned legacy reference.
        game_common,=[t for t in tokens if norm(t).endswith('/exhumed-android-objects/common.cpp.o')]
        game_timer,=[t for t in tokens if norm(t).endswith('/exhumed-android-objects/timer.cpp.o')]
        reference=Path(game_common).parent.parent/'Rednukem-reference/source'
        game_sources={game_common:reference/'exhumed/src/common.cpp',game_timer:reference/'exhumed/src/timer.cpp'}
        assert all(path.is_file() for path in game_sources.values())
        def manifest(map_source,input_path=input_source):
            return {**game_sources,before:input_path,mp:map_source}
        validate_plan(game,tokens,rows,libs,sources=manifest(generated),legacy_reference=reference);count+=1
        validate_plan(game,tokens,rows,libs,sources=manifest(original_source),legacy_reference=reference,planned=True);count+=1
        reject(game,tokens,'missing current map source',sources=manifest(original_source),legacy_reference=reference)
        reject(game,tokens,'stale input source',sources=manifest(generated,str(base/'archived/android-input.cpp')),legacy_reference=reference)
        reject(game,tokens,'missing pinned source',sources=manifest(generated))
        for obj,name in ((game_common,'common.cpp.o'),(game_timer,'timer.cpp.o')):
            spoof=manifest(generated);spoof[obj]=base/'source/build/src'/name[:-2]
            reject(game,tokens,'missing/ambiguous game-specific '+name,sources=spoof,legacy_reference=reference)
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
    # The actual historical Release322 graph predates shared fonts; this is
    # the specific stale-cache failure seen when planning Release after 323.
    isfont=lambda row: row['file'].replace('\\','/').endswith(('/textfont.cpp','/smalltextfont.cpp'))
    try:verify_shared_font_compile_graph(release_rows)
    except ValueError as ex:
        assert 'Reconfigure the current Release CMake graph' in str(ex)
        stale=release_rows
    else:
        # A later Release configure updates this same cache. Recreate the
        # prior owner layout in memory, without altering actual build inputs.
        stale=[r for r in release_rows if not isfont(r)]
        for r in release_rows:
            if not isfont(r):continue
            for owner in ('main','voidsw','nblood'):
                stale.append({**r,'command':r['command'].replace('eduke_core.dir',owner+'.dir')})
    try:verify_shared_font_compile_graph(stale)
    except ValueError as ex:assert 'Reconfigure the current Release CMake graph' in str(ex);count+=1
    else:raise AssertionError('Pre-font Release cache unexpectedly accepted')
    # Model only the ownership change using the actual Release main rows.
    # A Debug compile row is never a substitute for a Release owner.
    fonts=[dict(r,command=r['command'].replace('main.dir','eduke_core.dir'))
           for r in stale if isfont(r) and 'main.dir' in r['command']]
    mixed=stale+fonts
    try:verify_shared_font_compile_graph(mixed)
    except ValueError as ex:assert 'no game-local rows' in str(ex);count+=1
    else:raise AssertionError('Duplicate mixed core/local font graph accepted')
    modeled=[r for r in release_rows if not isfont(r)]+fonts
    assert verify_shared_font_compile_graph(modeled)=={'textfont.cpp':['eduke_core'],'smalltextfont.cpp':['eduke_core']};count+=1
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
        release_reference=None
        if game=='exhumed':
            # Use the existing historical manifest reference, not Debug paths.
            game_common,=[v for k,v in mapped.items() if norm(k).endswith('/objects/exhumed/common.cpp.o')]
            release_reference=Path(game_common).parent.parent.parent
        if game=='redneck':
            try:validate_plan(game,clean,modeled,release_libs,sources=mapped)
            except ValueError as ex:assert 'stale input source' in str(ex);count+=1
            else:raise AssertionError('Historical RR input source was not rejected')
            key=next(k for k in mapped if norm(k).endswith('/objects/redneck/in_android.o'))
            mapped[key]=str(release_stage/'redneck-input/in_android.cpp')
        validate_plan(game,clean,modeled,release_libs,sources=mapped,legacy_reference=release_reference);count+=1
        assert rsp.read_bytes()==original
print(f'Legacy link plans: {count} exact real-RSP and mutation checks passed; source RSP bytes unchanged')
