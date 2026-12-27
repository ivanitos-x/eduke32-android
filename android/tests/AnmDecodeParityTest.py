"""Check the shared decoder with deterministic, valid synthetic ANM delta streams."""
from pathlib import Path
import subprocess
import sys
import tempfile

android = Path(__file__).resolve().parents[1]
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work / 'compat.h').write_text('''
#include <cstdint>
#include <cstring>
#define Bmemcpy std::memcpy
#define Bmemset std::memset
#define B_LITTLE16(x) (x)
inline uint16_t B_UNBUF16(void const *p) {
    uint16_t value;
    std::memcpy(&value, p, sizeof(value));
    return value;
}
''', encoding='ascii')
    fixture = work / 'anm.cpp'
    fixture.write_text('''
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

extern "C" void EDukeDecodeAnmFrame(uint8_t *source, uint8_t *dest);

int main() {
    std::mt19937 random(0xa640);
    for (unsigned sample = 0; sample < 256; ++sample) {
        // The prefix also exercises a destination-independent source alignment.
        std::vector<uint8_t> stream(1 + sample % 2, 0xff);
        auto const start = stream.size();
        std::vector<uint8_t> current(4096);
        for (auto &value : current) value = uint8_t(random());
        auto expected = current;
        unsigned offset = 1;
        auto pushWord = [&](unsigned value) {
            stream.push_back(uint8_t(value));
            stream.push_back(uint8_t(value >> 8));
        };
        for (unsigned family = 0; family < 6; ++family) {
            unsigned const op = (family + sample) % 6;
            unsigned const count = 1 + random() % (op < 3 ? 127 : 512);
            if (op == 0 || op == 3) {
                if (op == 0) stream.push_back(uint8_t(count));
                else { stream.push_back(0x80); pushWord(0x8000 | count); }
                for (unsigned i = 0; i < count; ++i) {
                    auto const value = uint8_t(random());
                    stream.push_back(value);
                    expected[offset + i] = value;
                }
            } else if (op == 1 || op == 4) {
                if (op == 1) { stream.push_back(0); stream.push_back(uint8_t(count)); }
                else { stream.push_back(0x80); pushWord(0xc000 | count); }
                auto const color = uint8_t(random());
                stream.push_back(color);
                std::fill_n(expected.begin() + offset, count, color);
            } else {
                if (op == 2) stream.push_back(uint8_t(0x80 | count));
                else { stream.push_back(0x80); pushWord(count); }
            }
            offset += count;
        }
        stream.push_back(0x80);
        pushWord(0);
        auto const source = stream;
        EDukeDecodeAnmFrame(stream.data() + start, current.data() + 1);
        if (stream != source || current != expected) {
            std::fprintf(stderr, "ANM parity failure, sample %u\\n", sample);
            return EXIT_FAILURE;
        }
    }
    std::puts("PASS ANM: 256 valid delta streams covering both forms of literal, run and skip");
}
''', encoding='ascii')
    exe = work / 'anm-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/I' + tmp,
                    '/I' + str(android.parent / 'source/mact/include'), fixture,
                    android / 'app/jni/core_anim_decode.cpp', '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True)
