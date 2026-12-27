# EDuke32 Android 0.17.48 — SAF Release (274)

## Highlights
- Storage Access Framework is now the default for production Android builds. The app uses the existing package ID and signing certificate; select the previous game folder in Android's system picker to grant access. No broad storage permissions are requested.
- Existing path-based custom presets can request access to their original folders. Matching legacy BAT selections and private Shadow Warrior progress are migrated without overwriting newer saves. Original game files remain unchanged.
- Shared Build Engine libraries consolidate audio processing, input, compression, image codecs, hashing, tessellation, light sorting, ImGui utilities, and one GL4ES translator across Duke, Blood, Redneck, Shadow Warrior, and Exhumed.
- Shadow Warrior includes a player-recorded attract-mode replay compatible with the original game, Wanton Destruction, and Twin Dragon where the first map matches the recorded level.
- Renderer, SAF mod path, save, menu, FPS display and lifecycle fixes accumulated in the 0.17 development line. The temporary four-frame focus-recovery pacing is not a permanent FPS cap; notification-shade stalls remain a known intermittent issue.
- Production diagnostics are disabled. No debug APK or game data is included.

## Verification
- All five engine libraries were freshly built with DIAGNOSTICS=OFF, linking the shared core and GL4ES. Both legacy adapters were rebuilt from the known source inputs rather than reused from Debug.
- Game replay compatibility tests: 23 passed; legacy storage metadata tests: 14 passed. APK signature, package ID, alignment, native ABI and scoped-only permissions verified.
- Release upgrade was installed over the prior signed 0.16.15 installation for runtime acceptance. Gameplay acceptance is to be confirmed before public publication.

## Artifact
- EDuke32-0.17.48-release-274.apk — 40,883,829 bytes.
- SHA-256: d10a3ee967dfa3668a71f8cec545a8c900f0e31e43f4d524e8e7f640d02a337a.
