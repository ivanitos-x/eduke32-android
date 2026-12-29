"""Pin all 504 immutable entries and the original pitch/skybox consumers."""
import hashlib
from pathlib import Path
import re
import struct

root = Path(__file__).resolve().parents[2]
adlib = (root / "source/audiolib/src/driver_adlib.cpp").read_text(encoding="utf-8")
polymer = (root / "source/build/src/polymer.cpp").read_text(encoding="utf-8")
core = (root / "android/app/jni/core_immutable_tables.cpp").read_text(encoding="utf-8")


def values(source, symbol, kind):
    span = re.search(r"\b" + symbol + r"\[[^;=]+?\]\s*=\s*\{(.*?)\n\};", source, re.S).group(1)
    span = re.sub(r"//[^\n]*", "", span)
    if kind == "I":
        return tuple(int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", span))
    return tuple(float(x) for x in re.findall(r"[-+]?\d+\.\d+(?=f)", span))


def verify(src, old, new, kind, size, digest):
    legacy, shared = values(src, old, kind), values(core, new, kind)
    assert legacy == shared and len(legacy) == size
    assert hashlib.sha256(struct.pack("<" + kind * size, *shared)).hexdigest() == digest
    return legacy, shared


old, new = verify(adlib, "NotePitch", "AndroidAdlibNotePitch", "I", 384,
                  "015883342b19567d921e159e50da1a2efb6cbea1fb1bdd1a91aa4280536dbc4d")
assert "int pitch = OctavePitch[Octave] | NotePitch[detune][ScaleNote];" in adlib
# All legal octave/note and detune combinations preserve low/high register payload.
for note in range(96):
    for detune in range(32):
        idx = detune * 12 + note % 12
        a = (note // 12) * 1024 | old[idx]
        b = (note // 12) * 1024 | new[idx]
        for voice_status in (0, 0x2000):
            assert (a | voice_status) == (b | voice_status)
old, new = verify(polymer, "skyboxdata", "AndroidPolymerSkyboxData", "f", 120,
                  "f11f3c748d4df0db7446b6449664a9bb98d19c0f730510b81d16c831265973af")
assert "glBufferData(GL_ARRAY_BUFFER, 4 * sizeof(GLfloat) * 5 * 6, skyboxdata, modelvbousage);" in polymer
for face in range(6):
    lo, hi = face * 20, (face + 1) * 20
    assert struct.pack("<20f", *old[lo:hi]) == struct.pack("<20f", *new[lo:hi])
    assert all(v in (0.0, 1.0) for i, v in enumerate(new[lo:hi]) if i % 5 >= 3)
print("PASS 384 AdLib pitches, 6144 register pairs, 120 skybox floats, 6 face payloads")
