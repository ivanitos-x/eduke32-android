"""Host regression for the exact SW player entry/stop source and pinned pre-fix baseline.

Run with MSVC environment loaded: python android/tests/SWVehicleOwnershipTest.py [cl.exe]
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
root = here.parents[1]
source = root / "source/sw/src/player.cpp"
current = source.read_text(encoding="utf-8")
baseline = subprocess.check_output(["git", "-C", str(root), "show",
    "27605322828feca2577cf37d0816e1e10f86a62b:source/sw/src/player.cpp"]).decode("utf-8")


def body(text, name):
    match = re.search(r"(?m)^(?:static )?(?:void|bool)\s+" + name + r"\([^;{}]*\)\s*\{", text)
    assert match, name
    start = match.start()
    i = match.end()
    depth = 1
    while depth:
        c = text[i]
        depth += (c == "{") - (c == "}")
        i += 1
    return text[start:i] + "\n"


current_names = ("VehicleNeedsRepair", "CanBeginOperateVehicle", "RepairOperateVehicle",
    "DoPlayerBeginOperate", "BeginRemoteOperateVehicle", "DoPlayerBeginRemoteOperate",
    "BeginRemoteOperateTrigger", "DoPlayerStopOperate")
old_names = ("DoPlayerBeginOperate", "DoPlayerBeginRemoteOperate", "DoPlayerStopOperate")
legacy = "\n".join(body(baseline, name).replace(name + "(", "Old" + name + "(", 1)
                   for name in old_names)
assert "BeginRemoteOperateTrigger(pp, sp);" in current
assert "DoPlayerBeginRemoteOperate(pp, &SectorObject[SP_TAG7" not in current
with tempfile.TemporaryDirectory(prefix="sw-vehicle-") as tmp:
    work = Path(tmp)
    (work / "current.inc").write_text("\n".join(body(current, n) for n in current_names), encoding="ascii")
    (work / "baseline.inc").write_text(legacy, encoding="ascii")
    exe = work / "ownership-test.exe"
    subprocess.run([sys.argv[1] if len(sys.argv) > 1 else "cl", "/nologo", "/std:c++17", "/EHsc",
        "/O2", "/I" + tmp, str(here / "SWVehicleOwnershipFixture.cpp"), "/Fe:" + str(exe)],
        cwd=work, check=True)
    subprocess.run([str(exe)], cwd=work, check=True)
