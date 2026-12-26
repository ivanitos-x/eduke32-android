"""Verify shared SDL PCM ring transport while retaining per-client drivers."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require


def ring_symbol(name):
    return "PcmRingFill" in name or "SDLDrv_" in name


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, ring_symbol)
    new = inspect(args.candidate, args.ndk_tools, ring_symbol)
    require(not old[CORE][1], "Baseline already owns ring or SDL driver")
    core = new[CORE][1]
    require(len(core) == 1 and all("PcmRingFill" in x for x in core)
            and not new[CORE][2], "Expected one independent core ring function")
    for client in CLIENTS:
        deps, defined, imported = new[client]
        before = old[client][1]
        count = 14 if client in ("main", "voidsw") else 11
        require(len(before) == count, f"{client}: unexpected baseline driver ABI")
        require(defined == before, f"{client}: driver/capture exports changed")
        require(imported == old[client][2] | core, f"{client}: missing ring import or changed driver imports")
        require("libeduke_core.so" in deps, f"{client}: missing shared core")
    print("PASS: five local SDL drivers retain ABI; one shared PCM ring function")


if __name__ == "__main__":
    main()
