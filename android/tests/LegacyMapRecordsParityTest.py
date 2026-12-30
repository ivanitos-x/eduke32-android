"""Compare legacy binary records against the original Build loader on Windows."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BASE = "225ec0e4c"
BUILD = ROOT / "source/build"
CORE = ROOT / "android/app/jni/core_legacy_map_records.cpp"
VCVARS = Path(r"D:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")


def original(path):
    return subprocess.check_output(["git", "show", f"{BASE}:{path}"], cwd=ROOT, text=True)


def reference_loops():
    source = original("source/build/src/engine.cpp")
    begin = source.index("int32_t engineLoadBoardV5V6(")
    end = source.index("\n#ifdef NEW_MAP_FORMAT", begin)
    loops = re.findall(r"^    switch \(mapversion\)\n    \{.*?^    \}", source[begin:end], re.M | re.S)
    assert len(loops) == 3
    return "\n".join(
        f"bool old{name}(int mapversion, Input &fil) {{\n"
        f"{loop}\nreturn true;\nerror: return false;\n}}\n"
        for name, loop in zip(("Sectors", "Walls", "Sprites"), loops)
    )


HARNESS = r"""
#include "android_legacy_map_records.h"
#include "engine_oldmap.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// No logging is expected in this record-only fixture.
void loguru::log_and_abort(int, const char *, const char *, unsigned, const char *, ...)
{
    std::abort();
}

constexpr int count = 8;
struct Output
{
    sectortype sectors[count];
    walltype walls[count];
    spritetype sprites[count];
};
struct Input
{
    std::vector<unsigned char> bytes;
    std::vector<size_t> requests;
    size_t position = 0;
    void (*onRead)() = nullptr;
};

bool readRecord(void *context, void *output, size_t size)
{
    auto &input = *static_cast<Input *>(context);
    if (auto nested = input.onRead)
    {
        input.onRead = nullptr;
        nested();
    }
    input.requests.push_back(size);
    auto const amount = std::min(size, input.bytes.size() - input.position);
    if (amount)
        memcpy(output, input.bytes.data() + input.position, amount);
    input.position += amount;
    return amount == size;
}

#undef kread_and_test
namespace pinned
{
sectortype sector[count];
walltype wall[count];
spritetype sprite[count];
int numsectors = count, numwalls = count, numsprites = count;
std::vector<int> checks;
int kread_and_test(Input &fil, void *out, size_t size) { return !readRecord(&fil, out, size); }
void check_sprite(int index) { checks.push_back(index); sprite[index].extra ^= 0x5a; }
#include "original_records.h"
// Insert the three original load switches here.
@REFERENCE@
}

uint32_t seed = 0x5371aa2;
uint32_t nextRandom()
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
template<class Record> Record randomRecord()
{
    Record record;
    for (size_t i = 0; i < sizeof record; ++i)
        reinterpret_cast<unsigned char *>(&record)[i] = nextRandom();
    return record;
}
template<class Record> void append(Input &input, const Record &record)
{
    auto bytes = reinterpret_cast<const unsigned char *>(&record);
    input.bytes.insert(input.bytes.end(), bytes, bytes + sizeof record);
}

struct Fixture
{
    std::array<Input, 3> inputs;
    explicit Fixture(int version)
    {
        for (int i = 0; i < count; ++i)
        {
            if (version == 5)
            {
                auto sector = randomRecord<pinned::sectortypev5>();
                sector.wallptr = i;
                sector.wallnum = 1;
                sector.ceilingpal = 241 - i;
                sector.floorpal = 3 * i + 2;
                sector.ceilingstat = (sector.ceilingstat & ~1) | (i & 1);
                append(inputs[0], sector);
                append(inputs[1], randomRecord<pinned::walltypev5>());
                auto sprite = randomRecord<pinned::spritetypev5>();
                sprite.sectnum = count - 1 - i;
                append(inputs[2], sprite);
            }
            else
            {
                auto sector = randomRecord<pinned::sectortypev6>();
                sector.wallptr = i;
                sector.wallnum = 1;
                sector.ceilingheinum = i & 1 ? INT16_MIN : INT16_MAX;
                sector.floorheinum = i & 1 ? INT16_MAX : INT16_MIN;
                append(inputs[0], sector);
                append(inputs[1], randomRecord<pinned::walltypev6>());
                append(inputs[2], randomRecord<pinned::spritetypev6>());
            }
        }
    }
};

struct SpriteChecks { Output *output; std::vector<int> order; };
SpriteChecks *active;
void checkSprite(int index)
{
    active->order.push_back(index);
    active->output->sprites[index].extra ^= 0x5a;
}

