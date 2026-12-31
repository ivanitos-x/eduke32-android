"""Differentially replay exact pinned old/new file-list mutation using synthetic names only."""
from pathlib import Path
import subprocess,sys,tempfile,hashlib
root=Path(__file__).resolve().parents[2]; s=subprocess.check_output(['git','show','38db03a81:source/build/src/vfs.cpp'],cwd=root).decode();a=s.index('int32_t klistaddentry('); b=s.index('void klistfree(',a); old=s[a:b]; assert hashlib.sha256(old.encode()).hexdigest()=='265bfb2a7709bd1fb7cfd5d59a7da8bf0d8a0968d8dc210b1ec445fee679e9f2'
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='vfs-list-') as d:
 p=Path(d);(p/'old.inc').write_text(old.replace('klistaddentry(', 'oldListAdd(',1));cl=sys.argv[1] if len(sys.argv)>1 else 'cl'
 for mode in ('android','windows'):
  exe=p/(mode+'.exe');args=[cl,'/nologo','/std:c++17','/EHsc','/O2','/I'+d,'/I'+str(root/'source/build/include')]; args+=['/DTEST_WINDOWS=1'] if mode=='windows' else [];subprocess.run([*args,str(Path(__file__).with_suffix('.cpp')),'/Fe:'+str(exe)],cwd=p,check=True);subprocess.run([str(exe)],check=True)
