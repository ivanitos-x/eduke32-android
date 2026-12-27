"""Compare exact pre-extraction and candidate ARM64 APKs/native zip stages."""
from argparse import ArgumentParser
from pathlib import Path
from zipfile import ZipFile
import re, subprocess, tempfile
from CodecElfOwnershipTest import CORE,CLIENTS,inspect,require,tool_path

p=ArgumentParser(description=__doc__)
p.add_argument('baseline',type=Path)
p.add_argument('candidate',type=Path)
p.add_argument('ndk_tools',type=Path)
a=p.parse_args()
original=set(re.findall(r'EDUKE_MINIZ_(?:RESULT|VOID|STREAM_INIT)\([^,]+,\s*(\w+),',(Path(__file__).resolve().parents[1]/'app/jni/core_miniz_api.inc').read_text()))
assert len(original)==43
new_api={'eduke_core_'+name for name in original}|{'eduke_core_miniz_push','eduke_core_miniz_pop'}
before=inspect(a.baseline,a.ndk_tools,lambda _:True)
after=inspect(a.candidate,a.ndk_tools,lambda _:True)
for name in (CORE,)+CLIENTS:
    deps,ex,im=before[name]
    require(not new_api&(ex|im),f'{name}: select pre-extraction baseline')
    if name==CORE:
        ex|=new_api
        require(not any(sym.startswith(('g_MemErr','_xmalloc','_xrealloc','_xfree')) for sym in after[name][2]),'core must not import client allocator')
        # API24 emulated TLS is provided by the existing libc++_shared dependency.
        im.add("__emutls_get_address")
    else:
        require(original<=ex,f'{name}: missing old miniz API')
        im|=new_api
    for label,old,new in zip(('dependencies','exports','imports'),(deps,ex,im),after[name]):
        require(old==new,f'{name}: unexpected {label} delta {sorted(old^new)[:8]}')
with ZipFile(a.baseline) as old, ZipFile(a.candidate) as new:
    cxx="lib/arm64-v8a/libc++_shared.so"
    require(old.read(cxx)==new.read(cxx), "TLS provider must remain byte-identical")
    with tempfile.TemporaryDirectory() as directory:
        provider=Path(directory)/"libc++_shared.so"
        provider.write_bytes(new.read(cxx))
        symbols=subprocess.check_output([str(tool_path(a.ndk_tools,"llvm-nm")),"-D","--defined-only",str(provider)],text=True)
        require(any(line.endswith(" __emutls_get_address") for line in symbols.splitlines()),"emulated TLS provider missing")
    delta=sum(new.getinfo('lib/arm64-v8a/lib'+n+'.so').file_size-old.getinfo('lib/arm64-v8a/lib'+n+'.so').file_size for n in (CORE,)+CLIENTS)
print(f'PASS old client ABI, exact dependencies and imports, 43 core codec exports + 2 scoped allocator entrypoints; stripped native delta {delta} bytes')
