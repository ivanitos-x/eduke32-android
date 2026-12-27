"""Test the shared parser with synthetic text and the published scriptfile layout."""
from pathlib import Path
import subprocess
import sys
import tempfile

android = Path(__file__).resolve().parents[1]
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'

with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work / 'compat.h').write_text('#include <cstddef>\n#include <cstdint>\n', encoding='ascii')
    fixture = work / 'script-preparse.cpp'
    fixture.write_text(r'''
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>
#include "scriptfile.h"

extern "C" void EDukeScriptPreparse(scriptfile *, char *, int32_t, int32_t *(*)(size_t));
using namespace std::string_literals;

namespace {
int allocations;
size_t allocatedBytes;
int32_t *allocate(size_t bytes) {
    ++allocations;
    allocatedBytes = bytes;
    return static_cast<int32_t *>(std::malloc(bytes));
}

void test(std::string const &input, std::string const &expected, std::vector<int32_t> const &lines) {
    std::vector<char> buffer(input.begin(), input.end());
    buffer.insert(buffer.end(), {0, 0, '#'});
    char name[] = "test.def";
    scriptfile state{};
    state.filename = name;
    allocations = 0;
    EDukeScriptPreparse(&state, buffer.data(), int32_t(input.size()), allocate);
    if (state.filename != name || allocations != 1 || allocatedBytes != lines.size() * sizeof(int32_t) ||
        state.linenum != int32_t(lines.size()) || state.textlength != expected.size() ||
        state.textbuf != buffer.data() || state.textptr != buffer.data() ||
        state.eof != buffer.data() + expected.size() - 1 || buffer.back() != '#' ||
        !std::equal(lines.begin(), lines.end(), state.lineoffs) ||
        !std::equal(expected.begin(), expected.end(), buffer.begin())) {
        std::fprintf(stderr, "Script preparse parity failed for %zu input bytes\n", input.size());
        std::abort();
    }
    std::free(state.lineoffs);
}
}

int main() {
    test("", "\0\0"s, {1});
    test("a \t b", "a\0b\0\0"s, {4});
    test("a\r\nb\n\rc\rd\ne", "a\0b\0c\0d\0e\0\0"s, {1, 3, 5, 7, 10});
    test("a /* skip */ b // skip\r\nc", "a\0b\0c\0\0"s, {3, 6});
    test(R"(a "b c\"d" e)", "a\0b c\"d\0e\0\0"s, {10});

    constexpr char const *breaks[] = {"\n", "\r", "\n\r", "\r\n"};
    auto const expected = "front\0tail\0quoted word\0\0"s;
    std::mt19937 random(0x502);
    for (unsigned i = 0; i < 256; ++i) {
        auto input = "front" + std::string(1 + random() % 12, ' ') + "/*" +
            std::string(random() % 24, 'x') + "*/\t" + std::string(random() % 12, ' ') +
            "tail" + breaks[random() % 4] + "\"quoted word\"";
        test(input, expected, {10, static_cast<int32_t>(expected.size() - 1)});
    }
    std::puts("PASS script preparse: empty text, comments, quotes, mixed line endings and 256 generated cases");
}
''', encoding='ascii')
    exe = work / 'script-preparse-test.exe'
    subprocess.run([compiler, '/nologo', '/std:c++17', '/EHsc', '/O2', '/I' + tmp,
                    '/I' + str(android.parent / 'source/build/include'), fixture,
                    android / 'app/jni/core_script_preparse.cpp', '/Fe:' + str(exe)], cwd=work, check=True)
    subprocess.run([exe], cwd=work, check=True)
