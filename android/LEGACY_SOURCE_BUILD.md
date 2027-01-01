# Building RR and Exhumed from source

Use the pinned Rednukem reference source tree containing both rr/src and exhumed/src.
The source build reads no previous response file or compiled game objects.
It uses the current CMake database, the pinned reference, Git history for the
Debug ART decoder, checked-in patches and the existing tile inspector script.

Run the commands below from the repository root on Windows with Python 3,
PowerShell 7, Git and the Android NDK available. Set $cfg to the configured
arm64-v8a CMake directory and $ref to the reference source directory.
Use shared GL4ES with diagnostics on for Debug and off for Release.
Build main, voidsw and nblood first in the same checkout.

~~~powershell
$stage = "android/build/source-adapters/debug"
$commands = Join-Path $cfg "compile_commands.json"
$inputs = @("--commands", $commands, "--legacy-reference", $ref, "--stage", $stage)
python android/rebuild-saf-release-adapters.py --from-source @inputs --plan
python android/rebuild-saf-release-adapters.py --from-source @inputs
python android/tests/LegacySourcePlanTest.py @inputs
~~~

Choose a different stage for each configuration. The stage must be inside
the checkout for Git patch generation. The builder writes a compile manifest,
link responses, full libraries and stripped libraries under the stage.
The stripped libraries are in saf-adapters/arm64-v8a. Packaging is separate.

The audit checks each input against the compiler database or the per-stage
manifest. It also rejects foreign RR input stages and checks the MP3 decoder
imports of all five clients against the shared core. Run the following
additional tests in an MSVC developer shell. The voice test uses silence.

~~~powershell
python android/tests/NBloodMp3VoiceTest.py --cfg $cfg
python android/tests/NBloodWaveMusicBoundsTest.py --sound "$cfg/nblood-sound.cpp" --formats "$cfg/nblood-formats.cpp"
python android/tests/AndroidKeyEventParityTest.py --baseline e2e30dd64
~~~

Use --compile-only and --link-only together only when the compiler inputs,
including headers, stay unchanged between steps. Use a full build after edits.
The older --response-directory option remains available for Release comparisons.
