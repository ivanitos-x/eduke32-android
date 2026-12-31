"""Test actual NB touch owner wrapper and native menu adapter with owner/game widget spies."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2];s=(root/'android/app/jni/nblood_android.cpp').read_text();a=s.index('namespace {\nCoreInput::TouchSettingsOwner touchSettings;');b=s.index('\nstatic int LaunchBlood',a)
assert s.index('CoreInput::scaleTouchMovement(side, forward, touchSettings.snapshot().axes);')>s.index('if (!usesTickMovement() || !gGameStarted')
assert 'legacyMoveDirections.store(NBloodTouchMove::legacyDirections(x, y));' in s
assert 'settings.axes.yaw / 5.f' in s and 'settings.axes.pitch / 5.f' in s
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='nb-touch-') as d:
 p=Path(d);(p/'owner.inc').write_text(s[a:b].replace('__attribute__((visibility("hidden"))) ',''));(p/'menu.inc').write_text((root/'android/app/jni/nblood_touch_menu.inc').read_text().replace('#include "../../../source/build/include/android_touch_settings.h"','').replace('__attribute__((visibility("hidden"))) ',''));subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/O2','/I'+str(root/'source/build/include'),'/I'+str(root/'android/app/jni'),'/I'+d,str(Path(__file__).with_suffix('.cpp')),'/Fe:'+str(p/'test.exe')],cwd=p,check=True);subprocess.run([str(p/'test.exe')],check=True)
