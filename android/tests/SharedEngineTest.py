"""Check ARM64 shared ownership with NDK tools. Run on source-built clients."""
from argparse import ArgumentParser
from pathlib import Path
import hashlib
import re
import subprocess

parser = ArgumentParser()
parser.add_argument("libs", type=Path, help="native output arm64-v8a directory")
parser.add_argument("tools", type=Path, help="NDK LLVM bin directory")
parser.add_argument("--inventory", type=Path)
parser.add_argument("--ninja-dir", type=Path, help="optional CMake build directory for object ownership")
args = parser.parse_args()


def inspect(tool, *options):
    path = args.tools / ("llvm-" + tool)
    if not path.exists():
        path = path.with_suffix(".exe")
    return subprocess.check_output([path, *options], text=True)


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def library(target):
    file = args.libs / ("lib" + target + ".so")
    info = inspect("readelf", "-h", "-d", file)
    require("AArch64" in info, str(file) + " is not ARM64")
    deps = set(re.findall(r"NEEDED.*?\[([^]]+)\]", info))
    defined, imports = {}, set()
    for line in inspect("nm", "-D", file).splitlines():
        parts = line.split()
        if len(parts) == 3:
            defined[parts[2]] = parts[1]
        elif len(parts) == 2 and parts[0] == "U":
            imports.add(parts[1])
    return defined, imports, deps


core, external, deps = library("eduke_core")
require(not {"libmain.so", "libvoidsw.so"} & deps, "reverse engine dependency")
clients = {name: library(name) for name in ("main", "voidsw")}
common = set(core)
for name, (own, undefined, needed) in clients.items():
    require("libeduke_core.so" in needed, name + " missing DT_NEEDED")
    common &= undefined
    duplicate = {s for s in set(own) & set(core) if core[s] in "TDBR" and own[s] in "TDBR"}
    require(not duplicate, name + " also defines " + repr(sorted(duplicate)))
    require(not set(own) & external, name + " is required by the shared core")
    print(name, "imports", len(set(core) & undefined), "core symbols")

for symbol in ("MV_GlobalVolume", "MV_MixDestination", "MV_RightChannelOffset",
               "MV_VolumeSmoothFactor", "OPL3_Reset", "mp3dec_ex_read",
               "paletteGetClosestColorWithBlacklist", "Bcrc32"):
    require(symbol in common, "missing common import " + symbol)
for token in ("MV_MixMono", "MV_MixStereo", "PITCH_GetScale", "tilepacker_", "fix16_"):
    require(any(token in symbol for symbol in common), "missing shared " + token)
require(any("AndroidSoundtrack" in symbol for symbol in set(core) & clients["voidsw"][1]),
        "missing VoidSW playback bridge")
shared_names = set(clients["main"][0]) & set(clients["voidsw"][0])
if args.inventory:
    with args.inventory.open("w", encoding="utf8") as out:
        out.write("symbol\tmain\tvoidsw\tcore\n")
        for symbol in sorted(shared_names | set(core)):
            kinds = [own.get(symbol, "U" if symbol in imports else "-")
                     for own, imports, _ in clients.values()]
            out.write("\t".join([symbol, *kinds, core.get(symbol, "-")]) + "\n")
print("Both import", len(common), "symbols. Remaining common client definitions", len(shared_names))
print("Core SHA256", hashlib.sha256((args.libs/"libeduke_core.so").read_bytes()).hexdigest())


def object_map(target):
    # A CMake directory can retain orphaned object files. Only query the current graph.
    graph = (args.ninja_dir / "build.ninja").read_text(encoding="utf8")
    objects = re.findall(r"^build (CMakeFiles/" + target + r"\.dir/[^:]+?\.o):", graph, re.M)
    require(objects, "no object rules for " + target)
    definitions, refs = {}, {}
    for start in range(0, len(objects), 40):
        group = [args.ninja_dir / obj for obj in objects[start:start+40]]
        listing = inspect("nm", "-g", "-C", *group)
        for line in listing.splitlines():
            if line.endswith(".o:"):
                path = Path(line[:-1]).as_posix()
                unit = path.split("/source/")[-1] if "/source/" in path else "jni/" + Path(path).name
                unit = unit[:-2]
                continue
            match = re.match(r"^[0-9a-f ]+ ([A-Za-z]) (.*)", line)
            if match:
                kind, name = match.groups()
                if kind == "U":
                    refs.setdefault(name, set()).add(unit)
                elif kind in "TBDRS":
                    definitions[name] = (unit, kind)
    return definitions, refs


if args.ninja_dir and args.inventory:
    left, right = object_map("main"), object_map("voidsw")
    duplicate = sorted(set(left[0]) & set(right[0]))
    with args.inventory.with_suffix(".owners.tsv").open("w", encoding="utf8") as out:
        out.write("symbol\tduke unit\tduke type\tsw unit\tsw type\n")
        for sym in duplicate:
            out.write("\t".join([sym, *left[0][sym], *right[0][sym]]) + "\n")
    with args.inventory.with_suffix(".callbacks.tsv").open("w", encoding="utf8") as out:
        out.write("engine\tsymbol\towner\tconsumers\n")
        for name, (defs, refs) in zip(("main","voidsw"), (left,right)):
            for sym, (unit, kind) in sorted(defs.items()):
                if not unit.startswith(("duke3d/", "sw/", "jni/")):
                    continue
                users = sorted(p for p in refs.get(sym, ()) if p.startswith(("build/", "mact/", "audiolib/")))
                if users:
                    out.write("\t".join([name, sym, unit, ",".join(users)]) + "\n")
