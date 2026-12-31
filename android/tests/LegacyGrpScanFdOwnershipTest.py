"""Test pinned RR/Ex generation and actual ProcessGroups without real game files."""
from pathlib import Path
import subprocess, tempfile, sys, runpy

root=Path(__file__).resolve().parents[2]
reference=Path(sys.argv[1])
compiler=sys.argv[2] if len(sys.argv)>2 else "cl"
generate=runpy.run_path(str(root/"android/rebuild-saf-release-adapters.py"))["legacy_grpscan_source"]
# Reuse the mock definitions and assertions from the current Duke ownership test.
test=(root/"android/tests/GrpScanFdOwnershipTest.py").read_text()
stub=test.split('stub = r"""',1)[1].split('"""',1)[0]
driver=test.split('driver = r"""',1)[1].split('"""',1)[0]
for game, block in (("redneck",8388608),("exhumed",65536)):
    source=generate(reference,game).decode("utf-8")
    old=source.replace("if (Bfstat(fh, &st)) { close(fh); continue; }","if (Bfstat(fh, &st)) continue;")
    pinned=(reference/("rr" if game=="redneck" else game)/"src/grpscan.cpp").read_bytes().decode("utf-8")
    assert old==pinned.replace('    LoadGroupsCache();','    if(!getenv("EDUKE32_SAF_READ_TREE"))LoadGroupsCache();')
    normalized=source.replace("\r\n","\n")
    start=normalized.index("static void ProcessGroups(")
    end=normalized.index("\n}\n",start)+2
    body=normalized[start:end]
    support=stub.replace("65536",str(block)).replace("65537",str(block+1))
    support += "\n#define Bstrncpy strncpy\n#define initprintf(...)\n"
    entry=driver.replace("65536",str(block)).replace("65537",str(block+1)).replace("ProcessGroups(&entry,100000)","ProcessGroups(&entry)")
    # Legacy intentionally does not reject zero/oversized files.
    entry=entry.replace("mode<4","mode<2").replace("int size=", "int size=mode==2?0:mode==3?100001:")
    entry=entry.replace("mode==7?0:size", "mode==7?0:mode==2||mode==3?100:size")
    entry=entry.replace("if(mode==7)assert(!foundgrps);","if(mode==7||mode==2||mode==3)assert(!foundgrps);")
    entry=entry.replace("Duke ProcessGroups", "Legacy ProcessGroups")
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp); src=d/"test.cpp"; src.write_text(support+body+entry)
        exe=d/"test.exe"
        if Path(compiler).stem.lower()=="cl":
            cmd=[compiler,"/nologo","/std:c++17","/EHsc","/D_CRT_SECURE_NO_WARNINGS",str(src),"/Fe:"+str(exe)]
        else:
            cmd=[compiler,"-std=c++17",str(src),"-o",str(exe)]
        subprocess.run(cmd,cwd=d,check=True)
        subprocess.run([str(exe)],check=True)
    print(game,"8 descriptor/CRC cases passed")
