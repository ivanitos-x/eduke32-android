"""Compare matching 237 and candidate ARM64 APKs using the NDK LLVM bin directory."""
from argparse import ArgumentParser
from pathlib import Path
from struct import pack
from zipfile import ZipFile

from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, lambda _: True)
    new = inspect(args.candidate, args.ndk_tools, lambda _: True)
    helper = "AndroidOgg_page_crc"
    clients = set(CLIENTS) - {"nblood"}
    # The complete original 8 x 256 table must move, not merely its public call.
    with ZipFile(args.baseline) as before, ZipFile(args.candidate) as after:
        duke = before.read("lib/arm64-v8a/libmain.so")
        start = duke.find(pack("<4I", 0, 0x04c11db7, 0x09823b6e, 0x0d4326d9))
        require(start >= 0, "Missing original Ogg CRC table")
        table = duke[start:start + 8192]
        for name in (CORE,) + CLIENTS:
            path = f"lib/arm64-v8a/lib{name}.so"
            deps, exports, imports = new[name]
            require(before.read(path).count(table) == int(name in clients), f"{name}: wrong baseline")
            require(after.read(path).count(table) == int(name == CORE), f"{name}: wrong table owner")
            expected = old[name][1] | ({helper} if name == CORE else set())
            require(exports == expected, f"{name}: unexpected exports {sorted(exports ^ expected)[:8]}")
            require(deps == old[name][0], f"{name}: dependency change")
            expected_imports = old[name][2] | ({helper} if name in clients else set())
            require(imports == expected_imports, f"{name}: unexpected imports {sorted(imports ^ expected_imports)[:8]}")
            if name in clients:
                require("ogg_page_checksum_set" in exports and "libeduke_core.so" in deps, name)
            if name == CORE:
                require(not any("lib" + c + ".so" in deps for c in CLIENTS), "Reverse game dependency")
    print("PASS: four client wrappers, one shared Ogg page CRC and table, NBlood excluded")


if __name__ == "__main__":
    main()
