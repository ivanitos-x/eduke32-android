"""Reproduce the verified 309 legacy tiles source; replace only ART metadata.
The historical object differs from current main in several IO/native sections.
Never substitute the current tiles.cpp object into the archived Debug route.
"""
from pathlib import Path
import argparse,hashlib,subprocess
OLD_COMMIT="a97f8d881fd69d41dfb504fec0201c8d5c0d77d1"
OLD_SHA="df47cc27a75713b669ca160e92785d385a33574518d2e6a699cb91cb2368ce7e"
PINS={
    b"int32_t artReadHeaderFromBuffer(":("d51390593b91cd7311eff8f4039f55a7bbe63fa497f09b7836583cb752de648e","6e18ca36a09c6738d8bf132dad0c71a5e8f4570ee654ad7bd7eed405895ce143"),
    b"void tileConvertAnimFormat(":("ca954aa2577ea120eb91df0f1775d8b3d52bef28e22ae456a9b86f2707d23f37","3364d930f84ba9f76a5e902ee68cc588a42fe984bc278e4c4dec89cd10b276b2"),
}
def sha(data):return hashlib.sha256(data).hexdigest()
def normalized(data):return data.replace(b"\r\n",b"\n")
def function(data,marker):
    i=data.index(marker);j=data.index(b"\n}\n",i)+2
    return data[i:j]
def generate(historical,current,baseline=False):
    old=normalized(historical);new=normalized(current)
    if sha(old)!=OLD_SHA:raise ValueError("Revalidate pinned legacy ART source")
    # The 309 object had the RGB include on line 1; this reproduces log lines.
    if baseline:return b'#include "android_texture_prep.h"\n'+old
    for marker,(oldsha,newsha) in PINS.items():
        original=function(old,marker);replacement=function(new,marker)
        if sha(original)!=oldsha or sha(replacement)!=newsha:raise ValueError("Revalidate ART metadata decoder wrappers")
        if old.count(original)!=1:raise ValueError("Ambiguous legacy ART metadata wrapper")
        delta=original.count(b"\n")-replacement.count(b"\n")
        if delta<0:raise ValueError("ART metadata wrapper line count changed; preserve other diagnostic lines")
        old=old.replace(original,replacement+b"\n"*delta)
    return b'#include "android_texture_prep.h"\n#include "android_art_metadata.h"\n#line 2\n'+old

def legacy_art_metadata_source(root,baseline=False):
    root=Path(root).resolve()
    historical=subprocess.check_output(["git","-C",str(root),"show",OLD_COMMIT+":source/build/src/tiles.cpp"])
    return generate(historical,(root/"source/build/src/tiles.cpp").read_bytes(),baseline)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--output",type=Path,required=True);p.add_argument("--baseline",action="store_true");a=p.parse_args()
    data=legacy_art_metadata_source(a.root,a.baseline)
    # A fresh output only; never overwrite historical source or archive files.
    with a.output.open("xb") as f:f.write(data)
    print(len(data),sha(data))
if __name__=="__main__":main()
