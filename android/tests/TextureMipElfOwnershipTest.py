"""Compare matching 238 and candidate ARM64 APKs with the NDK LLVM bin directory."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    before = inspect(args.baseline, args.ndk_tools, lambda _: True)
    after = inspect(args.candidate, args.ndk_tools, lambda _: True)
    helper = {"AndroidTexture_mipRGBA8"}
    for name in (CORE,) + CLIENTS:
        deps, exports, imports = before[name]
        require(not helper & (exports | imports), f"{name}: select a pre-migration baseline")
        if name == CORE:
            exports |= helper
        else:
            require("libeduke_core.so" in deps, f"{name}: no core link")
            require(any("13uploadtexture" in s for s in exports), f"{name}: missing uploadtexture")
            imports |= helper
        for label, old, new in zip(("dependencies", "exports", "imports"),
                                   (deps, exports, imports), after[name]):
            require(old == new, f"{name}: unexpected {label} delta {sorted(old ^ new)[:6]}")
    print("PASS: one core mip helper, five imports, no other ABI or dependency changes")


if __name__ == "__main__":
    main()
