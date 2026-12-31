"""Exercise Android save routing, file replacement and SW voxel dispatch on a host."""

from pathlib import Path
import os
import subprocess
import tempfile


root = Path(__file__).resolve().parents[2]
# The actual startup route is generated campaign cvars, then the shared
# frame-limit owner, then explicit user autoexec. No profile files are edited.
setup = (root / 'source/sw/src/setup.cpp').read_text(encoding='utf-8')
assert setup.count('SW_RestoreSharedFrameLimit();') == 1
assert setup.index('OSD_Exec(APPBASENAME "_cvars.cfg");') < setup.index('SW_RestoreSharedFrameLimit();') < setup.index('OSD_Exec(APPBASENAME "_autoexec.cfg");')
save = (root / 'source/sw/src/save.cpp').read_text(encoding='utf-8')
sprites = (root / 'source/sw/src/jsector.cpp').read_text(encoding='utf-8')
polymer = (root / 'source/build/src/polymer.cpp').read_text(encoding='utf-8')
pose = (root / 'source/build/include/polymer_voxel_draw.inc').read_text(encoding='utf-8')

sw_slots = save[save.index('int SaveGame(short save_num)'):save.index('int LoadGame(short save_num)')]
sw_voxels = sprites[sprites.index('bool SW_DrawPolymerLegacyVoxel('):sprites.index('\n#endif\n\nvoid\nJAnalyzeSprites')]
assert '(!depth || mirrors[depth-1].plane) && SW_DrawPolymerLegacyVoxel(tspr, artTile)' in polymer

with tempfile.TemporaryDirectory(prefix='eduke-save-voxel-') as scratch:
    work = Path(scratch)
    (work / 'sw_slots.inc').write_text(sw_slots, encoding='utf-8')
    (work / 'sw_voxels.inc').write_text(sw_voxels, encoding='utf-8')
    (work / 'sw_voxel_yaw.inc').write_text((root / 'source/build/include/polymer_voxel_pose.h').read_text(encoding='utf-8'), encoding='utf-8')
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

    # Compile the real three-call startup order and restoration wrapper with
    # host cvar/timing spies alongside the actual INI parser.
    cvars = setup.index('    OSD_Exec(APPBASENAME "_cvars.cfg");')
    autoexec = setup.index('    OSD_Exec(APPBASENAME "_autoexec.cfg");', cvars)
    (work / 'sw_frame_startup.inc').write_text(setup[cvars:autoexec + len('    OSD_Exec(APPBASENAME "_autoexec.cfg");')], encoding='utf-8')
    config = (root / 'source/sw/src/config.cpp').read_text(encoding='utf-8')
    restore = config.index('void SW_RestoreSharedFrameLimit()')
    end = config.index('\n}', restore) + len('\n}')
    (work / 'sw_frame_restore.inc').write_text(config[restore:end], encoding='utf-8')
    # Compile the engine's actual INI parser with host file and logging shims.
    (work / 'compat.h').write_text(r'''
#pragma once
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <sys/stat.h>
#ifdef _WIN32
#define Bstrcasecmp _stricmp
#define Bstrncasecmp _strnicmp
#define Xstrdup _strdup
#ifndef S_ISREG
#define S_ISREG(mode) (((mode) & _S_IFMT) == _S_IFREG)
#endif
#else
#include <strings.h>
#define Bstrcasecmp strcasecmp
#define Bstrncasecmp strncasecmp
#define Xstrdup strdup
#endif
#define Bstat stat
#define Bstrncpy strncpy
#define Bsprintf sprintf
#define Xmalloc malloc
#define Xcalloc calloc
#define Xfree free
#define UNREFERENCED_PARAMETER(v) ((void)(v))
#define BMAX_PATH 256
#define fallthrough__ [[fallthrough]]
''', encoding='utf-8')
    (work / 'log.h').write_text('#define DLOG_F(...) ((void)0)\n', encoding='utf-8')
    (work / 'vfs.h').write_text(r'''
#include <cstdio>
using buildvfs_fd = FILE *;
using buildvfs_FILE = FILE *;
inline FILE *buildvfs_open_read(const char *path) { return fopen(path, "rb"); }
inline FILE *buildvfs_fopen_write_text(const char *path) { return fopen(path, "w"); }
inline long buildvfs_length(FILE *file) { fseek(file, 0, SEEK_END); long size = ftell(file); rewind(file); return size; }
inline void buildvfs_read(FILE *file, void *data, int size) { fread(data, 1, size, file); }
inline void buildvfs_fputc(char c, FILE *file) { fputc(c, file); }
inline void buildvfs_fputstr(FILE *file, const char *text) { fputs(text, file); }
#define buildvfs_fputstrptr buildvfs_fputstr
#define buildvfs_close fclose
#define buildvfs_fclose fclose
''', encoding='utf-8')
    includes.append(root / 'source/mact/include')
    includes.append(root / 'source/build/include')
    sources = [root / 'android/tests/android_sw_user_config_fixture.cpp', root / 'source/mact/src/scriplib.cpp']
    # The Android build uses the shared parser; exercise the actual SW config
    # load/save path with it as well as the retained desktop fallback.
    for shared in (False, True):
        mode = work / ('shared' if shared else 'fallback')
        mode.mkdir()
        mode_sources = sources + ([root / 'android/app/jni/core_script_parse.cpp'] if shared else [])
        if os.name == 'nt':
            command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/D_CRT_SECURE_NO_WARNINGS',
                       *(['/DEDUKE_SHARED_SCRIPT_PARSE=1'] if shared else []),
                       *[f'/I{path}' for path in includes], *map(str, mode_sources), '/Fe:settings.exe']
            executable = mode / 'settings.exe'
        else:
            command = [os.environ.get('CXX', 'c++'), '-std=c++17',
                       *(['-DEDUKE_SHARED_SCRIPT_PARSE=1'] if shared else []),
                       *[f'-I{path}' for path in includes], *map(str, mode_sources), '-o', 'settings']
            executable = mode / 'settings'
        subprocess.run(command, cwd=mode, check=True)
        subprocess.run([str(executable)], cwd=mode, check=True)
        print(f"PASS SW campaign persistence with {'shared' if shared else 'fallback'} MACT parser", flush=True)
