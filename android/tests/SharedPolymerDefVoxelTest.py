"""Synthetic actual shared Polymer source routing and NBlood generator anchor."""

from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = (root / 'source/build/src/polymer.cpp').read_text(encoding='utf-8')
cmake = (root / 'android/app/jni/nblood.cmake').read_text(encoding='utf-8')
start = src.index('static mdmodel_t *polymer_spriteDefModel(')
helper = src[start:src.index('\n#endif\n\nvoid                polymer_drawsprite', start)]
anim_start = src.index('#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)\n    // Explicit SLAB')
anim = src[anim_start:src.index('\n#if defined(__ANDROID__) && defined(EDUKE_ANDROID_VOIDSW) && DIAGNOSTICS', anim_start)]
dispatch_start = src.index('#if defined(__ANDROID__) && !defined(NBLOOD_ANDROID_RENDER)\n    if (unsigned(tspr->picnum) >= MAXTILES)')
dispatch = src[dispatch_start:src.index('\n    cs = tspr->cstat;', dispatch_start)]

# NBlood's exact string(REPLACE) must continue matching one and only one block.
old = '\n    if (usevoxels && !(spriteext[spritenum].flags & SPREXT_NOTMD)'
part = cmake.split('string(REPLACE [=[' + old, 1)[1]
old += part.split(']=] [=[', 1)[0]
new = part.split(']=] [=[', 1)[1].split(']=] polymer_contents', 1)[0]
assert src.count(old) == dispatch.count(old) == 1
generated = dispatch.replace(old, new)
assert generated.count('NBloodDrawPolymerVoxel(tspr)') == 1
assert 'if (tsprflags & TSPR_FLAGS_SLAB)\n        return;' in generated
assert 'bool const defVoxel' in generated  # preprocessor excludes shared Android path

with tempfile.TemporaryDirectory(prefix='shared-def-voxel-') as tmp:
    work = Path(tmp)
    for n, t in [('route_helper.inc', helper), ('route_anim.inc', anim), ('route_dispatch.inc', dispatch),
                 ('route_dispatch_nblood.inc', generated)]:
        (work / n).write_text(t, encoding='utf-8')
    fixture = root / 'android/tests/CommonPolymerDefVoxelFixture.cpp'
    for name, flags in [('duke', []), ('sw', ['EDUKE_ANDROID_VOIDSW=1']), ('nblood', ['NBLOOD_ANDROID_RENDER=1'])]:
        if os.name == 'nt':
            cmd = ['cl', '/nologo', '/std:c++17', '/EHsc', '/D__ANDROID__=1', '/DDIAGNOSTICS=0',
                   *['/D' + v for v in flags], '/I' + str(work), str(fixture), '/Fe:' + name + '.exe']
            exe = work / (name + '.exe')
        else:
            cmd = [os.environ.get('CXX', 'c++'), '-std=c++17', '-D__ANDROID__=1', '-DDIAGNOSTICS=0',
                   *['-D' + v for v in flags], '-I' + str(work), str(fixture), '-o', name]
            exe = work / name
        subprocess.run(cmd, cwd=work, check=True)
        subprocess.run([str(exe)], cwd=work, check=True)
print('Duke, SW, and generated NBlood source routes verified.')
