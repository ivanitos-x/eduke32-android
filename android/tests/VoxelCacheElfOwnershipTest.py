"""Run for each flavor with the matching 234 APK, candidate APK and NDK bin directory."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require

# Android arm64-v8a, including size_t as unsigned long.
HELPERS = {
    "_ZN17AndroidVoxelCache6decodeEPKciPcm",
    "_ZN17AndroidVoxelCache6layoutEiiiiRNS_6LayoutE",
}


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    parser.add_argument("--baseline-only", action="store_true")
    args = parser.parse_args()

    old = inspect(args.baseline, args.ndk_tools, lambda _: True)
    for name, (_, exports, imports) in old.items():
        require(not any("AndroidVoxelCache" in s for s in exports | imports), f"{name}: wrong baseline")
    if args.baseline_only:
        print("PASS: no shared voxel helpers in baseline")
        return

    new = inspect(args.candidate, args.ndk_tools, lambda _: True)
    for name in (CORE,) + CLIENTS:
        deps, exports, imports = new[name]
        expected = old[name][1] | (HELPERS if name == CORE else set())
        require(exports == expected, f"{name}: unexpected export changes {sorted(exports ^ expected)[:8]}")
        used = {s for s in imports if "AndroidVoxelCache" in s}
        require(used == (set() if name == CORE else HELPERS), f"{name}: unexpected imports {used}")
        if name != CORE:
            require("libeduke_core.so" in deps, f"{name}: missing core dependency")
    print("PASS: two core voxel helpers, five importing games, unchanged prior exports")


if __name__ == "__main__":
    main()
