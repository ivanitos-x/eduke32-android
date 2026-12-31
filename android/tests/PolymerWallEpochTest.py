"""Compile the actual Polymer wall-epoch publication block into a CPU fixture.

Usage: run from a VS x64 developer shell: python PolymerWallEpochTest.py
No renderer, game assets, or device are used; this is a cache invariant proof.
"""
import os
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = (root / "source/build/src/polymer.cpp").read_text()
candidate = re.search(
    r"    // Wall/portal vertices have already changed,.*?\n    \}", src, re.S
).group()
assert candidate.count("s->invalidid++;") == 1
# Compare the prior publication gate with actual candidate code, retaining the
# same calls to the real floor/light operations as isolated observable stubs.
old = """    if (wallinvalidate && needfloor != -1)
    {
        s->invalidid++;
        polymer_invalidatesectorlights(sectnum);
        polymer_computeplane(&s->floor);
        polymer_computeplane(&s->ceil);
    }"""
fixture = r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
struct Sector { uint32_t invalidid=0; int floor=0,ceil=0; };
struct WallCache { uint32_t invalidid; int mask; };
int lights=0, planes=0;
void polymer_invalidatesectorlights(int) { ++lights; }
void polymer_computeplane(int*) { ++planes; }
void before(Sector* s, bool wallinvalidate, int needfloor, int sectnum=0) {
""" + old + r"""
}
void after(Sector* s, bool wallinvalidate, int needfloor, int sectnum=0) {
""" + candidate + r"""
}
bool rebuild(WallCache &w, Sector const &a, Sector const &b, int mask) {
  // Exact relevant predicate in polymer_updatewall once material and
  // wall attributes match; the unchanged wall cache early exit.
  uint32_t invalid = a.invalidid; invalid += b.invalidid;
  if (w.invalidid == invalid) return false;
  w.invalidid=invalid; w.mask=mask; return true;
}
int main() {
  unsigned cases=0;
  // Compare every branch, initial epoch and wrap, as well as successive
  // owner/neighbor changes: no floor work on failed tessellation.
  for(uint32_t initial: {0u,1u,0xfffffffeu,0xffffffffu}) {
    for(bool changed: {false,true}) for(int needfloor: {-1,0,1}) {
      Sector a{initial}, b{initial}; lights=planes=0;
      before(&a,changed,needfloor);
      int oldLights=lights, oldPlanes=planes;
      lights=planes=0;
      after(&b,changed,needfloor);
      assert(lights==oldLights && planes==oldPlanes);
      assert(b.invalidid == uint32_t(initial+unsigned(changed)));
      if(changed && needfloor == -1) assert(a.invalidid==initial);
      else assert(a.invalidid==b.invalidid);
      ++cases;
    }
  }
  for(uint32_t start: {0u,9u,0xfffffffeu,0xffffffffu}) {
    // Two adjacent sectors, transparent/open cache then moving/collapsed
    // neighbor receives fresh vertices but zero tess elements (needfloor=-1).
    Sector owner{start}, oldNeighbor{1}, newNeighbor{1};
    WallCache oldWall{uint32_t(start+1u),1}, newWall=oldWall;
    before(&oldNeighbor,true,-1);
    assert(!rebuild(oldWall,owner,oldNeighbor,0) && oldWall.mask==1);
    after(&newNeighbor,true,-1);
    assert(rebuild(newWall,owner,newNeighbor,0) && newWall.mask==0);
    // Unchanged closed frame stays cached, with no extra rebuild.
    after(&newNeighbor,false,0);
    assert(!rebuild(newWall,owner,newNeighbor,0));
    // Successful geometry and Z-only paths continue normal invalidation.
    after(&owner,true,1);
    assert(rebuild(newWall,owner,newNeighbor,1));
    after(&newNeighbor,true,0);
    assert(rebuild(newWall,owner,newNeighbor,0));
    ++cases;
  }
  std::printf("PASS %u generic wall epoch branch/cache transition cases\n",cases);
}
"""
fixture = "#include <initializer_list>\n" + fixture
with tempfile.TemporaryDirectory(prefix="polymer-wall-epoch-") as temp:
    work = Path(temp)
    (work/"fixture.cpp").write_text(fixture)
    subprocess.run(["cl", "/nologo", "/std:c++17", "/EHsc", "/O2",
                    "fixture.cpp", "/Fe:fixture.exe"], cwd=work, check=True)
    subprocess.run([str(work/"fixture.exe")], cwd=work, check=True)
