# EDuke32 Android 0.17.49 — SAF Release (275)

This supersedes internal release candidate 274. The first in-place update from 0.16.15 revealed that an existing direct-folder marker could block the new SAF save/restore path. 275 respects the existing marker only in non-SAF builds, and never falls back to the old direct folder when a scoped profile is not bound. No marker, preset, original game file or app data was removed.

The 275 APK contains the exact ten native libraries and five assets verified in 274. Its changes are launcher/save synchronization and version metadata only. Native diagnostics are disabled; all five engines use the shared GL4ES/core. The user-recorded Shadow Warrior demo remains included.

Artifact: EDuke32-0.17.49-release-275.apk (40,883,844 bytes), SHA-256 3e2e4c922a8710b855035b8624864c4e27d55976399115ed980c3527d5ddfde2. Release signer matches the previously installed 0.16.15. Upgrade installed with adb install -r; runtime acceptance remains a separate check before public release.
