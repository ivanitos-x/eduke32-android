"""Verify one shared MIDI numeric core without moving the native sequencers."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require


def midi_symbol(name):
    return "AndroidMidiCore" in name or "MIDI_" in name


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, midi_symbol)
    new = inspect(args.candidate, args.ndk_tools, midi_symbol)
    shared = new[CORE][1] - old[CORE][1]
    require(len(shared) == 3 and all("AndroidMidiCore" in x for x in shared),
            "Expected exactly three shared MIDI numeric helpers")
    require(all(any(helper in s for s in shared) for helper in ("ReadNumber", "ReadDelta", "AdvanceTick")),
            "Missing MIDI number/VLQ/timing export")
    require(new[CORE][1] == old[CORE][1] | shared and new[CORE][2] == old[CORE][2],
            "The core must not import the engine MIDI sequencer")
    for client in CLIENTS:
        deps, defined, imported = new[client]
        require(defined == old[client][1], f"{client}: native MIDI ABI changed")
        require(imported == old[client][2] | shared, f"{client}: missing core import or changed MIDI imports")
        require("libeduke_core.so" in deps, f"{client}: missing shared core")
    print("PASS: five local sequencers preserve ABI; three shared MIDI numeric helpers")


if __name__ == "__main__":
    main()
