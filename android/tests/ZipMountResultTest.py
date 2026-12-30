"""Exercise production ZIP mount, stored-member reads and cursor switching with real files."""
from pathlib import Path
import argparse
import subprocess
import tempfile
import zipfile

root = Path(__file__).resolve().parents[2]
build = root / 'source/build'
parser = argparse.ArgumentParser()
parser.add_argument('--nblood', type=Path, help='Directory containing generated nblood-saf-{vfs,kplib}.cpp')
args = parser.parse_args()


def section(text, first, stop):
    start = text.index(first)
    return text[start:text.index(stop, start)]


def function(text, name):
    return section(text, name, '\n}') + '\n}\n'


def generate(vfs, kplib):
    header = (build / 'include/kplib.h').read_text()
    # Mount probe and platform file adapters use real stdio. Only stored entries
    # are read here, so omit the unrelated PNG/DEFLATE implementation.
    before, after = Path(__file__).with_suffix('.cpp').read_text().split('// INSERT PRODUCTION CODE HERE')
    return '\n'.join([
        before,
        section(header, 'typedef struct', 'extern kzfilestate'), 'kzfilestate kzfs{};',
        function(header, 'static inline int32_t filnamcmp('),
        section(kplib, '#define KZHASHINITSIZE', '#ifndef USE_PHYSFS'),
        section(kplib, 'int32_t kzread(void', '    else if (kzfs.comptyp == 8)'),
        '    else abort();', section(kplib, '    retkzread:;', '\n}'), '}',
        function(kplib, 'int32_t kzseek('),
        section(header, 'static inline int32_t kztell(', 'extern void kzfindfilestart'),
        function(vfs, 'static intptr_t kzipopen('),
        '#include "android_zip_cursor_client.inc"',
        'int mount(const char *path) { char *zfn = strdup(path); char buf[4]; probe = trackedOpen(path); assert(probe);',
        section(vfs, '        kread_grp(numgroupfiles, buf, 4);', '        klseek_grp(numgroupfiles,0,BSEEK_SET);'),
        '    abort(); }',
        'int openMember(const char *filename, int newhandle) { int tryzip=1, searchfirst=0;',
        section(vfs, '    if (tryzip)', '#else'), '    return -1; }',
        after,
    ])


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    with zipfile.ZipFile(work / 'base.zip', 'w') as z:
        z.writestr('a' * 259, b'abcdef')
        z.writestr('b' * 260, b'ignored')
        z.writestr('other', b'012345')
    with zipfile.ZipFile(work / 'bad.zip', 'w') as z:
        z.writestr('other', b'wrong')
        z.writestr('second', b'never')
        z.writestr('third', b'never')
    # Fail after one entry was emitted, requiring rollback of the shadowing entry.
    bad = work / 'bad.zip'
    data = bytearray(bad.read_bytes())
    sig = b'PK\x01\x02'
    data[data.index(sig, data.index(sig) + 4)] = 0
    bad.write_bytes(data)
    (work / 'short.zip').write_bytes(b'PK\x03\x04')
    sources = [('local', build / 'src', '')]
    if args.nblood:
        sources.append(('nblood', args.nblood.resolve(), 'nblood-saf-'))
    for label, folder, prefix in sources:
        unit = generate(*[(folder / (prefix + name + '.cpp')).read_text() for name in ('vfs', 'kplib')])
        (work / 'test.cpp').write_text(unit)
        subprocess.run(['cl', '/nologo', '/O2', '/J', '/EHsc', '/std:c++17', '/D_CRT_SECURE_NO_WARNINGS',
                        '/I' + str(build / 'include'), 'test.cpp'], cwd=work, check=True)
        subprocess.run([str(work / 'test.exe'), label], cwd=work, check=True)
