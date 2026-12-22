# Shadow Warrior 0.16.0 Debug 191

Local artifact in android/build/debug-191/EDuke32-Android-0.16.0-debug-191.apk
SHA-256 3c8fc980f1479f65185bdaecb7a3a599f4abb999a37ee5401b312a7abe6afa95
Package com.codex.eduke32.debug. Built with android/build/verify-voidsw-debug-191.py adapted from 190. Only libvoidsw.so changed among eight native libraries.

Select the original SW.GRP folder. Launch Arguments accepts eduke32, sw or voidsw. Try the default launch, then -map NAME.MAP or -d NAME.DMO with an optional -music Music/Track02.flac. Map and demo paths must fit 15 UTF-8 bytes. Use registered data for custom maps. Normal startup discovers single-player DMO candidates in SW.GRP and the folder. Emergency launch skips attract discovery. Music uses Android MediaPlayer with root and music folder lookup, then native fallback. The mini bar is the new default. Saved settings take priority.

No ADB devices were listed. Verify real menu playback, demo compatibility, audio, pause/resume, mouse direction and mini HUD on POCO M5. Classic remains the only exposed renderer. The Android VoidSW target uses the shared menu library and input adapter but still has SW-specific menus. Validate the shared Polymost path and add real Polymer support before exposing additional modes. No release or installation.
