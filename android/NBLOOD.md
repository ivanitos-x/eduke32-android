# Blood (NBlood) in the Android port

The Android port uses [NBlood at af094bfa6b6f29df6ac45ab72138e92ac00ca583](https://github.com/NBlood/NBlood/tree/af094bfa6b6f29df6ac45ab72138e92ac00ca583).
Keep [the NBlood GPLv2 license](https://github.com/NBlood/NBlood/blob/af094bfa6b6f29df6ac45ab72138e92ac00ca583/source/blood/gpl-2.0.txt)
and [the Build source license](https://github.com/NBlood/NBlood/blob/af094bfa6b6f29df6ac45ab72138e92ac00ca583/source/build/buildlic.txt)
with the corresponding source. The Android adaptations are in `app/jni/nblood.cmake` and `app/jni/nblood_android.cpp`.

From the port's root, with the Android SDK, NDK and JDK configured, run:

```powershell
$nbloodCheckout = 'C:/path/to/pinned/NBlood'
.\android\gradlew.bat -p android "-PnbloodSourceDir=$nbloodCheckout" assembleDebug
```

The debug build enables the Blood preset in the separate package
`com.codex.eduke32.nbloodtest`. To build the same preset alongside the other
games in the standard `com.codex.eduke32` package, use the release build:

```powershell
.\android\gradlew.bat -p android "-PnbloodSourceDir=$nbloodCheckout" assembleRelease
```

Both builds compile NBlood from source. Retail Blood data is provided by the
player at runtime.

Select **Blood (NBlood)**, then choose the folder containing your Blood 1.21 data.
The port reads assets from that folder and writes its config, saves and log in
its `nblood-android` subfolder. Start a new game in **The Way of All Flesh** to
test E1M1 in Classic. Check movement, look, fire, use, the pause menu, and
save/load before relying on the build for progress.

## Redneck Rampage and Exhumed libraries

A clean checkout needs ARM64 `libredneck.so` and `libexhumed.so` in
`app/src/main/jniLibs/arm64-v8a`. Supply them using
`rebuild-rednukem-menus.ps1` and `rebuild-exhumed-menu.ps1`, or extract the
two `lib/arm64-v8a/` entries from the verified Android 0.9.8 APK for this
integration baseline. Packaging checks the final APK for all enabled engines
and the shared SDL, menu, and C++ libraries.

Pass `-PnbloodTestPackage=true` to build the release variant under
`com.codex.eduke32.nbloodtest` for side-by-side testing.
