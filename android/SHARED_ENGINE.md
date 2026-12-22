# Duke and VoidSW shared engine migration

## First source milestone after 192

The normal source build now links both libmain.so and libvoidsw.so against one libeduke_core.so. See app/jni/eduke_core.cmake. Both clients use the same ARM64 machine code for the eight mono and stereo mixing kernels, reverb, pitch, OPL3 synthesis and timbre bank, MP3 decoding, indexed palette matching, tile packing, CRC32 and fixed-point math. The library owns MV_GlobalVolume, MV_MixDestination, MV_RightChannelOffset and MV_VolumeSmoothFactor. The SDL game process runs one active game at a time. Do not run two mixers concurrently with this state.

AndroidSoundtrack::control lives in the shared library. VoidSW calls it through GameActivity.androidMusic, AndroidMusicPlayer and ShadowMusic for loose FLAC/OGG. Duke keeps its existing native music selection. Both games use the shared mixer and MP3 decoder. Native Vorbis, the MIDI sequencer and the SoundFont driver are still compiled per client. Neither target enables libFLAC. Do not treat MV_PlayFLAC exports as proof of decoding. No new path was enabled for other games.

This milestone does not replace the full Build engine. The Gradle library check now requires eduke_core. A frozen debugDukeBaseline library from 192 cannot participate in this migration. Use the source-built main target for the next integrated APK. The previous eight-library verification script and shadowMusic JNI check must be updated before packaging. Do not replace the delivered APK.

## Verification

Run in this checkout with the existing non-baseline ARM64 Debug CMake configuration. Substitute the configured NDK LLVM bin and CMake executables if they are not on PATH.

~~~powershell
$cfg = 'android/app/.cxx/Debug/c02qwy6a/arm64-v8a'
$libs = 'android/app/build/intermediates/cxx/Debug/c02qwy6a/obj/arm64-v8a'
cmake --build $cfg --parallel 5 --target eduke_core main voidsw
python android/tests/SharedEngineTest.py $libs $llvmBin --inventory android/build/duke-sw-symbols.tsv --ninja-dir $cfg
~~~

Both ARM64 clients have DT_NEEDED libeduke_core.so. Each imports 38 of its symbols, with 37 common. Only Duke imports fix16_to_str and only VoidSW imports AndroidSoundtrack::control. No strong core definitions remain in either client. No reverse engine dependencies. The unstripped shared library was 520408 bytes with SHA-256 490062c7977a492b3394ee32d487ae06dc7931cc0bd0ff77afb2623da6766df2. This is a link test. No device playback, rendering or APK verification was performed for this milestone.

## Remaining owners

The generated duke-sw-symbols.tsv records dynamic symbol names and types. 4681 defined names still overlap, including weak definitions. The separate duke-sw-symbols.owners.tsv compares strong external object definitions using the current Ninja graph, excluding orphaned object files. 4362 names overlap, grouped by Duke owner as follows.

| Owner | Count | State still owned independently |
| --- | ---: | --- |
| Build | 1794 | engine.cpp owns wall, sector, sprite, headspritesect, sintable, palette and xdim. sdlayer.cpp owns bpp, frameplace and the SDL window/context. polymost.cpp owns rendmode and glrendmode. polymer.cpp owns prlights and androidViewSprite. baselayer.cpp owns glinfo. palette.cpp owns curpalette. compat.cpp owns g_sm_heap. vfs.cpp owns g_modDir. |
| ImGui | 1153 | UI implementation and state |
| GLAD | 809 | GL entry points tied to context setup |
| audiolib | 449 | multivoc.cpp owns MV_Voices, VoiceList, MV_MixRate and callback lifetime |
| MACT | 81 | control.cpp owns CONTROL_ButtonState and mapping state |
| Game and JNI | 76 | 50 game and 26 JNI definitions, including distinct app_main implementations |

Build alone has 1159 text, 482 BSS, 149 initialized data and 4 read-only strong definitions in common. Counts describe names and ownership, not behavioral equivalence. File-local state is not in the symbol totals.

## Callback boundary and next steps

The generated duke-sw-symbols.callbacks.tsv lists exact owner and consumer files for 21 Duke and 22 VoidSW imports from Build, MACT or audiolib into the game and JNI layers. It includes generated shaders and data as well as functions.

1. Introduce a per-session callback table installed before engine initialization. Adapt AndroidPauseGame, AndroidPublishTouchMode, AndroidSetConsoleShown and CONTROL_Android_PollDevices/ClearButton from Duke in_android.cpp and VoidSW sw_android.cpp. Make SW_StartupTrace an optional callback. Keep per-game action IDs, resource discovery, DEF parsing and simulation in their current adapters.
2. Bind app_main, app_crashhandler, faketimerhandler, G_DefaultDefFile, M32RunScript and osdcmd_restartvid. Duke owns Polymer teardown in actors.cpp and sprite animation in G_DoSpriteAnimations. VoidSW owns teardown in game.cpp and SW_PolymerSprites plus SW_AddFlashLights in draw.cpp and vis.cpp. Keep those callbacks game-specific.
3. Move common JNI data and generated shader definitions with their consumers. The remaining imports include droidinfo, ALSA_ClientID/PortID, AndroidGetDisplayRefreshRate, AndroidShowKeyboard, pr_adpf, pr_bigcores and polymost1Frag/Vert. Preserve the existing eduke_menu service, with game-specific menu rows and settings adapters.
4. Move world arrays, renderer, GL dispatch, SDL/context lifetime and allocator/VFS ownership coherently. Avoid two GL owners or mixed allocators. The mixer currently crosses a C++ VoiceNode pointer boundary. Keep identical struct layouts and Android ABI flags until the full voice allocator and SDL audio driver move together.
5. Re-run the ELF inventory, then validate Classic start, both GL modes, suspend/resume, audio, controls and settings on the POCO before claiming runtime success. Keep NBlood, Redneck, Exhumed and demo export outside this migration.
