"""Build both legacy adapters without any previous build directory or response file."""
from pathlib import Path
import subprocess
from legacy_menu_source import patch_order, replay_patches, normalized, sha

# Preserve the order of the proven 342 link. Only current compiler outputs,
# generated adapters and the per-game pinned source tree are valid owners.
ENGINE = """
2d a-c animvpx baselayer cache1d clip colmatch_adapter common communityapi compat cpuid defs dxtfilter enet engine
glbuild glsurface core_hash_adapter hightile klzw kplib loguru core_md4_adapter mdsprite mhk mmulti mutex osd
palette pngwrite polymer polymost pragmas rev screenshot screentext scriptfile sdlayer core_sjson_adapter
smmalloc smmalloc_generic smmalloc_tls softsurface texcache tilepacker_adapter tiles timer vfs voxmodel
core_miniz_adapter.c animlib control joystick keyboard scriplib driver_adlib driver_sdl driver_sf2 drivers
flac formats fx_man gmtimbre midi multivoc music vorbis xa xmp imgui imgui_demo imgui_draw core_stbtt_adapter
imgui_impl_opengl3 imgui_impl_sdl2 imgui_tables imgui_widgets polymost1Frag.glsl polymost1Vert.glsl glad.c
""".split()
GAMES = {
    'redneck': """actors anim cheats cmdline common config demo filestream game gamedef gameexec gamestructures
        gamevars global grpscan in_android input menus namesdyn net osdcmds osdfuncs player playmve premap
        rrdh rts savegame sbar screens screentext sector sounds soundsdyn winbits""".split(),
    'exhumed': """aistuff anims anubis bubbles bullet cd common config enginesubs exhumed exscript fish grenade
        grpscan gun init input items lavadude light lighting lion map memorystream menu mono move movie
        mummy network object osdcmds player queen ra ramses random rat record rex roach runlist save
        scorp sequence serial set snake sound spider status stream switch text2 timer trigdat version view wasp""".split(),
}
PATCHED = {
    'redneck': {'demo','game','playmve','premap','savegame','screens','screentext'},
    'exhumed': {'exhumed','player','view'},
}
PINS = {
    'demo':'fc3074a342f32cae521dd1eedcab7b3a3f3a20d0ae34f71639fe22dc11e9ffcd',
    'game':'b909b0d5033cfd4a7d1ab755081af283526f4dd39d7b7f1729ca6e5aa9b09ef6',
    'playmve':'ad43b18347563f45017ecb7888523c3e2f957d7005a5805b8291eadbfb715264',
    'premap':'5f7964049ddb68d8909582cbe824931a7f34a03e1d0e34b8e7d845ac79a18204',
    'savegame':'88db25ace0276887c7bdfdc904c63a63eb881c2f0ed589d45ee2c6421812ebbb',
    'screens':'c0d0cd316a77d569ad88f02e6ce30778c40cae44bcc750bee5dee49230655e6b',
    'screentext':'f5af9a123fdf89138234f816061ecfbc03cf870416d06412c960a674c95f794a',
    'exhumed':'55f4bba5eca1181a9c02b559f000c519b0ecf00a9ba52d86f619294a3030c110',
    'player':'cc167a8636d82a8dcba6a397e6be9d3ff8b8ebe4d56c8c827675f8a97b5a58fa',
    'view':'8e2a4e66e92958845da7c346eac76dc26cf12529df6c996d5eabbc318f689e3e',
}

def patched_source(game, source):
    android=Path(__file__).resolve().parent
    rr=game=='redneck'
    patches=patch_order(android,'rebuild-rednukem-menus.ps1' if rr else 'rebuild-exhumed-menu.ps1')
    if rr: patches.append('rednukem-menu-music.patch')
    data=replay_patches(source.read_bytes(),'rr' if rr else 'exhumed',source.name,android,patches)
    if source.stem in ('game','view'):
        # Apply the same camera hooks used by the ordinary legacy build.
        cmd = """[Console]::InputEncoding=[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
        . ./tile-inspector-legacy.ps1
        [Console]::Write((Add-LegacyTileInspector -Source ([Console]::In.ReadToEnd()) -Game %s))""" % game
        data=subprocess.run(['pwsh','-NoProfile','-NonInteractive','-Command',cmd],
                            cwd=android,input=data,stdout=subprocess.PIPE,check=True).stdout
    data=normalized(data)
    if sha(data)!=PINS[source.stem]:
        raise ValueError('Revalidate generated source '+source.name+' '+sha(data))
    return data

def engine_plan(row_for, obj, compile_job, routes, stage, debug, planned):
    result=['-shared','-Wl,--no-undefined','-Wl,--error-limit=0']
    for unit in ENGINE:
        if unit in ('colmatch_adapter','tilepacker_adapter'):
            result.append(Path(routes[unit.removesuffix('_adapter')+'.cpp.o']))
            continue
        name=unit if unit.endswith('.c') else unit+'.cpp'
        row=row_for(name,"core" if unit=="gmtimbre" else "main",suffix="/source/build/src/common.cpp" if unit=="common" else None)
        if unit=='driver_sdl':
            result.append(compile_job('shared',row['file'],row=row,legacy=True,label='legacy-driver_sdl.o'))
        elif debug and unit=='tiles':
            from legacy_art_metadata_source import legacy_art_metadata_source
            data=legacy_art_metadata_source(Path(__file__).resolve().parents[1])
            src=Path(row['file'])
            if not planned:
                src=stage/'legacy-art-metadata/tiles.cpp'
                src.parent.mkdir(parents=True,exist_ok=True)
                src.write_bytes(data)
            result.append(compile_job('shared',src,row=row,label='tiles.cpp.o'))
        else:
            result.append(obj(row))
    bootstrap=row_for('main.cpp',suffix='/android/app/jni/main.cpp')
    result.append(compile_job('shared',bootstrap['file'],row=bootstrap,legacy=True,label='bootstrap.o'))
    return result

def adapter_units(game):
    rr=game=='redneck'
    for unit in GAMES[game]:
        folder=game+'-android-objects'
        label=unit+('.o' if rr else '.cpp.o')
        if unit in ('config','osdcmds'):
            folder='keyboard'
            label=game+'-'+unit+'.o'
        elif unit=='grpscan':
            folder='saf-adapters'
            label=game+'-grpscan.o'
        elif not rr and unit in ('map','gun'):
            folder='exhumed-map'
            label=unit+'.o'
        elif rr and unit=='in_android': folder='redneck-input'
        elif rr and unit=='sounds': folder='menu-music'
        elif rr and unit in ('menus','sector'): folder='shared-menus'
        elif not rr and unit in ('menu','cd'): folder='exhumed-menu'
        yield folder,label
    if not rr: yield 'exhumed-map','android-input.o'

def finish_plan(result,lib,row_for,obj,stage,planned):
    mapping=stage/'legacy-sdl-private.map'
    if not planned:
        mapping.write_text('{ local: AndroidDrawableFrame; };\n')
    result.extend([lib/'libSDL2.so',lib/'libeduke_gl4es.so','-llog','-landroid','-ldl','-lEGL','-lGLESv2','-lm',
                   '-latomic',obj(row_for('mp3.cpp')),lib/'libeduke_menu.so',obj(row_for('pcm_adapter.cpp','core')),
                   lib/'libeduke_core.so','-Wl,--version-script='+mapping.as_posix()])
