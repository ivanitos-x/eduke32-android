"""Validate a legacy RR/Ex adapter link plan without mutating link inputs.

This checks explicit current-core ownership and current-object routes; it does
not pretend that archived object timestamps prove the source that built them.
The incremental Debug builder can run this CLI against a finished RSP; the
Release adapter mapper can call validate_plan before compiling/linking.
"""
from __future__ import annotations
import argparse
import json
import posixpath
import re
from pathlib import Path

# Deliberately only direct current-main units with proven common ABI. The
# legacy engine and other adapter objects have distinct compilation
# policy and must not be replaced merely because their basenames match.
CURRENT_MAIN_UNITS = (
    # Replayed from exact legacy RSPs; current ARM64 instructions, allocated
    # data/relocations and local state are preserved (only log paths differ).
    'build/src/2d.cpp', 'build/src/a-c.cpp', 'build/src/cache1d.cpp', 'build/src/hightile.cpp',
    'build/src/screentext.cpp', 'build/src/dxtfilter.cpp', 'build/src/mutex.cpp',
    'build/src/cpuid.cpp', 'build/src/animvpx.cpp',
    'build/src/smmalloc.cpp', 'build/src/smmalloc_generic.cpp', 'build/src/smmalloc_tls.cpp',
    'build/src/loguru.cpp', 'mact/src/control.cpp', 'mact/src/joystick.cpp',
    'build/src/clip.cpp', 'build/src/compat.cpp', 'build/src/glsurface.cpp', 'build/src/klzw.cpp',
    'build/src/kplib.cpp', 'build/src/mdsprite.cpp', 'build/src/mhk.cpp',
    'build/src/pngwrite.cpp', 'build/src/polymer.cpp', 'build/src/pragmas.cpp',
    'build/src/scriptfile.cpp', 'build/src/sdlayer.cpp', 'build/src/softsurface.cpp', 'build/src/screenshot.cpp',
    'build/src/palette.cpp', 'build/src/texcache.cpp', 'build/src/vfs.cpp', 'build/src/voxmodel.cpp', 'mact/src/animlib.cpp',
    'mact/src/scriplib.cpp', 'audiolib/src/formats.cpp', 'audiolib/src/vorbis.cpp',
    'audiolib/src/drivers.cpp', 'audiolib/src/fx_man.cpp', 'audiolib/src/music.cpp',
    'audiolib/src/flac.cpp', 'audiolib/src/xmp.cpp',
    # Existing per-client wrappers preserve allocator and public API ownership.
    'android/app/jni/core_sjson_adapter.cpp', 'android/app/jni/core_miniz_adapter.c',
    'android/app/jni/core_stbtt_adapter.cpp', 'android/app/jni/core_md4_adapter.cpp',
    # Exact current337 normalized code/data/relocation proof; retain Ex game-common/timer.
    'build/src/common.cpp', 'build/src/glbuild.cpp', 'build/src/osd.cpp', 'build/src/timer.cpp',
    'audiolib/src/midi.cpp', 'audiolib/src/xa.cpp', 'android/app/jni/core_hash_adapter.cpp',
)
# An archived main implementation either disappears into core, or is
# replaced by a current client-local adapter for the core implementation.
CORE_ONLY = ('crc32', 'fix16', 'textfont', 'smalltextfont')
STATE_ADAPTERS = ('colmatch', 'tilepacker')
SHARED_CORE_OBJECTS = frozenset(unit+'.cpp.o' for unit in CORE_ONLY + STATE_ADAPTERS)
CORE_LIBRARIES = frozenset(('libeduke_core.so','libeduke_gl4es.so','libeduke_menu.so','libSDL2.so'))


def norm(path):
    p=posixpath.normpath(str(path).replace('\\','/'))
    # Windows paths are case-insensitive, POSIX paths are not.
    return p.casefold() if re.match(r'^[A-Za-z]:/',p) else p


def split_quoted(text):
    return [token.replace('"','') for token in re.findall(r'(?:[^\s"]+|"[^\n"]*")+',text)]


