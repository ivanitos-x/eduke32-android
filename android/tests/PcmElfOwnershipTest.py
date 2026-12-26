"""Compare PCM kernel and callback ownership against the matching build 231 APK."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require


def pcm(symbol):
    return any(key in symbol for key in ("PcmMix", "MV_MixMono", "MV_MixStereo", "MV_Reverb"))


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("ndk_tools", type=Path)
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, pcm)
    new = inspect(args.candidate, args.ndk_tools, pcm)
    kernels = {f"_Z6PcmMixI{sample}Lb{src}ELb{dst}EEjR13PcmVoiceStateR13PcmMixContextj"
               for sample in "hs" for src in (0, 1) for dst in (0, 1)}
    callbacks = old[CORE][1]
    require(len(callbacks) == 9 and sum("MV_Reverb" in s for s in callbacks) == 1
            and not callbacks & kernels, "Expected eight original wrappers and reverb")
    require(new[CORE][1] == callbacks | kernels and not new[CORE][2], "Core PCM ABI mismatch")
    for client in CLIENTS:
        deps, defined, imported = new[client]
        local = client not in ("main", "voidsw")
        require("libeduke_core.so" in deps, f"{client}: missing core")
        require(defined == old[client][1] == (callbacks if local else set()),
                f"{client}: callback/reverb ownership changed or local kernels")
        require(imported == (kernels if local else callbacks), f"{client}: unexpected PCM imports")
    print("PASS: eight shared kernels, original callbacks and reverb retained for all five games")


if __name__ == "__main__":
    main()
