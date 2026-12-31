"""Exact 341 RSP substitutions and prospective release source route, no linking."""
import sys,json,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
sys.path.insert(1,sys.argv[4])
from legacy_link_plan import validate_plan,split_quoted,norm,library_dir
from legacy_music_source import legacy_music_source,PINS
base,stage,reference,canonical=map(Path,sys.argv[1:5])
cfg=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a/compile_commands.json';rows=json.loads(cfg.read_text());libs=library_dir(cfg)
sha=lambda b:hashlib.sha256(b).hexdigest()
for game,folder,obj,src,wanted in [('redneck','menu-music','sounds.o','sounds.cpp','19dbb7fa3adee62cca9f2221f10587a5bcde87e25437e7e0bd4295d235808968'),('exhumed','exhumed-menu','cd.cpp.o','cd.cpp','fb7078f59c5e70d903f109ac5d272287b8f457f9d4750091a9135d4ea831817d')]:
    rsp=base/f'android/build/core-341-combined-legacy/{game}-341.rsp'
    original=rsp.read_bytes();tokens=split_quoted(original.decode());old,=[t for t in tokens if norm(t).endswith('/'+obj)]
    assert sha(Path(old).with_name(src).read_bytes().replace(b'\r\n',b'\n'))==PINS[game][4]
    assert legacy_music_source(reference,game,canonical)==(stage/folder/src).read_bytes()
    new=stage/folder/obj;assert sha(new.read_bytes())==wanted
    updated=[str(new) if t==old else t for t in tokens];assert sum(a!=b for a,b in zip(tokens,updated))==1
    result=validate_plan(game,updated,rows,libs,check_files=True,music_stage=stage)
    assert result['current_direct_units']==53 and result['objects']==(118 if game=='redneck' else 143) and result['routes']['music']==norm(new)
    try:validate_plan(game,tokens,rows,libs,music_stage=stage)
    except ValueError as ex:assert 'stale music object' in str(ex)
    else:raise AssertionError('stale music object accepted')
    model=stage/'release-model';rel=model/'objects'/game/obj
    release=[str(rel) if t==old else t for t in tokens]
    sources={str(rel):reference/PINS[game][0]/'src'/src}
    if game=='redneck':
        inp,=[t for t in tokens if norm(t).endswith('/in_android.o')]
        sources[inp]=model/'redneck-input/in_android.cpp'
    else:
        for t in tokens:
            n=norm(t)
            if n.endswith('/map.o'):sources[t]=model/'map-gestures/map.cpp'
            if n.endswith('/android-input.o'):sources[t]=model/'migration-0.12/exhumed-android-input.cpp'
            if '/exhumed-android-objects/' in n and n.endswith(('/common.cpp.o','/timer.cpp.o')):sources[t]=reference/'exhumed/src'/Path(t).name[:-2]
    opts=dict(sources=sources,legacy_reference=reference,music_stage=model)
    assert validate_plan(game,release,rows,libs,planned=True,**opts)['routes']['music']==norm(rel)
    try:validate_plan(game,release,rows,libs,planned=False,**opts)
    except ValueError as ex:assert 'stale music source' in str(ex)
    else:raise AssertionError('ungenerated source accepted')
    sources[str(rel)]=model/folder/src
    assert validate_plan(game,release,rows,libs,planned=False,**opts)['routes']['music']==norm(rel)
    assert rsp.read_bytes()==original
    print('PASS exact 341',game,'music object + canonical source + planned/generated Release route')