def source_path(path):
    value=norm(path)
    if '/android/app/jni/' in value:
        candidate='android/app/jni/'+value.rsplit('/android/app/jni/',1)[-1]
        if candidate in CURRENT_MAIN_UNITS:return candidate
    return value.rsplit('/source/',1)[-1]


def compile_output(row):
    args=row.get('arguments') or split_quoted(row['command'])
    if args.count('-o')!=1 or args.index('-o')+1>=len(args):
        raise ValueError(f'Unexpected compile output for {row["file"]}')
    output=args[args.index('-o')+1]
    if not re.match(r'^(?:[A-Za-z]:/|/)',str(output).replace('\\','/')):
        output=str(row['directory'])+'/'+output
    return output


def object_from_row(row):
    return norm(compile_output(row))


def shared_build_routes(rows):
    """Map archived Build object names to current adapters or None for core-only.

    Derive the active tree and build directory from main, so a copied compile
    row from another configuration cannot legitimize its own stale object.
    """
    anchors=[r for r in rows if source_path(r['file'])=='build/src/compat.cpp'
             and '/cmakefiles/main.dir/' in object_from_row(r).casefold()]
    if len(anchors)!=1:
        raise ValueError('Expected exactly one current main compat.cpp row')
    base=norm(anchors[0]['file']).rsplit('/source/',1)[0]
    cfg=norm(anchors[0]['directory'])
    owners={unit+'.cpp':[] for unit in CORE_ONLY + STATE_ADAPTERS}
    adapters={}
    for row in rows:
        path=norm(row['file'])
        name=path.rsplit('/',1)[-1]
        if name in owners and source_path(path)=='build/src/'+name:
            obj=object_from_row(row)
            target=re.search(r'/cmakefiles/([^/]+)\.dir/',obj,re.IGNORECASE)
            if target is None:
                raise ValueError(f'Cannot identify shared Build compile owner: {obj}')
            owner=target[1].casefold()
            if owner in ('eduke_core','main','voidsw','nblood'):
                if owner=='eduke_core' and (path!=base+'/source/build/src/'+name or norm(row['directory'])!=cfg
                        or not obj.startswith(norm(cfg+'/CMakeFiles/eduke_core.dir')+'/') or not obj.endswith('/source/build/src/'+name+'.o')):
                    raise ValueError(f'Stale shared Build compile row: {obj}')
                owners[name].append(owner)
        elif name in (unit+'_adapter.cpp' for unit in STATE_ADAPTERS):
            unit=name.removesuffix('_adapter.cpp')
            obj=object_from_row(row)
            expected=norm(cfg+f'/CMakeFiles/eduke_{unit}_adapter.dir/{name}.o')
            if (path!=base+'/android/app/jni/'+name or norm(row['directory'])!=cfg
                    or obj!=expected or unit in adapters):
                raise ValueError(f'Stale or ambiguous {unit} adapter row: {obj}')
            adapters[unit]=compile_output(row)
    if any(v!=['eduke_core'] for v in owners.values()):
        raise ValueError('Stale Android compile database: shared Build units must have exactly one eduke_core compile row and no game-local rows. '
                         'Reconfigure the current Release CMake graph before planning adapters. Found owners: '+str(owners))
    if adapters.keys()!=set(STATE_ADAPTERS):
        raise ValueError('Missing current state adapters: '+str(sorted(set(STATE_ADAPTERS)-adapters.keys())))
    return {unit+'.cpp.o':adapters.get(unit) for unit in CORE_ONLY + STATE_ADAPTERS}


def verify_shared_font_compile_graph(rows):
    # Preserve the existing font preflight API for external build scripts.
    shared_build_routes(rows)
    return {name:['eduke_core'] for name in ('textfont.cpp','smalltextfont.cpp')}


def archive_build_route(token, routes):
    """Only the precise archived main path may be omitted or redirected."""
    path=norm(token)
    name=path.rsplit('/',1)[-1]
    if name not in routes:
        if name.removesuffix('.cpp.o').removesuffix('_adapter') in STATE_ADAPTERS:
            raise ValueError(f'Unexpected archived state adapter: {token}')
        return None
    if '/cmakefiles/main.dir/' not in path.casefold() or not path.endswith('/source/build/src/'+name):
        raise ValueError(f'Unexpected archived shared Build object: {token}')
    return name


