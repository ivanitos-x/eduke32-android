"""Strictly compare 244 and SAF path fix ELF ownership/ABI."""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE,CLIENTS,inspect,require
p=ArgumentParser(description=__doc__)
p.add_argument("baseline",type=Path)
p.add_argument("candidate",type=Path)
p.add_argument("ndk_tools",type=Path)
a=p.parse_args()
before=inspect(a.baseline,a.ndk_tools,lambda _:True)
after=inspect(a.candidate,a.ndk_tools,lambda _:True)
for name in (CORE,)+CLIENTS:
    for label,old,new in zip(("dependencies","exports","imports"),before[name],after[name]):
        require(old==new,f"{name}: unexpected {label} delta {sorted(old^new)[:8]}")
print("PASS exact ELF ABI and dependencies preserved across all five game clients and core")
