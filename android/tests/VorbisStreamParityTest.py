"""Build and compare standalone decoders with generated nonmusical Ogg streams."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[2]
audio = root / 'source/audiolib/src'
build = root / 'source/build'
jni = root / 'android/app/jni'
tables = Path(sys.argv[1]).resolve(strict=True)
compiler = sys.argv[2] if len(sys.argv) > 2 else 'cl'
pinned = subprocess.check_output(['git', 'show', 'f89c84415:source/audiolib/src/minivorbis.h'], cwd=root)
fixture = Path(__file__).with_suffix('.cpp')

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    reference = work / 'reference'
    reference.mkdir()
    (reference / 'minivorbis.h').write_bytes(pinned)
    stage = work / 'candidate'
    stage.mkdir()
    allocator = [str(build / 'src' / f) for f in ('smmalloc.cpp', 'smmalloc_generic.cpp', 'smmalloc_tls.cpp')]
    include = ['/I' + str(build / 'include')]
    options = ['/nologo', '/O2', '/EHsc', '/std:c++17', '/DNOASM=1']

    def compile_fixture(dest, extra):
        subprocess.run([compiler, *options, '/I' + str(dest), *include, '/I' + str(audio),
                        str(fixture), *allocator, *extra, '/Fe:stream.exe'], cwd=dest, check=True)

    shipped = ['/DEDUKE_SHARED_VORBIS_TRANSFORMS', '/DEDUKE_SHARED_VORBIS_TABLES',
               '/DEDUKE_SHARED_OGG_CRC', str(tables), str(jni / 'core_vorbis_transforms.cpp'),
               str(jni / 'core_ogg_crc.cpp'), '/DEDUKE_SHARED_VORBIS_CODEBOOKS',
               str(jni / 'core_vorbis_codebooks.cpp')]
    compile_fixture(reference, shipped)
    compile_fixture(stage, [*shipped, '/DEDUKE_SHARED_OGG_FRAMING', str(jni / 'core_ogg_framing.cpp')])

    streams = [str(work / name) for name in ('dense-map.ogg', 'sparse-map.ogg')]
    opts = {'cwd': work, 'check': True, 'timeout': 20}
    subprocess.run([str(reference / 'stream.exe'), 'encode', *streams], **opts)
    candidate_streams = [str(stage / name) for name in ('dense-map.ogg', 'sparse-map.ogg')]
    subprocess.run([str(stage / 'stream.exe'), 'encode', *candidate_streams], **opts)
    assert all(Path(a).read_bytes() == Path(b).read_bytes() for a, b in zip(streams, candidate_streams)), 'encoded packet bytes differ'
    traces = []
    for dest in (reference, stage):
        trace = dest / 'decode.trace'
        subprocess.run([str(dest / 'stream.exe'), 'decode', *streams, str(trace)], **opts)
        traces.append(trace.read_bytes())
    assert 290000 < len(traces[0]) < 400000, f'unexpected fixture trace size ({len(traces[0])} bytes)'
    if traces[0] != traces[1]:
        offset = next((i for i, pair in enumerate(zip(*traces)) if pair[0] != pair[1]), min(map(len, traces)))
        raise AssertionError(f'decoded PCM or stream status differs at trace offset {offset}')
    print(f'PASS exact Ogg framing, PCM, seeking, interleaving and truncation trace ({len(traces[0])} bytes, '
          f'SHA-256 {sha256(traces[0]).hexdigest()})')