def current_main_objects(rows):
    anchors=[r for r in rows if source_path(r['file'])=='build/src/compat.cpp'
             and '/cmakefiles/main.dir/' in object_from_row(r).casefold()]
    if len(anchors)!=1:raise ValueError('Expected exactly one current main compat.cpp row')
    base=norm(anchors[0]['file']).rsplit('/source/',1)[0]
    cfg=norm(anchors[0]['directory'])
    out={}
    for row in rows:
        # Some rows use relative -o paths; normalize to the actual compile
        # directory rather than assuming that the repository is the cwd.
        obj=object_from_row(row)
        if '/CMakeFiles/main.dir/' not in obj and '/cmakefiles/main.dir/' not in obj:
            continue
        source=source_path(row['file'])
        if source not in CURRENT_MAIN_UNITS:
            continue
        if source.startswith('android/app/jni/'):
            expected=norm(cfg+'/CMakeFiles/main.dir/'+source.rsplit('/',1)[-1]+'.o')
            if norm(row['file'])!=base+'/'+source or norm(row['directory'])!=cfg or obj!=expected:
                raise ValueError(f'Stale JNI wrapper compile row for {source}: {obj}')
        if source in out:
            raise ValueError(f'Ambiguous current main compile command for {source}')
        out[source]=obj
    missing=set(CURRENT_MAIN_UNITS)-out.keys()
    if missing:raise ValueError(f'Missing current main compile commands: {sorted(missing)}')
    return out


