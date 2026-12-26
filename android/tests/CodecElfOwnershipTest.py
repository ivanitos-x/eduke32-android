"""Compare native LZ4/xxHash ownership before and after shared-core linking.

Usage: python CodecElfOwnershipTest.py BASELINE_APK CANDIDATE_APK NDK_BIN
       python CodecElfOwnershipTest.py BASELINE_APK BASELINE_APK NDK_BIN --baseline-only
Run separately for ordinary Debug and SAF Debug. This tests ELF linkage,
not runtime ABI or behavior; use CommonCodecParityTest.c for those checks.
"""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import re
import subprocess

CORE = 'eduke_core'
CLIENTS = ('main', 'voidsw', 'nblood', 'redneck', 'exhumed')

def require(ok, message):
    if not ok:
        raise SystemExit(message)

def codec(name):
    return name.startswith(('LZ4_', 'XXH'))

def tool_path(directory, name):
    p = directory / name
    return p if p.is_file() else p.with_suffix('.exe')

def inspect(apk, tools, symbol_filter=codec):
    results = {}
    with TemporaryDirectory(prefix='codec-elf-') as temporary, ZipFile(apk) as archive:
        for library in (CORE,) + CLIENTS:
            name = f'lib{library}.so'
            path = Path(temporary) / name
            path.write_bytes(archive.read('lib/arm64-v8a/' + name))
            headers = subprocess.check_output([str(tool_path(tools, 'llvm-readelf')), '-h', '-d', str(path)], text=True)
            require('AArch64' in headers, f'{name}: not ARM64')
            needed = set(re.findall(r'NEEDED.*?\[([^]]+)\]', headers))
            defined, imported = set(), set()
            for line in subprocess.check_output([str(tool_path(tools, 'llvm-nm')), '-D', str(path)], text=True).splitlines():
                fields = line.split()
                if len(fields) == 3 and symbol_filter(fields[2]) and fields[1] in 'TDBRWV':
                    defined.add(fields[2])
                elif len(fields) == 2 and fields[0] == 'U' and symbol_filter(fields[1]):
                    imported.add(fields[1])
            results[library] = (needed, defined, imported)
    return results

def baseline_symbols(old):
    sets = [old[c][1] for c in CLIENTS]
    expected = sets[0]
    require(all(s == expected for s in sets), 'Baseline clients do not define identical codec symbol sets')
    require(not old[CORE][1], 'Baseline already owns codec definitions; select pre-extraction APK')
    require(sum(s.startswith('LZ4_') for s in expected) == 45, 'Expected 45 LZ4 baseline symbols')
    require(sum(s.startswith('XXH') for s in expected) == 49, 'Expected 49 xxHash baseline symbols')
    return expected

def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('ndk_tools', type=Path)
    parser.add_argument('--baseline-only', action='store_true')
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools)
    expected = baseline_symbols(old)
    print(f'Baseline: {len(expected)} codec symbols defined by each of five clients')
    if args.baseline_only:
        return
    new = inspect(args.candidate, args.ndk_tools)
    core = new[CORE][1]
    require(core == expected, f'Shared core codec ABI changed: missing={sorted(expected-core)}, extra={sorted(core-expected)}')
    for client in CLIENTS:
        deps, defined, imports = new[client]
        require('libeduke_core.so' in deps, f'{client}: no DT_NEEDED shared core')
        require(not defined, f'{client}: local codec definitions remain: {sorted(defined)}')
        require(imports, f'{client}: no dynamic codec imports; verify ownership/call paths')
        require(imports <= core, f'{client}: unresolved codec exports: {sorted(imports-core)}')
        print(f'{client}: {len(imports)} codec imports, zero local definitions')
    print('PASS: all five clients import one shared codec implementation')

if __name__ == '__main__':
    main()
