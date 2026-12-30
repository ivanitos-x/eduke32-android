"""Compile the real shared SSI parser against a temporary-file VFS adapter."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
source = (root / "source/build/include/android_grp_directory_client.inc").read_text()
parser = source[source.index("static int loadSsiDirectory"):]
template = Path(__file__).with_suffix(".cpp").read_text()
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work / "test.cpp").write_text(template.replace("// INSERT PRODUCTION SSI PARSER", parser))
    subprocess.run(["cl", "/nologo", "/O2", "/J", "/EHsc", "/std:c++17", "/D_CRT_SECURE_NO_WARNINGS", "test.cpp"], cwd=work, check=True)
    subprocess.run([str(work / "test.exe")], cwd=work, check=True)
