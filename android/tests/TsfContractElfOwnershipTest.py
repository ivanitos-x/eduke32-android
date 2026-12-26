"""Verify the explicit allocator stage: TSF stays local and prior native ABI is preserved."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require

ADDITIONS = {
    "tsf_load_configured",
    "tsf_load_memory_configured",
    "tsf_load_filename_configured",
}

def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, lambda _: True)
    new = inspect(args.candidate, args.ndk_tools, lambda _: True)
    for name in (CORE,) + CLIENTS:
        deps, exported, imported = new[name]
        previous = old[name][1]
        additions = ADDITIONS if name in CLIENTS else set()
        require(exported == previous | additions,
                f"{name}: unexpected ABI changes {sorted(exported ^ (previous | additions))[:12]}")
        local_tsf = {s for s in exported if s.startswith("tsf_")}
        previous_tsf = {s for s in previous if s.startswith("tsf_")}
        require(len(previous_tsf) == (43 if name in CLIENTS else 0),
                f"{name}: unexpected baseline TSF count {len(previous_tsf)}")
        require(local_tsf == previous_tsf | additions,
                f"{name}: TSF must remain locally owned in this stage")
        require(not {s for s in imported if s.startswith("tsf_")},
                f"{name}: unexpected TSF cross-library import")
        require(deps == old[name][0], f"{name}: dependency changes")
        require({s for s in imported if 'AndroidVoxelCache' in s} ==
                {s for s in old[name][2] if 'AndroidVoxelCache' in s},
                f"{name}: voxel helper imports changed")
    print("PASS: five local TSF implementations, 43 old plus 3 configured loaders; all prior exports preserved")

if __name__ == "__main__":
    main()
