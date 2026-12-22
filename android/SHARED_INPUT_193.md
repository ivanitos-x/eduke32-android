# Duke + Shadow Warrior shared input: 0.16.2 Debug (193)

This is a private Debug artifact, not a release. APK: android/build/debug-193/EDuke32-Android-0.16.2-debug-193.apk
SHA-256 cf81c43593d792e4db21866838fea118ae28e17297b8b52efcec8463d6c6f63c; 48,101,068 bytes, package com.codex.eduke32.debug, versionCode 193, versionName 0.16.2-debug.
192 is retained unchanged.

Input authored in core_input.cpp and android_core_input.h now compiles into libeduke_core.so. Game adapters map actions to game functions, shared route tracks ownership until release, even after menu transitions. Added per-custom-source tracking so repeated Down does not leave a button held. Restored C linkage of AndroidReleaseInputs to fix the SW linker error. Native main and voidsw built from source; both import common input symbols from same library. Shared playback adapter enabled for SW; underlying FLAC is still Android playback, native FLAC unavailable with HAVE_FLAC off. Other game music routes unchanged.

Host CoreInputTest.cpp compiled and passed with MSVC: duplicate sources, release across mode change, diagonal normalized movement, relative look signs, stick deadzone, quick tap and reset. ARM64 shared ownership test and APK signing/package/ZIP verification passed. Both clients import 46 common core symbols including nine shared input functions. Build used verify-shared-debug-193.py (no frozen Duke baseline).

Device tests outstanding: verify Classic startup, Polymost/Polymer, camera orientation and speed (touch and joystick), movement, button mappings and pause/resume, menu-to-game release, FLAC/OGG audio, Duke regressions. The phone was not connected via ADB at build time. Do not claim runtime verification from these software tests.

Further unification still requires moving the renderer/world state, SDL context, GL dispatch, full mixer state and game-specific callback boundary coherently.