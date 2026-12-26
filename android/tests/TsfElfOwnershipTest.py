"""Compare matching 236 and candidate ARM64 APKs with the NDK LLVM bin directory."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, lambda _: True)
    new = inspect(args.candidate, args.ndk_tools, lambda _: True)
    direct = {s for s in old["main"][1] if s.startswith("tsf_")}
    loaders = {"tsf_load", "tsf_load_memory", "tsf_load_filename"}
    require(len(direct) == 46 and loaders <= direct and
            {s + "_configured" for s in loaders} <= direct, "Expected build 236 TSF API")
    shared = {"AndroidTsf_" + s[4:] for s in direct - loaders}
    deps, exports, imports = new[CORE]
    require(exports == old[CORE][1] | shared, "Unexpected changes to core exports")
    require(not any(s.startswith("tsf_") for s in exports), "Core exposes client TSF symbols")
    require(not any("lib" + name + ".so" in deps for name in CLIENTS), "Reverse game dependency")
    forbidden = ("tsf_", "AndroidTsf_", "xmalloc", "xrealloc", "xfree", "g_sm_heap",
                 "sf2_effectsampleblocksize", "midi_", "mv_")
    bad = {s for s in imports if any(key.lower() in s.lower() for key in forbidden)}
    require(not bad, f"Core depends on engine symbols: {sorted(bad)}")
    for name in CLIENTS:
        deps, exports, imports = new[name]
        require("libeduke_core.so" in deps, f"{name}: missing core dependency")
        require(exports == old[name][1] and direct <= exports, f"{name}: client ABI changed")
        require({s for s in imports if s.startswith("AndroidTsf_")} == shared,
                f"{name}: missing or unexpected shared calls")
        require(not direct & imports, f"{name}: imports unprefixed TSF API")
    print("PASS: 46 direct exports per client, 43 shared functions, no reverse TSF dependencies")


if __name__ == "__main__":
    main()
