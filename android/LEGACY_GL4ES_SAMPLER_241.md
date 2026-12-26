# Legacy GL4ES sampler archive (Android 241)

The ordinary and SAF Redneck/Exhumed adapters still depend on a pinned external legacy archive via their existing response files. This is a reproducibility prerequisite, not a standalone source build. The Android 241 sampler dirty-watermark correction changes one object only. `legacy-sampler-archive.ps1` is shared by the ordinary Redneck, ordinary Exhumed and SAF adapter build scripts. The original legacy archive is never modified.

Inputs (SHA-256):

- Pinned external legacy `libGL.a`: `ae4a33e5a1823cfe99656b75cf62580593d721a9451f05bb12ab2b64b315405c`
- Reviewed tracked current `android/app/jni/lib/libGL.a`: `02c3956b193902ce96cfcf9e0ac20d5233e032ec450dc65e8aecb1d8e543d093`
- Reviewed corrected `samplers.c.o`: `538b0740ad8921abdceed266ff094c08d4c521300085a979d8c36e7aa3e7b9b3`
- Deterministic staged legacy `libGL.a`: `41e1cadad7f7bb62c65315c3c9d086d7558eea05b3859eb0bda768036fba4811`

Using the NDK `llvm-ar` adjacent to the existing compiler, the helper extracts exactly the reviewed member from the tracked archive, copies the pinned legacy archive into the current adapter stage, and replaces that member. It verifies the complete output hash and replaces exactly one quoted response-file archive path. Existing reviewed staged outputs are reused; SAF can consume a previously corrected ordinary response by copying its reviewed archive into its own stage. All other archive members are byte-identical. Unknown inputs or duplicate/missing response paths fail closed. A full native build may regenerate the tracked archive with different debug metadata; in that case revalidate the artifact and hashes before using this pinned recipe. Do not silently substitute a different legacy archive or regenerate hashes without reviewing the code and ABI.

The host test `Gl4esSamplerDirtyParityTest.py` generates synthetic C fixtures from the actual functions. The baseline exposes stale state for a bound sampler and the corrected function passes all 36 nearest/linear/mipmap transitions on multiple bound units. `LegacySamplerArchiveTest.ps1` accepts the existing compiler and four regular/SAF response files and verifies archive and response-path behavior, including repeated use and rejected inputs. Generate in a fresh ignored build folder. Actual Android device rendering is a separate check; this fix does not establish the cause of intermittent black mirrors.
