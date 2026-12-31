"""Pinned Redneck sector replay. Preserve all native code except the shared circular scan."""
from pathlib import Path
import argparse
import hashlib
from legacy_menu_source import menu_hunks, normalized, patch_order

BASE_SHA = '36e7e96a648af6f0a9a1b9745681fd4e82a153ea7064c8f69001b815d4522f39'
ARCHIVE_SHA = '8e9eda2372de45971d59598ff99449b352ceb41fe3c4db895688e6df03c5fbd2'
FINAL_SHA = '431ddf64bab09e1908dfc5727f0fe38117fd363830ac25409bf28db100900ef6'
NEW_PATCH = 'rednukem-selection.patch'
sha = lambda b: hashlib.sha256(b).hexdigest()

def legacy_redneck_selection_source(reference, android=None, baseline_only=False):
    android = Path(android) if android is not None else Path(__file__).resolve().parent
    source = Path(reference) / 'rr/src/sector.cpp'
    raw = normalized(source.read_bytes())
    if sha(raw) != BASE_SHA:
        raise ValueError('Revalidate pinned Redneck sector source')
    contents = raw.splitlines(keepends=True)
    patches = patch_order(android, 'rebuild-rednukem-menus.ps1')
    if patches.count(NEW_PATCH) != 1 or patches[-1] != NEW_PATCH:
        raise ValueError('Revalidate Redneck selection patch order')
    for patch in patches:
        if patch == NEW_PATCH:
            before = b''.join(contents)
            if sha(before) != ARCHIVE_SHA:
                raise ValueError('Regenerated Redneck sector differs from verified pre-selection source')
            if baseline_only:
                return before
        delta = 0
        for start, old, new in menu_hunks((android/patch).read_bytes(), 'rr', 'sector.cpp'):
            offset = max(0, start-1)+delta
            if contents[offset:offset+len(old)] != old:
                offsets = [i for i in range(len(contents)-len(old)+1) if contents[i:i+len(old)] == old]
                if len(offsets) != 1:
                    raise ValueError('Ambiguous/missing exact sector patch context: '+patch)
                offset = offsets[0]
            contents[offset:offset+len(old)] = new
            delta = offset-max(0,start-1)+len(new)-len(old)
    result = b''.join(contents)
    if sha(result) != FINAL_SHA:
        raise ValueError('Revalidate regenerated Redneck selection source')
    return result

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--reference', type=Path, required=True)
    p.add_argument('--android', type=Path)
    p.add_argument('--stage', type=Path)
    opt = p.parse_args()
    data = legacy_redneck_selection_source(opt.reference, opt.android)
    if opt.stage is not None:
        opt.stage.mkdir(parents=True, exist_ok=False)
        (opt.stage/'sector.cpp').write_bytes(data)
    print(len(data), sha(data))
