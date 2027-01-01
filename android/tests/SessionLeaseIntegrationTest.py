"""Source contract for the authenticated exclusive game-session wiring; host policy is tested separately."""
from pathlib import Path
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
java = root/'app/src/main/java/com/codex/eduke32'
manifest = ET.parse(root/'app/src/main/AndroidManifest.xml').getroot()
android = '{http://schemas.android.com/apk/res/android}'
queries = {p.get(android+'name') for p in manifest.findall('./queries/package')}
assert queries == {'com.codex.eduke32','com.codex.eduke32.debug'}
service = manifest.find('./application/service')
assert service.get(android+'name') == 'com.codex.eduke32.SessionArbiterService'
assert service.get(android+'exported') == 'true' and service.find('intent-filter') is None
game = next(a for a in manifest.findall('./application/activity') if a.get(android+'name').endswith('GameActivity'))
assert game.get(android+'exported') == 'false'
identity = (java/'SessionPeerIdentity.java').read_text(encoding='utf-8')
for pin in ('28d72855b6c92f7f1177bdbcf7b043a11081636f89328c660c2021dff1b55887','e0af350e2d4037d74d27ce9c4c6f859b3185dc53b99847d908bb34b0dd2629fd'):
    assert pin in identity
assert 'getPackagesForUid(uid)' in identity and 'all.length!=1' in identity
assert 'getApkContentsSigners()' in identity and 'GET_SIGNATURES' in identity
service_src = (java/'SessionArbiterService.java').read_text(encoding='utf-8')
assert service_src.index('SessionPeerIdentity.caller(') < service_src.index('policy.reserve(')
assert service_src.index('data.enforceInterface') < service_src.index('SessionPeerIdentity.caller(')
assert 'linkToDeath' in service_src and 'AtomicFile' in service_src and 'getFD().sync()' in service_src
client = (java/'SessionLeaseClient.java').read_text(encoding='utf-8')
assert 'FLAG_RECEIVER' not in client and 'setComponent(new ComponentName' in client
assert 'SessionPeerIdentity.caller(activity,Binder.getCallingUid())' in client
assert 'remote.transact(method,data,reply,0)' in client
assert 'SessionArbiterService.STATUS' in client and 'SessionArbiterService.ATTACH' in client
launcher = (java/'LauncherActivity.java').read_text(encoding='utf-8')
launch = launcher[launcher.index('private void startFresh(LaunchPlan'):launcher.index('@Override',launcher.index('private void startFreshLeased(LaunchPlan'))]
assert launch.index('SessionLeaseClient.acquire') < launch.index('SaveFolderSync.prepareScoped')
assert launch.index('exclusiveReservation.addTo(intent)') < launch.index('startActivity(intent)')
assert 'attempt.set(true)' in launch and 'releaseExclusiveReservation()' in launch
activity = (java/'GameActivity.java').read_text(encoding='utf-8')
sdl = (root/'SDL/android-project/app/src/main/java/org/libsdl/app/SDLActivity.java').read_text(encoding='utf-8')
assert sdl.index('if (cancelSDLLaunch())') < sdl.index('loadLibraries();',sdl.index('if (cancelSDLLaunch())'))
gate = activity[activity.index('protected boolean cancelSDLLaunch()'):activity.index('public void loadLibraries()')]
assert 'SessionLeaseClient.attach' in gate and 'return true;' in gate
shutdown = activity[activity.index('Thread nativeThread=mSDLThread'):activity.index('public void reportVideoError')]
assert shutdown.index('super.onDestroy()') < shutdown.index('SaveFolderSync.flush()') < shutdown.index('exclusiveLease.acknowledge')
assert '!nativeThread.isAlive()' in shutdown and 'if(!exited)return' in shutdown
assert 'exclusiveLease.abortBeforeStart()' in shutdown
assert 'if(SDLActivity.mSingleton.beforeNativeGameStart())' in sdl
start=activity[activity.index('protected boolean beforeNativeGameStart()'):activity.index('public void loadLibraries()')]
assert start.index('exclusiveLease.start()') < start.index('SaveFolderSync.start(')
assert 'return SaveFolderSync.start(' in start
assert 'session != null && exclusiveLease==null' in activity
print('PASS exclusive session manifest, pinned IPC caller, pre-SDL reservation, exit/SAF acknowledgement and cancellation contract')