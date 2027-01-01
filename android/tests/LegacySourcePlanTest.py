"""Audit both final source-only adapter links and their actual compile manifest."""
from pathlib import Path
import argparse
import hashlib
import json
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from legacy_link_plan import library_dir, norm, object_from_row, split_quoted, validate_plan
from legacy_redneck_touch_source import current_input
from legacy_source_plan import GAMES, PATCHED, PINS

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--stage', required=True, type=Path)
parser.add_argument('--commands', required=True, type=Path)
parser.add_argument('--legacy-reference', required=True, type=Path)
args = parser.parse_args()
stage = args.stage.resolve()
commands = args.commands.resolve()
rows = json.loads(commands.read_text())
libraries = library_dir(commands)
compiled = {object_from_row(r) for r in rows}
manifest = json.loads((stage/'compile-manifest.json').read_text())
sources = {}
for rel, info in manifest.items():
    obj = (stage/rel).resolve()
    assert obj.is_relative_to(stage/'objects') and obj.is_file(), obj
    flags = info['flags']
    src = Path(info['source'])
    assert Path(flags[flags.index('-c')+1]) == src
    assert Path(flags[flags.index('-o')+1]) == obj
    assert hashlib.sha256(src.read_bytes()).hexdigest() == info['sha256']
    if src.parent.parent == stage/'patched':
        assert src.stem in PATCHED[src.parent.name]
        assert info['sha256'] == PINS[src.stem]
    sources[obj] = src
assert (stage/'redneck-input/in_android.cpp').read_bytes() == current_input(Path(__file__).resolve().parents[1])
mode = 'debug' if 'CMAKE_BUILD_TYPE:STRING=Debug' in (commands.parent/'CMakeCache.txt').read_text() else 'release'
used = set()
for game in GAMES:
    tokens = split_quoted((stage/(game+'-'+mode+'.rsp')).read_text())
    objects = {Path(t) for t in tokens if t.endswith('.o')}
    used.update(objects.intersection(sources))
    assert not [p for p in objects if p not in sources and norm(p) not in compiled]
    assert len(objects) == {'redneck':118, 'exhumed':143}[game]
    assert [t for t in tokens if t.startswith('-Wl,--version-script=')] == [
        '-Wl,--version-script='+(stage/'legacy-sdl-private.map').as_posix()]
    options = dict(sources=sources, check_files=True, legacy_reference=args.legacy_reference.resolve(),
                   session_stage=stage, menu_stage=stage, selection_stage=stage,
                   music_stage=stage, input_stage=stage)
    summary = validate_plan(game,tokens,rows,libraries,**options)
    assert summary['objects'] == len(objects)
    if game == 'redneck':
        obj = stage/'objects/redneck/in_android.o'
        stale = stage.parent/'old/redneck-input/in_android.o'
        cases = [
            ([str(stale) if norm(x)==norm(obj) else x for x in tokens], {**sources, stale:sources[obj]}, 'stale input object'),
            (tokens, {**sources, obj:stale.with_suffix('.cpp')}, 'stale input source'),
        ]
        for trial, mapped, reason in cases:
            try:
                validate_plan(game, trial, rows, libraries, **dict(options, sources=mapped, check_files=False))
            except ValueError as error:
                assert reason in str(error), error
            else:
                raise AssertionError(reason)
    print(game, len(objects), 'current objects')
assert used == set(sources)
print('PASS both legacy links, generated inputs, compiler ownership and stale route rejection')

# Check the shipped dynamic interface, not just the CMake source lists.
import subprocess
compiler = split_quoted(rows[0]['command'])[0]
nm = Path(compiler).with_name('llvm-nm.exe')
for client in ('main','voidsw','nblood','redneck','exhumed','eduke_core'):
    directory = stage/'saf-adapters/arm64-v8a' if client in GAMES else Path(libraries)
    so = directory/('lib'+client+'.so')
    lines = subprocess.check_output([nm,'-D','--format=posix',so],text=True).splitlines()
    symbols = {line.split()[0]:line.split()[1] for line in lines}
    for fn in ('open_buf','read','seek','close'):
        name = 'mp3dec_ex_'+fn
        assert symbols.get(name) == ('T' if client=='eduke_core' else 'U'), (so,name)
print('PASS all five clients import the shared MP3 decoder')
