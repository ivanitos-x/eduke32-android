"""Run 316, local fallback and shared core through real MACT string APIs on Windows."""
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
fixture = Path(__file__).with_suffix('.cpp')
driver = 'source/mact/src/scriplib.cpp'
flags = ['cl', '/nologo', '/std:c++20', '/O2', '/Gy', '/EHsc', '/J', '/DNDEBUG', '/DNOASM=1']
includes = ['/I' + str(root / 'source' / sub) for sub in
            ('mact/src', 'mact/include', 'build/include', 'voidwrap/include')]
support = [str(root / 'source/build/src' / name) for name in ('smmalloc.cpp', 'smmalloc_generic.cpp', 'smmalloc_tls.cpp')]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    baseline = work / 'baseline'
    baseline.mkdir()
    (baseline / 'scriplib.cpp').write_bytes(
        subprocess.check_output(['git', 'show', '907bf405:' + driver], cwd=root))
    for mode in ('baseline', 'fallback', 'shared'):
        dest = work / mode
        dest.mkdir(exist_ok=True)
        extra = ['/DEDUKE_SHARED_SCRIPT_PARSE=1', str(root / 'android/app/jni/core_script_parse.cpp')] if mode == 'shared' else []
        subprocess.run([*flags, '/I' + str(dest), *includes, str(fixture), *support, *extra,
                        '/Fe:test.exe', '/link', '/OPT:REF'], cwd=dest, check=True)
        subprocess.run([str(dest / 'test.exe')], cwd=dest, check=True)
        trace = (dest / 'trace.bin').read_bytes()
        if mode == 'baseline':
            expected = trace
        assert trace and trace == expected, mode
    print(f'PASS {len(expected)} identical bytes including allocation sizes, cursors and guards, SHA256 {sha256(expected).hexdigest()}')
