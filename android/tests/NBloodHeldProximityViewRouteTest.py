"""Validate actual generated view ownership before ROR retry (not a game runtime test)."""
from pathlib import Path
import re,sys
s=Path(sys.argv[1]).read_text(encoding="utf8")
a=s.index("void viewDrawScreen(void)\n{");b=s.index("RORHACK:",a);c=s.index("goto RORHACK;",b)
body=s[a:c]; assert s.count("NBloodUpdateHeldProxLight(")==3 # declaration and two exclusive calls
assert body.count("NBloodUpdateHeldProxLight(")==2
assert re.search(r"if \(!heldProxVisible\) NBloodUpdateHeldProxLight\(nullptr, \(int\)totalclock\);",body)
assert re.search(r"if \(heldProxVisible\)\s+NBloodUpdateHeldProxLight\(!isCamera\s+#ifdef NOONE_EXTENSIONS\s+&& gView->sceneQav < 0\s+#endif\s+\? gView : nullptr, \(int\)totalclock\);",body)
assert body.index("isCamera = isCameraSprite")<body.index("if (heldProxVisible)")<body.index("RORHACK:")
assert not re.search(r"NBloodUpdateHeldProxLight\(",s[b:])
assert s.count("goto RORHACK;")==1
print("PASS actual generated primary held light update precedes ROR retry; exclusive visible/invisible calls")
