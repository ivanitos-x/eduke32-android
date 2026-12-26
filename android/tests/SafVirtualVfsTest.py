"""Generate synthetic Java scoped policy data and exercise actual VFS functions.
Usage: python SafVirtualVfsTest.py cl <JDK bin> [generated nblood-saf-vfs.cpp]
"""
from pathlib import Path
import sys,subprocess,tempfile
root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1]; jdk=Path(sys.argv[2])
vfs=Path(sys.argv[3]) if len(sys.argv)>3 else root/'source/build/src/vfs.cpp'
src=vfs.read_text(encoding='utf8')
start=src.index('static inline buildvfs_kfd openfrompath_internal(')
end=src.index('\nbuildvfs_kfd openfrompath(',start)
# Include the production virtual-resource helper (normal relative or NBlood's absolute include).
open_block=src[start:end]
sig='static int32_t kopen_internal('
start=src.rindex(sig)
end=src.index('\nvoid krename(',start)
kopen_block=src[start:end]
java=root/'android/app/src/main/java/com/codex/eduke32'
tests=root/'android/tests'
fixture=tests/'SafVirtualResourceFixture.java'
with tempfile.TemporaryDirectory() as folder:
    work=Path(folder);classes=work/'classes';classes.mkdir()
    suf='.exe' if sys.platform=='win32' else ''
    def run(args):subprocess.run(args,cwd=work,check=True)
    run([jdk/('javac'+suf),'-sourcepath',java.parent.parent.parent,'-d',classes,
         java/'SafPathSearch.java',fixture,tests/'SafPathSearchTest.java',tests/'ScopedResourcesTest.java'])
    scope=work/'scope';mapping=work/'mapping.tsv'
    run([jdk/('java'+suf),'-cp',classes,'com.codex.eduke32.SafVirtualResourceFixture',scope,mapping])
    run([jdk/('java'+suf),'-cp',classes,'com.codex.eduke32.SafPathSearchTest',scope])
    run([jdk/('java'+suf),'-cp',classes,'com.codex.eduke32.ScopedResourcesTest',work])
    (work/'vfs-open-under-test.inc').write_text(open_block)
    (work/'vfs-kopen-under-test.inc').write_text(kopen_block)
    exe=work/('test'+suf); include=root/'source/build/include'
    if Path(compiler).name.lower() in ('cl','cl.exe'):
        args=[compiler,'/nologo','/std:c++17','/EHsc','/O2','/J','/I'+folder,'/I'+str(include),'/Fe:'+str(exe)]
    else:
        args=[compiler,'-std=c++17','-O2','-funsigned-char','-I',work,'-I',include,'-o',exe]
    run(args+[tests/'SafVirtualVfsTest.cpp'])
    run([exe,mapping])
