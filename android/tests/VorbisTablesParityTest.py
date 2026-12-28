"""Compare the generated provider and current window routine with Debug 286."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[2]
relative = 'source/audiolib/src/minivorbis.h'
baseline = subprocess.check_output(['git', 'show', f'1f3f7fa3c:{relative}'], cwd=root).decode('utf-8')
current = (root / relative).read_text(encoding='utf-8')
generated = Path(sys.argv[1]).resolve(strict=True)
compiler = sys.argv[2] if len(sys.argv) > 2 else 'cl'


def span(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin + len(start))]


tone = span(baseline, 'static const float tonemasks[', '\n};\n') + '\n};\n'
windows = span(baseline, 'static const float vwin64[', 'const float *_vorbis_window_get(int n){')
assert sha256(tone.encode()).hexdigest() == '9658db0bea48ad03c9f6cb5155c4e4017a8296a6707d4ea4f87bbb011f398f35'
assert sha256(windows.encode()).hexdigest() == '9d582b5a3ada96979c48409f11a9ed2a7083f0130ff7bf1b80197eb085361e36'

window_end = '\n/********************************************************************'
old_window_code = baseline[baseline.index('const float *_vorbis_window_get(int n){'):]
old_apply = span(old_window_code, 'void _vorbis_apply_window(float *d', window_end)
new_code = span(current, 'static inline const float *vorbis_window_at(int n){', window_end)

test = r'''
#include "vorbis_shared_tables.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace reference {
constexpr int P_BANDS = 17, EHMER_MAX = 56;
@TONE@
@WINDOWS@
@OLD_APPLY@
}

#define EDUKE_SHARED_VORBIS_TABLES
@NEW_CODE@

void require(bool value, char const *message)
{
    if (value) return;
    std::fprintf(stderr, "Vorbis tables: %s\n", message);
    std::abort();
}

int main()
{
    auto const *tones = AndroidVorbis_ToneMasks();
    require(std::memcmp(tones, reference::tonemasks, sizeof(reference::tonemasks)) == 0, "tone masks");
    for (int i=0; i<8; ++i)
    {
        auto const *window = _vorbis_window_get(i);
        require(std::memcmp(window, reference::vwin[i], (32u<<i)*sizeof(float)) == 0, "window samples");
    }

    constexpr float guard = -17.125f;
    for (int small=0; small<8; ++small)
        for (int large=small; large<8; ++large)
            for (int flags=0; flags<8; ++flags)
            {
                int winno[] = {small, large};
                long blocks[] = {64L<<small, 64L<<large};
                int const previous = flags & 1, current = (flags>>1) & 1, next = (flags>>2) & 1;
                std::vector<float> expected(blocks[current] + 2, guard);
                std::generate(expected.begin()+1, expected.end()-1, [value = 11u]() mutable {
                    value = 1664525u * value + 1013904223u;
                    return (int(value>>16)-32768) * (1.f/32768.f);
                });
                expected[1] = -0.f;
                auto actual = expected;
                reference::_vorbis_apply_window(expected.data()+1, winno, blocks, previous, current, next);
                _vorbis_apply_window(actual.data()+1, winno, blocks, previous, current, next);
                require(std::memcmp(actual.data(), expected.data(), actual.size()*sizeof(float)) == 0,
                        "windowed PCM bits");
                require(actual.front() == guard && actual.back() == guard, "PCM bounds");
            }
    std::puts("PASS Vorbis eight window tables, all tone mask coefficients, and 288 block transitions match bitwise");
}
'''

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    fixture = work / 'vorbis-tables.cpp'
    fixture.write_text(test.replace('@TONE@', tone).replace('@WINDOWS@', windows)
                       .replace('@OLD_APPLY@', old_apply).replace('@NEW_CODE@', new_code), encoding='utf-8')
    include = '/I' + str(root / 'source/audiolib/src')
    subprocess.run([compiler, '/nologo', '/O2', '/EHsc', '/std:c++17', include, str(generated),
                    str(fixture), '/Fe:vorbis-tables.exe'], cwd=work, check=True)
    subprocess.run([str(work / 'vorbis-tables.exe')], cwd=work, check=True)
