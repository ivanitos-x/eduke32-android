"""Compare palette-only or combined stroke + palette ARM64 APK/native zip inputs."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require

parser = ArgumentParser(description=__doc__)
parser.add_argument('baseline', type=Path)
parser.add_argument('candidate', type=Path)
parser.add_argument('ndk_tools', type=Path)
args = parser.parse_args()
old = inspect(args.baseline, args.ndk_tools, lambda _: True)
new = inspect(args.candidate, args.ndk_tools, lambda _: True)
palette = {'AndroidImPaletteDark', 'AndroidImPaletteClassic', 'AndroidImPaletteLight'}
stroke = {'AndroidImStroke', 'AndroidImFillFringe'}
delta = new[CORE][1] - old[CORE][1]
require(delta in (palette, palette | stroke), f'unexpected new exports {delta}')
for name in (CORE,) + CLIENTS:
    deps, exports, imports = old[name]
    require(not delta.intersection(exports | imports), f'{name}: unexpected previous ownership')
    if name == CORE:
        exports = exports | delta
    else:
        require('libeduke_core.so' in deps, f'{name}: absent core')
        imports = imports | delta
    for label, expected, actual in zip(('dependencies', 'exports', 'imports'), (deps, exports, imports), new[name]):
        require(actual == expected, f'{name}: unexpected {label} delta {sorted(actual ^ expected)[:10]}')
print(f'PASS {len(delta)} new core exports, all five client ABIs preserved, no reverse imports')