def validate_plan(game, tokens, rows, library_dir, *, sources=None, planned=False, check_files=False,
                  session_stage=None, legacy_reference=None, menu_stage=None, art_metadata_stage=None, selection_stage=None, music_stage=None, input_stage=None):
    """Return a deterministic summary; never rewrite the supplied token sequence.

    sources: optional object-path -> compile source map, for Release planned
    jobs or a preserved manifest. Without a manifest, only the proven Debug
    adapter-stage route can be asserted, not the object's historical source.
    session_stage optionally identifies the approved bootstrap/scanner cache.
    Release callers provide both their stage and the pinned legacy reference;
    Debug callers provide the last approved session stage, which may be reused
    across checkpoints only when its native session sources are unchanged.
    menu_stage similarly identifies the approved generated menu cache.
    """
    if game not in ('redneck','exhumed'):raise ValueError(f'Invalid legacy game {game}')
    original=[str(t) for t in tokens]
    paths=[t for t in original if t.endswith(('.o','.a','.so'))]
    normalized=[norm(t) for t in paths]
    if len(normalized)!=len(set(normalized)):
        raise ValueError(f'{game}: duplicate exact link input path')
    objects=[t for t in paths if t.endswith('.o')]
    libraries=[t for t in paths if t.endswith('.so')]
    names=lambda t: norm(t).rsplit('/',1)[-1]
    by_name={name:[t for t in objects if names(t)==name] for name in set(map(names,objects))}
    forbidden=set(by_name)&SHARED_CORE_OBJECTS
    if forbidden:raise ValueError(f'{game}: duplicate shared-core objects: {sorted(forbidden)}')
    for lib in sorted(CORE_LIBRARIES):
        candidates=[t for t in libraries if names(t).casefold()==lib.casefold()]
        expected=norm(str(library_dir)+'/'+lib)
        if len(candidates)!=1 or norm(candidates[0])!=expected:
            raise ValueError(f'{game}: expected exact current shared library {expected}, found {candidates}')
    if '-Wl,--no-undefined' not in original:
        raise ValueError(f'{game}: missing no-undefined linker guard')
    if 'main-core_md4_adapter.cpp.o' in by_name:
        raise ValueError(f'{game}: stale/ambiguous android/app/jni/core_md4_adapter.cpp: archived alias')
    source_map={norm(k):norm(v) for k,v in (sources or {}).items()}
    aliases={'hash-main.o':'android/app/jni/core_hash_adapter.cpp','fixed-osd.cpp-main.o':'build/src/osd.cpp','main-xa.cpp.o':'audiolib/src/xa.cpp'}
    for alias,source in aliases.items():
        if alias in by_name:raise ValueError(f'{game}: stale/ambiguous {source}: archived alias')
    if 'main.o' in by_name:
        raise ValueError(f'{game}: stale/ambiguous build/src/glbuild.cpp: archived alias')
    for source,expected in current_main_objects(rows).items():
        name=source.rsplit('/',1)[-1]+'.o'
        candidates=by_name.get(name,[])
        # Exhumed owns game-specific common.cpp/timer.cpp independently of
        # Build's implementation. Do not confuse their identical basenames.
        if game=='exhumed' and source in ('build/src/common.cpp','build/src/timer.cpp'):
            if sources is None:
                archive_dirs={norm(t).rsplit('/',1)[0] for t in objects
                              if posixpath.basename(posixpath.dirname(norm(t)))=='exhumed-android-objects'}
                if len(archive_dirs)!=1 or not next(iter(archive_dirs)).endswith('/android/build/repro168/migration/exhumed-android-objects'):
                    raise ValueError(f'{game}: missing/ambiguous pinned game-object archive: {archive_dirs}')
                game_candidates=[t for t in candidates if norm(t)==next(iter(archive_dirs))+'/'+name]
            else:
                if legacy_reference is None:raise ValueError(f'{game}: missing pinned source for {name}')
                legacy_source=norm(legacy_reference)+'/exhumed/src/'+name[:-2]
                game_candidates=[t for t in candidates if source_map.get(norm(t))==legacy_source
                                 and (session_stage is None or norm(t)==norm(session_stage)+'/objects/exhumed/'+name)]
            if len(game_candidates)!=1:raise ValueError(f'{game}: missing/ambiguous game-specific {name}: {game_candidates}')
            candidates=[t for t in candidates if t not in game_candidates]
        if len(candidates)!=1 or norm(candidates[0])!=expected:
            raise ValueError(f'{game}: stale/ambiguous {source}: {candidates}; expected {expected}')
    for name,expected in shared_build_routes(rows).items():
        if expected is None:continue
        expected=norm(expected)
        candidates=by_name.get(expected.rsplit('/',1)[-1],[])
        if len(candidates)!=1 or norm(candidates[0])!=expected:
            raise ValueError(f'{game}: stale/ambiguous state adapter for {name}: {candidates}; expected {expected}')
    def unique(names):
        candidates=[t for name in names for t in by_name.get(name,[])]
        if len(candidates)!=1:raise ValueError(f'{game}: missing/ambiguous game adapter {names}: {candidates}')
        return candidates[0]
    routes={}
    if game=='redneck':
        inp=unique(('in_android.o',))
        source=source_map.get(norm(inp))
        if sources is not None:
            if not source or not (source.endswith('/redneck-input/in_android.cpp') or
                                  (planned and source.endswith('/migration-0.12/redneck-shared-input.cpp'))):
                raise ValueError(f'{game}: stale input source {source}')
        elif '/redneck-input/' not in norm(inp):
            raise ValueError(f'{game}: missing current Debug input staging route: {inp}')
        if input_stage is not None:
            stage=norm(input_stage)
            expected=stage+('/redneck-input/' if sources is None else '/objects/redneck/')+'in_android.o'
            if norm(inp)!=expected:
                raise ValueError(f'{game}: stale input object {inp}; expected {expected}')
            if sources is not None:
                expected_src=(norm(Path(__file__).resolve().parent/'migration-0.12/redneck-shared-input.cpp')
                              if planned else stage+'/redneck-input/in_android.cpp')
                if source!=expected_src:
                    raise ValueError(f'{game}: stale input source; expected {expected_src}')
        routes['input']=norm(inp)
    else:
        mp=unique(('map.o','map.cpp.o'));inp=unique(('android-input.o','android-input.cpp.o'))
        if sources is not None:
            map_source=source_map.get(norm(mp));input_source=source_map.get(norm(inp))
            if not map_source or not (map_source.endswith('/map-gestures/map.cpp') or map_source.endswith('/exhumed-map/map.cpp') or
                                      (planned and map_source.endswith('/exhumed/src/map.cpp'))):
                raise ValueError(f'{game}: missing current map source {map_source}')
            if not input_source or not input_source.endswith('/migration-0.12/exhumed-android-input.cpp'):
                raise ValueError(f'{game}: stale input source {input_source}')
        elif '/exhumed-map/' not in norm(mp) or '/exhumed-map/' not in norm(inp):
            raise ValueError(f'{game}: missing current Debug map/input staging route')
        routes.update({'map':norm(mp),'input':norm(inp)})
    if session_stage is not None:
        bootstrap=unique(('bootstrap.o',))
        scanner=unique((game+'-grpscan.o',))
        # Refuse basename lookalikes from historical archives, including a
        # different game's scanner. A separate explicit stage permits safe
        # reuse on subsequent builds without guessing from version numbers.
        stage=norm(session_stage)
        expected_boot=stage+('/bootstrap.o' if sources is None else '/objects/shared/bootstrap.o')
        expected_scan=stage+('/saf-adapters/' if sources is None else '/objects/'+game+'/')+game+'-grpscan.o'
        if norm(bootstrap)!=expected_boot:
            raise ValueError(f'{game}: stale bootstrap object {bootstrap}; expected {expected_boot}')
        if norm(scanner)!=expected_scan:
            raise ValueError(f'{game}: stale group scanner object {scanner}; expected {expected_scan}')
        other='exhumed' if game=='redneck' else 'redneck'
        if by_name.get(other+'-grpscan.o'):
            raise ValueError(f'{game}: unexpected cross-game group scanner')
        if sources is not None:
            if legacy_reference is None:
                raise ValueError(f'{game}: missing pinned legacy reference')
            anchor,=[r for r in rows if source_path(r['file'])=='build/src/compat.cpp'
                     and '/cmakefiles/main.dir/' in object_from_row(r).casefold()]
            current_root=norm(anchor['file']).rsplit('/source/',1)[0]
            expected_boot_src=current_root+'/android/app/jni/main.cpp'
            if source_map.get(norm(bootstrap))!=expected_boot_src:
                raise ValueError(f'{game}: stale bootstrap source; expected {expected_boot_src}')
            expected_scan_src=(norm(legacy_reference)+('/rr/' if game=='redneck' else '/exhumed/')+'src/grpscan.cpp'
                               if planned else stage+'/grpscan/'+game+'-grpscan.cpp')
            if source_map.get(norm(scanner))!=expected_scan_src:
                raise ValueError(f'{game}: stale group scanner source; expected {expected_scan_src}')
        routes.update({'bootstrap':norm(bootstrap),'grpscan':norm(scanner)})
    if menu_stage is not None:
        menu_dir,menu_name,object_name,folder=(
            ('shared-menus','menus.cpp','menus.o','rr') if game=='redneck' else
            ('exhumed-menu','menu.cpp','menu.cpp.o','exhumed'))
        menu=unique((object_name,))
        stage=norm(menu_stage)
        expected=stage+('/'+menu_dir+'/' if sources is None else '/objects/'+game+'/')+object_name
        if norm(menu)!=expected:
            raise ValueError(f'{game}: stale menu object {menu}; expected {expected}')
        if sources is not None:
            if legacy_reference is None:
                raise ValueError(f'{game}: missing pinned legacy reference')
            expected_src=(norm(legacy_reference)+'/'+folder+'/src/'+menu_name if planned
                          else stage+'/'+menu_dir+'/'+menu_name)
            if source_map.get(norm(menu))!=expected_src:
                raise ValueError(f'{game}: stale menu source; expected {expected_src}')
        routes['menu']=norm(menu)
    if selection_stage is not None and game=='redneck':
        sector=unique(('sector.o',))
        stage=norm(selection_stage)
        expected=stage+('/shared-menus/' if sources is None else '/objects/redneck/')+'sector.o'
        if norm(sector)!=expected:
            raise ValueError(f'{game}: stale selection object {sector}; expected {expected}')
        if sources is not None:
            if legacy_reference is None:
                raise ValueError(f'{game}: missing pinned legacy sector source')
            expected_src=(norm(legacy_reference)+'/rr/src/sector.cpp' if planned
                          else stage+'/shared-menus/sector.cpp')
            if source_map.get(norm(sector))!=expected_src:
                raise ValueError(f'{game}: stale selection source; expected {expected_src}')
        routes['selection']=norm(sector)
    if music_stage is not None:
        folder,name,obj,game_folder=(('menu-music','sounds.cpp','sounds.o','rr') if game=='redneck'
                                    else ('exhumed-menu','cd.cpp','cd.cpp.o','exhumed'))
        music=unique((obj,))
        stage=norm(music_stage)
        expected=stage+('/'+folder+'/' if sources is None else '/objects/'+game+'/')+obj
        if norm(music)!=expected:
            raise ValueError(f'{game}: stale music object {music}; expected {expected}')
        if sources is not None:
            if legacy_reference is None:
                raise ValueError(f'{game}: missing pinned legacy music source')
            expected_src=(norm(legacy_reference)+'/'+game_folder+'/src/'+name if planned
                          else stage+'/'+folder+'/'+name)
            if source_map.get(norm(music))!=expected_src:
                raise ValueError(f'{game}: stale music source; expected {expected_src}')
        routes['music']=norm(music)
    if art_metadata_stage is not None:
        tile=unique(('tiles.cpp.o',))
        expected=norm(art_metadata_stage)+'/legacy-art-metadata/tiles.cpp.o'
        if sources is not None:
            # Release uses its existing current-main tiles policy, not Debug archive.
            row,=[r for r in rows if source_path(r['file'])=='build/src/tiles.cpp' and '/cmakefiles/main.dir/' in object_from_row(r)]
            expected=object_from_row(row)
        if norm(tile)!=expected:
            raise ValueError(f'{game}: stale ART metadata object {tile}; expected {expected}')
        routes['art_metadata']=norm(tile)
    if check_files:
        missing=[p for p in paths if not Path(p).is_file()]
        if missing:raise ValueError(f'{game}: missing link inputs: {missing}')
    return {'game':game,'objects':len(objects),'shared_libraries':sorted(CORE_LIBRARIES),
            'current_direct_units':len(CURRENT_MAIN_UNITS),'routes':routes}


