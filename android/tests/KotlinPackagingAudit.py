"""Compare real APKs before and after the supported AGP default-stdlib opt-out.

Run with a baseline APK and optional candidate APK, same checkout, build type and version.
Build the baseline with -Pkotlin.stdlib.default.dependency=true and the
candidate with -Pkotlin.stdlib.default.dependency=false.
A candidate is accepted only when all surviving DEX blobs are byte-identical
(independent of classesN.dex renumbering) and all non-signature resources and
native entries are unchanged. No rewriting or deleting APK contents occurs.
"""
import hashlib
from pathlib import Path
import re
import struct
import sys
import zipfile

PREFIXES = ('Lkotlin/', 'Lorg/jetbrains/', 'Lorg/intellij/')
DEX_NAME = re.compile(r'classes(?:[0-9]+)?\.dex\Z')


def dex_metadata(data):
    assert data[:4] == b'dex\n'
    string_count, string_offset, type_count, type_offset = struct.unpack_from('<4I', data, 56)
    class_count, class_offset = struct.unpack_from('<2I', data, 96)
    strings = []
    for i in range(string_count):
        p = struct.unpack_from('<I', data, string_offset + 4*i)[0]
        while data[p] & 128:
            p += 1
        p += 1
        strings.append(data[p:data.index(b'\0', p)].decode('utf8', 'replace'))
    types = [strings[struct.unpack_from('<I', data, type_offset + 4*i)[0]] for i in range(type_count)]
    classes = {types[struct.unpack_from('<I', data, class_offset + 32*i)[0]] for i in range(class_count)}
    assert len(classes) == class_count
    kotlin_type = {t for t in types if t.lstrip('[').startswith(PREFIXES)}
    kotlin_string = {s for s in strings if any(p in s for p in ('kotlin.', 'kotlin/', 'org.jetbrains.', 'org/jetbrains/', 'org.intellij.', 'org/intellij/'))}
    return classes, kotlin_type, kotlin_string


def inspect(apk):
    report = {'ordinary': {}, 'stdlib': set(), 'stdlib_bytes': 0, 'resources': {}, 'classes': set()}
    with zipfile.ZipFile(apk) as z:
        for entry in z.infolist():
            name = entry.filename
            if entry.is_dir():
                continue
            data = z.read(entry)
            digest = hashlib.sha256(data).hexdigest()
            if DEX_NAME.fullmatch(name):
                classes, type_refs, string_refs = dex_metadata(data)
                if classes and all(c.startswith(PREFIXES) for c in classes):
                    report['stdlib'].update(classes)
                    report['stdlib_bytes'] += entry.compress_size
                    print(name, 'isolated stdlib classes:', len(classes), 'compressed bytes:', entry.compress_size)
                else:
                    assert not type_refs and not string_refs, (name, type_refs, string_refs)
                    assert not (classes & report['classes']), name
                    report['classes'].update(classes)
                    report['ordinary'][digest] = (len(classes), name)
                    print(name, 'ordinary classes:', len(classes), 'Kotlin/JetBrains/IntelliJ references: 0')
            elif name.startswith('kotlin/'):
                report['stdlib_bytes'] += entry.compress_size
            elif not re.fullmatch(r'META-INF/(?:[^/]+\.(?:SF|RSA|DSA|EC)|MANIFEST\.MF)', name):
                report['resources'][name] = digest
    return report


base = Path(sys.argv[1])
a = inspect(base)
assert a['stdlib'] and a['stdlib_bytes'] > 0
print('Baseline isolated Kotlin runtime compressed bytes:', a['stdlib_bytes'])
if len(sys.argv) > 2:
    candidate = Path(sys.argv[2]); b = inspect(candidate)
    assert not b['stdlib'] and b['stdlib_bytes'] == 0
    assert a['classes'] == b['classes'], (a['classes']-b['classes'], b['classes']-a['classes'])
    assert set(a['ordinary']) == set(b['ordinary']), 'Ordinary DEX bytecode changed; investigate rather than accepting'
    assert a['resources'] == b['resources'], 'Native libraries or non-signature resources changed'
    print('PASS exact non-Kotlin DEX digests (regardless of numbering), all native and resource entry digests')
    print('Measured APK bytes saved:', base.stat().st_size - candidate.stat().st_size)
