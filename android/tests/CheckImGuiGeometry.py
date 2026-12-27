"""Check an isolated geometry-only transition from the preceding APK or native zip."""
from argparse import ArgumentParser
from pathlib import Path
import re
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require

parser = ArgumentParser(description=__doc__)
parser.add_argument('baseline', type=Path)
parser.add_argument('candidate', type=Path)
parser.add_argument('ndk_tools', type=Path)
args = parser.parse_args()
header = Path(__file__).resolve().parents[2] / 'source/imgui/src/imgui_geometry.h'
api = set(re.findall(r'\b(AndroidIm\w+)\(', header.read_text()))
stroke = {'AndroidImStroke', 'AndroidImFillFringe'}
require(len(api) == 15 and stroke <= api, 'unexpected geometry interface')
old = inspect(args.baseline, args.ndk_tools, lambda _: True)
new = inspect(args.candidate, args.ndk_tools, lambda _: True)
previous = api.intersection(old[CORE][1])
require(not previous or previous == api - stroke, 'expected pre-geometry or pre-stroke baseline')
delta = api - previous
for name in (CORE,) + CLIENTS:
    deps, exports, imports = old[name]
    owned, referenced = (exports, imports) if name == CORE else (imports, exports)
    require(api.intersection(owned) == previous and not api.intersection(referenced), f'{name}: invalid baseline ownership')
    if name == CORE:
        exports = exports | delta
        # Only dependencies of the isolated ARM64 CPU object. Existing imports must remain.
        for sym in new[name][2] - imports:
            require(sym.split('@')[0] in ('__assert2', '__stack_chk_fail'), f'new core dependency {sym}')
        imports = imports | new[name][2]
    else:
        require('libeduke_core.so' in deps, f'{name}: missing core dependency')
        imports = imports | delta
    for label, expected, actual in zip(('dependencies', 'exports', 'imports'), (deps, exports, imports), new[name]):
        require(actual == expected, f'{name}: unexpected {label} delta {sorted(actual ^ expected)[:10]}')
print('PASS 15 core geometry functions, five exact client import sets and previous client ABI')
