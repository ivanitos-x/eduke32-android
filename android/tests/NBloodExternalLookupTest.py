"""Characterize pinned Resource::Lookup against a mock external resolver."""
from pathlib import Path
import re, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
original=Path(sys.argv[1]).read_text()
generated=Path(sys.argv[2]).read_text()
stage=Path(sys.argv[3])
compiler=sys.argv[4] if len(sys.argv)>4 else "cl"
cmake=(root/"android/app/jni/nblood_resource.cmake").read_text()
old,new=(re.search(r"set\(resource_lookup_"+key+r" \[=\[(.*?)\]=\]\)",cmake,re.S)[1] for key in ("old","new"))
assert original.count(old)==1 and original.replace(old,new)==generated
a=original.index("void Resource::AddExternalResource(")
b=original.index("    if (!node)",a)
prefix=original[a:b]
for phrase in ("int fhandle = kopen4loadfrommod(filename, 0);","if (fhandle == -1)","kclose(fhandle);","DICTNODE *node = *index;","if (node && (node->flags & DICT_EXTERNAL))"):
    assert phrase in prefix
assert prefix.index("kopen4loadfrommod(filename, 0)") < prefix.index("node->flags & DICT_EXTERNAL")
def extract(src,name):
    a=src.index("DICTNODE *Resource::Lookup(const char *name")
    b=src.index("\nDICTNODE *Resource::Lookup(unsigned int id",a)
    return src[a:b].replace("Resource::Lookup(",f"Resource::{name}(",1)
with tempfile.TemporaryDirectory(dir=stage) as tmp:
    p=Path(tmp)
    (p/"lookup.inc").write_text(extract(original,"Old")+extract(generated,"New"))
    exe=p/"test.exe"
    subprocess.run([compiler,"/nologo","/std:c++17","/EHsc","/O2","/I"+str(p),"/Fe:"+str(exe),str(root/"android/tests/NBloodExternalLookupTest.cpp")],cwd=p,check=True)
    subprocess.run([exe],cwd=p,check=True)
