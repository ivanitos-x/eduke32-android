"""Exercise the actual atlas packer with bounded, synthetic rectangles."""
from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

test_dir = Path(__file__).resolve().parent
build = test_dir.parents[1] / 'source/build'
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    shutil.copyfile(build / 'include/tilepacker.h', work / 'tilepacker.h')
    (work / 'compat.h').write_text('''
#pragma once
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#define Bassert(x) assert(x)
''', encoding='ascii')
    (work / 'build.h').write_text('#define MAXTILES 30720\n', encoding='ascii')
    fixture = work / 'tilepacker-test.cpp'
    fixture.write_text('''
#include "compat.h"
#include "build.h"
#include "tilepacker.h"
#include <cstdio>

void require(bool condition) { if (!condition) std::abort(); }

int main() {
    tilepacker_initTilesheet(0, 8, 8);
    require(tilepacker_pack(0));
    tilepacker_addTile(23, 5, 4);
    require(tilepacker_pack(0));
    Tile single{};
    require(tilepacker_getTile(23, &single));
    require(single.tilesheetID == 0 && single.rect.u == 0 && single.rect.v == 0 &&
            single.rect.width == 5 && single.rect.height == 4);

    tilepacker_initTilesheet(1, 16, 16);
    tilepacker_addTile(24, 3, 3);
    tilepacker_addTile(25, 4, 2);
    tilepacker_addTile(26, 2, 3);
    require(tilepacker_pack(1));
    Tile packed[3];
    for (unsigned i = 0; i < 3; ++i) {
        require(tilepacker_getTile(24+i, &packed[i]));
        auto const &a = packed[i].rect;
        require(packed[i].tilesheetID == 1 && a.u + a.width <= 16 && a.v + a.height <= 16);
        for (unsigned j = 0; j < i; ++j) {
            auto const &b = packed[j].rect;
            require(a.u + a.width <= b.u || b.u + b.width <= a.u ||
                    a.v + a.height <= b.v || b.v + b.height <= a.v);
        }
    }

    tilepacker_initTilesheet(2, 8, 8);
    tilepacker_addTile(27, 12, 12);
    require(!tilepacker_pack(2) && !tilepacker_isTilePacked(27));
    tilepacker_initTilesheet(3, 16, 16);
    require(tilepacker_pack(3));
    Tile retry{};
    require(tilepacker_getTile(27, &retry) && retry.tilesheetID == 3);

    tilepacker_addTile(28, 12, 12);
    require(!tilepacker_pack(2));
    tilepacker_discardRejects();
    tilepacker_initTilesheet(4, 16, 16);
    require(tilepacker_pack(4) && !tilepacker_isTilePacked(28));
    tilepacker_addTile(29, 0, 1);
    require(tilepacker_pack(4) && !tilepacker_isTilePacked(29));
    require(!tilepacker_pack(MAXTILESHEETS));
    std::puts("PASS atlas packer: empty and single heaps, distinct rectangles, reject retry and discard");
}
''', encoding='ascii')
    exe = work / 'tilepacker-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/I' + tmp,
                    '/I' + str(build / 'include'),
                    fixture, build / 'src/tilepacker.cpp', '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True, timeout=8)

    if len(sys.argv) > 2:
        original = Path(sys.argv[2]).resolve() / 'source/build/src/tilepacker.cpp'
        assert sha256(original.read_bytes()).hexdigest() == 'b35a449c46856f88662e54b66295478ac1dd9d6ee96b9d9c182fb4a89eab440f'
        names = dict(tilepacker_initTilesheet='Init', tilepacker_addTile='Add', tilepacker_pack='Pack',
                     tilepacker_discardRejects='Discard', tilepacker_getTile='Get')
        for field in ('nodes', 'heapNodes', 'nextTreeNodeIndex', 'tiles', 'rejectQueue', 'rejectQueueHeadIndex', 'numRejected'):
            names[field] = '_' + field
        copies = []
        for prefix in ('legacyA', 'legacyB'):
            file = work / f'{prefix}.cpp'
            macros = ''.join(f'#define {name} {prefix}{suffix}\n' for name, suffix in names.items())
            file.write_text(macros + f'#include "{original.as_posix()}"\n', encoding='ascii')
            copies.append(file)
        exe = work / 'tilepacker-context-test.exe'
        subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/I' + tmp,
                        '/I' + str(build / 'include'), test_dir / 'TilepackerContextTest.cpp',
                        build / 'src/tilepacker.cpp', *copies, '/Fe:' + str(exe)], cwd=work, check=True)
        subprocess.run([exe], cwd=work, check=True, timeout=8)
