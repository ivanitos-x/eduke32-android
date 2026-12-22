# VoidSW 0.16.1 Debug 192

APK in android/build/debug-192/EDuke32-Android-0.16.1-debug-192.apk
SHA-256 2c317bab85b43f82ec15bc94382a650c5a3bf99c145c4119e0e7314ffc212ac4
Package com.codex.eduke32.debug. Same signer as 191. NBlood differs only in its ELF build ID. Other non-SW libraries match 191. No game data. Do not overwrite builds 191 or 192.

## Included in 192

Launcher and SW Screen menu select Classic, 32-bit Polymost or Polymer. Android uses its drawable dimensions in place of desktop fullscreen/resolution rows. ScreenBPP and Polymer in voidsw.cfg select the shared renderer. The menu request goes through libeduke_menu and videoSetAndroidRenderer at game, menu and demo loop boundaries. SW supplies nested-pass sprite analysis, camera sprite, cleanup and up to four transient point lights based on STAT_VIS_ON. Test mirrors, stacked rooms, weapon flashes and switching on hardware.

Classic still presents an indexed framebuffer through GLES. SDL creates the window and binds EGL before GL4ES loads. VoidSW checks current context/drawable, moves texture invalidation out of lifecycle callbacks and handles SDL replacement contexts without deleting stale Classic GL names. Unrequested folder-wide mounts were removed from regular group-only launches. 190 vs 191 ARM64 disassembly showed identical mnemonic sequences for SDL_main, videoSetGameMode, videoSetMode, sdlayer_setvideomode_opengl, Classic palette setup/blit and videoShowFrame, with changes to AndroidLaunchShadowWarrior and InitGame. This does not prove the Mali crash cause.

Diagnostics previously returned before recording SW because logName lacked shadowwarrior. Now Send log uses the matching request, voidsw.log in the SW profile, and a unique Debug startup file in app cache. Check native entry, groups, precache, context, GL4ES, first blit, swaps 1/30 and demo header. No POCO on ADB. Device crash resolution and rendering/audio remain unverified.

## Music source changes after 192

Build 192 uses ShadowMusic with MediaPlayer for loose FLAC/OGG and the native game fallback. HAVE_FLAC is absent from both Android Duke and SW targets. Exported MV_PlayFLAC is an error stub in source/audiolib/src/flac.cpp. The shared native FX_Play Vorbis and MUSIC_PlaySong MIDI paths remain available.

The next build uses source/build/include/android_music_player.h and AndroidMusicPlayer for reusable Android file playback, volume, pause and lifecycle. ShadowMusic only maps tracks and session overrides. Only SW opts in. Track02 and Track2 in the root or music folder resolve case-insensitively, FLAC first. Existing other engine routes are unchanged. Targeted native and Java builds plus mapping and launch tests passed. No second APK. Future APK verification should check androidMusic instead of the old shadowMusic JNI name and increment the version code.
