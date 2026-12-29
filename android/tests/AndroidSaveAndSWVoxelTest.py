"""Exercise Android save routing, file replacement and SW voxel dispatch on a host."""

from pathlib import Path
import os
import subprocess
import tempfile


root = Path(__file__).resolve().parents[2]
save = (root / 'source/sw/src/save.cpp').read_text(encoding='utf-8')
sprites = (root / 'source/sw/src/jsector.cpp').read_text(encoding='utf-8')
polymer = (root / 'source/build/src/polymer.cpp').read_text(encoding='utf-8')

sw_slots = save[save.index('int SaveGame(short save_num)'):save.index('int LoadGame(short save_num)')]
sw_voxels = sprites[sprites.index('bool SW_DrawPolymerLegacyVoxel('):sprites.index('\n#endif\n\nvoid\nJAnalyzeSprites')]
assert '(!depth || mirrors[depth-1].plane) && SW_DrawPolymerLegacyVoxel(tspr, artTile)' in polymer

with tempfile.TemporaryDirectory(prefix='eduke-save-voxel-') as scratch:
    work = Path(scratch)
    (work / 'sw_slots.inc').write_text(sw_slots, encoding='utf-8')
    (work / 'sw_voxels.inc').write_text(sw_voxels, encoding='utf-8')
    if os.name == 'nt':
        # The engine's atomic writer is POSIX. Use equivalent same-volume replacement on Windows.
        (work / 'unistd.h').write_text(r'''
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <share.h>
#include <sys/stat.h>
inline int mkstemp(char *name) {
    int fd = -1;
    if (_mktemp_s(name, strlen(name) + 1) == 0)
        _sopen_s(&fd, name, _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY, _SH_DENYNO, _S_IREAD | _S_IWRITE);
    return fd;
}
inline int replaceFile(const char *from, const char *to) {
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
}
#define fsync _commit
#define rename replaceFile
#define fdopen _fdopen
#define close _close
#define unlink _unlink
''', encoding='utf-8')
    fixture = root / 'android/tests/android_save_and_sw_voxel_fixture.cpp'
    includes = [work, root, root / 'source/build/include']
    if os.name == 'nt':
        command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/D_CRT_SECURE_NO_WARNINGS',
                   *[f'/I{path}' for path in includes], str(fixture), '/Fe:fixture.exe']
        executable = work / 'fixture.exe'
    else:
        command = [os.environ.get('CXX', 'c++'), '-std=c++17', *[f'-I{path}' for path in includes],
                   str(fixture), '-o', 'fixture']
        executable = work / 'fixture'
    subprocess.run(command, cwd=work, check=True)
    subprocess.run([str(executable)], cwd=work, check=True)