void nestedRead()
{
    auto *previous = active;
    Fixture fixture(5);
    Output out;
    memset(&out, 0x9c, sizeof out);
    SpriteChecks checks{&out};
    active = &checks;
    assert(AndroidLegacyMapReadSectors(5, out.sectors, count, &fixture.inputs[0], readRecord, convertv6sectv7));
    assert(AndroidLegacyMapReadWalls(5, out.walls, count, out.sectors, count, &fixture.inputs[1], readRecord, convertv6wallv7));
    assert(AndroidLegacyMapReadSprites(5, out.sprites, count, out.sectors, &fixture.inputs[2], readRecord, convertv6sprv7, checkSprite));
    assert(checks.order.size() == count);
    active = previous;
}

bool originalRead(int kind, int version, Input &input)
{
    switch (kind)
    {
    case 0: return pinned::oldSectors(version, input);
    case 1: return pinned::oldWalls(version, input);
    default: return pinned::oldSprites(version, input);
    }
}
bool sharedRead(int kind, int version, Output &out, Input &input)
{
    switch (kind)
    {
    case 0: return AndroidLegacyMapReadSectors(version, out.sectors, count, &input, readRecord, convertv6sectv7);
    case 1: return AndroidLegacyMapReadWalls(version, out.walls, count, out.sectors, count, &input, readRecord, convertv6wallv7);
    default: return AndroidLegacyMapReadSprites(version, out.sprites, count, out.sectors, &input, readRecord, convertv6sprv7, checkSprite);
    }
}

int main()
{
    int cases = 0;
    for (int version : {5, 6})
    {
        for (int repeat = 0; repeat < 8; ++repeat)
        {
            Fixture fixture(version);
            for (int kind = 0; kind < 3; ++kind)
            {
                for (size_t limit = 0; limit <= fixture.inputs[kind].bytes.size(); ++limit)
                {
                    Output test;
                    SpriteChecks checks{&test};
                    active = &checks;
                    memset(&test, 0x6e, sizeof test);
                    memset(pinned::sector, 0x6e, sizeof pinned::sector);
                    memset(pinned::wall, 0x6e, sizeof pinned::wall);
                    memset(pinned::sprite, 0x6e, sizeof pinned::sprite);
                    pinned::checks.clear();
                    if (kind)
                    {
                        auto src = fixture.inputs[0];
                        auto copy = src;
                        assert(originalRead(0, version, src));
                        assert(sharedRead(0, version, test, copy));
                    }
                    auto src = fixture.inputs[kind];
                    src.bytes.resize(limit);
                    auto copy = src;
                    if (limit % 41 == 0)
                        copy.onRead = nestedRead;
                    assert(originalRead(kind, version, src) == sharedRead(kind, version, test, copy));
                    assert(src.position == copy.position && src.requests == copy.requests);
                    assert(!memcmp(test.sectors, pinned::sector, sizeof test.sectors));
                    assert(!memcmp(test.walls, pinned::wall, sizeof test.walls));
                    assert(!memcmp(test.sprites, pinned::sprite, sizeof test.sprites));
                    assert(checks.order == pinned::checks);
                    ++cases;
                }
            }
        }
    }
    // Empty sections can use null buffers and must not call either callback.
    assert(AndroidLegacyMapReadSectors(5, nullptr, 0, nullptr, nullptr, nullptr));
    assert(AndroidLegacyMapReadWalls(6, nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr));
    assert(AndroidLegacyMapReadSprites(5, nullptr, 0, nullptr, nullptr, nullptr, nullptr, nullptr));
    printf("PASS %d V5/V6 section comparisons, every truncation byte and nested owner reads\n", cases);
}
"""


def main():
    with tempfile.TemporaryDirectory() as scratch:
        work = Path(scratch)
        (work / "original_records.h").write_text(original("source/build/src/engine_oldmap.h"))
        (work / "oracle.cpp").write_text(HARNESS.replace("@REFERENCE@", reference_loops()))
        include = [BUILD / "include", BUILD / "src", ROOT / "source/glad/include", ROOT / "source/voidwrap/include"]
        flags = " ".join(f'/I"{path}"' for path in include)
        allocator = " ".join(f'"{BUILD / f"src/{name}.cpp"}"' for name in
                             ("smmalloc", "smmalloc_generic", "smmalloc_tls"))
        batch = work / "run.cmd"
        batch.write_text(
            f'@echo off\ncall "{VCVARS}" >nul\n'
            f'cl /nologo /std:c++20 /EHsc /J /O2 /Gy /DNOASM=1 {flags} oracle.cpp "{CORE}" {allocator} /Fe:oracle.exe /link /OPT:REF\n'
            "if errorlevel 1 exit /b 1\noracle.exe\n"
        )
        subprocess.run(["cmd", "/c", str(batch)], cwd=work, check=True)


if __name__ == "__main__":
    main()
