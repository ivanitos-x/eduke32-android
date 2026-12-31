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
reference_commit = sys.argv[3] if len(sys.argv) > 3 else '0195583ad'
shared_reference = len(sys.argv) > 3
fixture = Path(__file__).with_suffix('.cpp')

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    reference = work / 'reference'
    reference.mkdir()
    reference_files = ['source/audiolib/src/' + name for name in
                       ('minivorbis.h', 'ogg_framing_client.inc', 'ogg_framing_api.h')]
    reference_files.append('android/app/jni/core_ogg_framing.cpp')
    if shared_reference:
        reference_files.append('android/app/jni/core_vorbis_psy.cpp')
    for path in reference_files:
        data = subprocess.check_output(['git', 'show', f'{reference_commit}:{path}'], cwd=root)
        (reference / Path(path).name).write_bytes(data)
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
               str(jni / 'core_vorbis_codebooks.cpp'), '/DEDUKE_SHARED_OGG_FRAMING',
               '/DEDUKE_SHARED_OGG_BITWRITER', str(jni / 'core_ogg_bitwriter.cpp')]
    reference_args = [*shipped, str(reference / 'core_ogg_framing.cpp')]
    if shared_reference:
        reference_args += [
            '/DEDUKE_SHARED_VORBIS_PCM', str(jni / 'core_vorbis_synthesis.cpp'),
            '/DEDUKE_SHARED_VORBIS_PSY', str(reference / 'core_vorbis_psy.cpp'),
            str(jni / 'core_vorbis_tone_setup.cpp'), '/DEDUKE_SHARED_VORBIS_LPC',
            str(jni / 'core_vorbis_floor.cpp'), '/DEDUKE_SHARED_VORBIS_FLOOR',
            str(jni / 'core_vorbis_lpc.cpp'), '/DEDUKE_SHARED_VORBIS_STATICBOOK',
            str(jni / 'core_vorbis_staticbook.cpp')]
    compile_fixture(reference, reference_args)
    compile_fixture(stage, [*shipped, str(jni / 'core_ogg_framing.cpp'),
                            '/DEDUKE_SHARED_VORBIS_PCM', str(jni / 'core_vorbis_synthesis.cpp'),
                            '/DEDUKE_SHARED_VORBIS_PSY', str(jni / 'core_vorbis_psy.cpp'),
                            str(jni / 'core_vorbis_tone_setup.cpp'), '/DEDUKE_SHARED_VORBIS_LPC',
                            str(jni / 'core_vorbis_floor.cpp'), '/DEDUKE_SHARED_VORBIS_FLOOR',
                            str(jni / 'core_vorbis_lpc.cpp'), '/DEDUKE_SHARED_VORBIS_STATICBOOK',
                            str(jni / 'core_vorbis_staticbook.cpp'), '/DEDUKE_SHARED_VORBIS_COMMENTS',
                            str(jni / 'core_vorbis_comments.cpp')])

    streams = [str(work / name) for name in ('dense-map.ogg', 'sparse-map.ogg')]
    opts = {'cwd': work, 'check': True, 'timeout': 20}
    for dest in (reference, stage):
        subprocess.run([str(dest / 'stream.exe'), 'lpc', str(dest / 'lpc.trace')], **opts)
    lpc = (reference / 'lpc.trace').read_bytes()
    candidate_lpc = (stage / 'lpc.trace').read_bytes()
    if lpc != candidate_lpc:
        first = next(i for i, (a, b) in enumerate(zip(lpc, candidate_lpc)) if a != b) & ~3
        raise AssertionError(f'linear prediction differs at {first}: {lpc[first:first+4].hex()} vs {candidate_lpc[first:first+4].hex()}')
    print(f'PASS bitwise LPC estimation, LSP conversion and prediction ({len(lpc)} bytes, SHA-256 {sha256(lpc).hexdigest()})')
    for dest in (reference, stage):
        subprocess.run([str(dest / 'stream.exe'), 'psy', str(dest / 'psy.trace')], **opts)
    psycho = (reference / 'psy.trace').read_bytes()
    assert len(psycho) == 284288 and psycho == (stage / 'psy.trace').read_bytes(), 'tone curve, mask or MDCT bytes differ'
    print(f'PASS bitwise psychoacoustic parity with interleaved contexts ({len(psycho)} bytes, SHA-256 {sha256(psycho).hexdigest()})')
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
    print(f'PASS exact Ogg bit packing, framing, PCM, seeking and stream status ({len(traces[0])} bytes, '
          f'SHA-256 {sha256(traces[0]).hexdigest()})')

    comments = []
    for dest in (reference, stage):
        trace = dest / 'comments.trace'
        subprocess.run([str(dest / 'stream.exe'), 'comments', str(trace)], **opts)
        comments.append(trace.read_bytes())
    assert comments[0] and comments[0] == comments[1], 'comment values or truncated cursor trace differs'
    print(f'PASS 128 metadata fixtures, duplicate tags, separate allocation, all byte truncations '
          f'({len(comments[0])} bytes, SHA-256 {sha256(comments[0]).hexdigest()})')

    books = []
    for dest in (reference,stage):
        trace = dest / 'book.trace'
        subprocess.run([str(dest / 'stream.exe'), 'book', str(trace)], **opts)
        books.append(trace.read_bytes())
    assert books[0] and books[0] == books[1], 'staticbook exact packet and cursor trace differs'
    print(f'PASS 405 staticbook headers, 1620 valid/truncated cursor checks, exact bytes and fields '
          f'({len(books[0])} bytes, SHA-256 {sha256(books[0]).hexdigest()})')

    local = work / 'local'
    local.mkdir()
    compile_fixture(local, [*shipped, str(jni / 'core_ogg_framing.cpp')])
    floors = []
    for dest in (reference, stage, local):
        trace = dest / 'floor.trace'
        subprocess.run([str(dest / 'stream.exe'), 'floor', str(trace)], **opts)
        floors.append(trace.read_bytes())
    assert floors[0] and floors[0] == floors[1] == floors[2], 'floor values or block allocation offsets differ'
    print(f'PASS 896 floor fits and 5376 interpolations including allocation offsets ({len(floors[0])} bytes)')
