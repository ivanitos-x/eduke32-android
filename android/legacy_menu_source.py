"""Read-only reproduction of the two legacy menu sources from canonical patches.

The full-access PS scripts remain the authority for patch order. Select only
the menu file hunks, apply exact context in memory, and reject source drift.
No archive checkout, patch writes, or gameplay sources are mutated.
"""
from pathlib import Path
import hashlib
import re

PINS={
    'redneck':('rr','menus.cpp','rebuild-rednukem-menus.ps1',
        '4ab06c5bebc3a05fe9f1eebf009a7f0863c874a9fc604ccf95fe568d5fe5cf50',
        '441ef4f2a9da93e8bdd14199f50c08c07dcb9e97ae8a3181841df42fcd07518e'),
    'exhumed':('exhumed','menu.cpp','rebuild-exhumed-menu.ps1',
        'a4bcacacbcc1c487d639a5139121cd4d6580fe03c488aee9d52765d1fd477548',
        'b5311cceb13e248e844a936b942fcceef84eb27e591f6dcfc0555a42096b7033'),
}
def sha(data):return hashlib.sha256(data).hexdigest()
def normalized(data):return data.replace(b'\r\n',b'\n')

def patch_order(android,script):
    # Existing PS scripts are the one source of patch ordering, including
    # interspersed patches touching other files (filtered below).
    line,=re.findall(r'(?m)^\s*foreach \(\$patch in ([^\n]+)\) \{\s*$',(android/script).read_text())
    names=re.findall(r"'([^']+\.patch)'",line)
    if not names or len(names)!=len(set(names)):
        raise ValueError('Invalid canonical legacy patch list')
    return names

def menu_hunks(data,folder,name):
    expected={f'b/source/{folder}/src/{name}'.encode(),f'b/source/game/src/{name}'.encode()}
    lines=normalized(data).splitlines(keepends=True)
    selected=False;i=0
    while i<len(lines):
        line=lines[i]
        if line.startswith(b'+++ '):
            selected=line[4:].strip() in expected
        if selected and line.startswith(b'@@ '):
            m=re.match(rb'@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@',line)
            if not m:raise ValueError('Invalid menu hunk header')
            oldstart=int(m[1]);oldcount=int(m[2] or 1);newcount=int(m[4] or 1)
            old=[];new=[];i+=1
            while len(old)<oldcount or len(new)<newcount:
                if i>=len(lines):raise ValueError('Truncated menu patch hunk')
                line=lines[i];i+=1
                if line[:1] in (b' ',b'-'):old.append(line[1:])
                if line[:1] in (b' ',b'+'):new.append(line[1:])
                if line[:1] not in (b' ',b'-',b'+'):raise ValueError('Invalid menu patch line')
            if len(old)!=oldcount or len(new)!=newcount:
                raise ValueError('Invalid menu hunk line counts')
            yield oldstart,old,new
            continue
        if line.startswith(b'diff --git ') or line.startswith(b'--- '):selected=False
        i+=1

def legacy_menu_source(reference,game,android=None):
    folder,name,script,pin,expected=PINS[game]
    source=Path(reference)/folder/'src'/name
    raw=source.read_bytes()
    if sha(raw)!=pin:raise ValueError('Revalidate pinned legacy menu source: '+str(source))
    android=Path(android) if android is not None else Path(__file__).resolve().parent
    result=replay_patches(raw,folder,name,android,patch_order(android,script))
    if sha(result)!=expected:
        raise ValueError(f'{game}: regenerated menu differs from verified source; revalidate patch sequence')
    return result

def replay_patches(raw,folder,name,android,patches):
    contents=normalized(raw).splitlines(keepends=True)
    for patch in patches:
        delta=0
        for start,old,new in menu_hunks((android/patch).read_bytes(),folder,name):
            # Normal unified diff position adjusted by preceding hunks.
            preferred=max(0,start-1)+delta
            if contents[preferred:preferred+len(old)]==old:
                offset=preferred
            else:
                # Existing git apply accepts shifted hunks; require an exact
                # unique full context rather than fuzzy matching or guessing.
                offsets=[i for i in range(len(contents)-len(old)+1) if contents[i:i+len(old)]==old]
                if len(offsets)!=1:raise ValueError(f'{folder}/{name}: ambiguous/missing exact patch context {patch}:{start}')
                offset=offsets[0]
            contents[offset:offset+len(old)]=new
            delta=offset-max(0,start-1)+len(new)-len(old)
    return b''.join(contents)

def main():
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',required=True,type=Path)
    parser.add_argument('--android',type=Path,help='Canonical Android patch/script directory')
    parser.add_argument('--stage',type=Path,help='Absent output stage; writes only with --generate')
    parser.add_argument('--generate',action='store_true')
    args=parser.parse_args()
    results={game:legacy_menu_source(args.reference,game,args.android) for game in PINS}
    if args.generate:
        if args.stage is None:parser.error('--generate requires --stage')
        # Debug replay never overwrites existing generated/archived inputs.
        args.stage.mkdir(parents=True,exist_ok=False)
        for game,subdir in (('redneck','shared-menus'),('exhumed','exhumed-menu')):
            final=args.stage/subdir/PINS[game][1]
            final.parent.mkdir()
            final.write_bytes(results[game])
    for game,data in results.items():
        print(game,len(data),sha(data))

if __name__=='__main__':main()