def library_dir(commands):
    cache=(commands.parent/'CMakeCache.txt').read_text()
    return re.search(r'^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)$',cache,re.M)[1].strip()


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('game',choices=('redneck','exhumed'))
    p.add_argument('rsp',type=Path)
    p.add_argument('commands',type=Path)
    p.add_argument('--manifest',type=Path,help='Release compile-manifest.json')
    p.add_argument('--planned',action='store_true',help='Allow ungenerated Release plan sources (not actual RSP audit)')
    p.add_argument('--check-files',action='store_true')
    p.add_argument('--session-stage',type=Path,help='Approved stage owning bootstrap and group scanner objects')
    p.add_argument('--legacy-reference',type=Path,help='Pinned reference root for Release scanner/menu source')
    p.add_argument('--menu-stage',type=Path,help='Approved stage owning the generated legacy menu object')
    p.add_argument('--art-metadata-stage',type=Path,help='Approved stage owning the historical ART metadata object')
    p.add_argument('--selection-stage',type=Path,help='Approved stage owning the generated Redneck selection object')
    p.add_argument('--input-stage',type=Path,help='Exact stage owning the Redneck input object')
    p.add_argument('--music-stage',type=Path,help='Approved pinned legacy music object stage')
    opt=p.parse_args()
    sources=None
    if opt.manifest:
        manifest=json.loads(opt.manifest.read_text())
        sources={opt.manifest.parent/k:v['source'] for k,v in manifest.items()}
    summary=validate_plan(opt.game,split_quoted(opt.rsp.read_text()),json.loads(opt.commands.read_text()),
                          library_dir(opt.commands),sources=sources,planned=opt.planned,check_files=opt.check_files,
                          session_stage=opt.session_stage,legacy_reference=opt.legacy_reference,menu_stage=opt.menu_stage,art_metadata_stage=opt.art_metadata_stage,selection_stage=opt.selection_stage,music_stage=opt.music_stage,input_stage=opt.input_stage)
    print(json.dumps(summary,sort_keys=True))

if __name__=='__main__':main()
