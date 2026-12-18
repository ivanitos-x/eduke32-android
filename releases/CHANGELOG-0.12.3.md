# EDuke32 Android 0.12.3

- Shared interactive-object current-sector activation across Duke/BloodCM, Redneck/Rides Again, NBlood and Exhumed. Tap the lift wall or an empty scene area while standing on an operable platform; each game keeps its native lock and key checks.
- NBlood interaction reach matches Duke (1280 Build units).
- Directly tapped switches and pickups retain priority; unobstructed upper and lower screen areas support world taps.
- Optional diagnostics log accepted world taps and NBlood interaction results without per-frame logging.

Verified: signed arm64 APK, all four engine libraries rebuilt, WorldTap regression passed, CLAP reported no build errors, and the lift fix was confirmed by the user on POCO M5 in Duke Nukem 3D. Other games compile; full gameplay validation of every game is pending.
