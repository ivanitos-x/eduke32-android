# Shared GL4ES: Android 0.17 SAF development

The standard SAF Debug package (com.codex.eduke32.saf) now selects
EDUKE_SHARED_GL4ES=ON in Gradle. Full-access Debug and Release retain
per-client static GL4ES (EDUKE_SHARED_GL4ES=OFF). No alternate application ID,
test-only Java storage policy, game-data rewrite, or private profile is used.
Normal SAF settings, document-tree grants, game save snapshots and backup
behavior are unchanged from public build 245.

The source-controlled bridge exports only EDukeGL_Open_v2,
EDukeGL_Close_v2, and EDukeGL_CanUse_v2. Each game owns its GLAD pointers
and ImGui state, and resolves the 48 directly linked ImGui GLES entry points
through the translator's dispatch. The SDL lifecycle guard is enabled only
for shared mode. A lease is valid for one game owner thread and EGL context
generation; a true replacement/context-loss condition intentionally ends
that disposable game process (exit 75) rather than using stale GL state.
Unsaved in-game progress may be lost under that recovery path; this remains
a device-validation concern. Same-context drawable replacement is permitted.
Historical implementation symbol/log names containing Private refer to the
lease implementation, not a separate APK package.

Build the standard SAF CMake targets with the pinned NBlood checkout and
EDUKE_SHARED_GL4ES=ON; build current main, voidsw, nblood, eduke_core,
eduke_gl4es and SDL2; then use rebuild-saf-adapters.ps1 with the matching
SAF compile database and pinned legacy adapter inputs to relink Redneck and
Exhumed against the same SDL and GL4ES DSOs. The script rejects unexpected
legacy archive hashes and mixed static/shared input. Package with
-PSAF_EXPERIMENT=true -PDIAGNOSTICS=true -PnbloodSourceDir=... :app:assembleDebug.
The Gradle verifier rejects old static-linked SAF clients and a shared DSO in
ordinary packages. CMake puts newly built GL archives in its binary directory
rather than overwriting the historical source-tree archive.

Build 250 candidate was produced using the verified 245 CPU-combined native
objects and the reviewed 249 GL4ES/SDL artifacts, after reproducing all five
CPU-combined ELF baselines byte-for-byte. Thirteen affected ARM64 translation
units (engine, sdlayer, Polymer, ImGui GL renderer for three source-built
clients, plus VoidSW jsector) were compiled from this integrated configuration
and linked with prior verified objects, with per-client export parity, exact
shared library dependencies, no direct client GLES imports, and no duplicate
GL4ES or CPU helper definitions. A clean complete from-source CMake build
of this new configuration and the full-access comparison are still pending.
The standard 250 APK was signed with the 245 debug signer, validated with
APK tools, all ten native archive payloads matched the verified staging
files, and all bundled assets matched 245 exactly. Normal SAF Java storage
sources are unchanged.

The ordinary SW mirror registration adjustment carried from private 249 is
experimental and not established as a device fix. Polymer mirrors/camera
and forcefields must be tested across filters, renderer transitions, and
screen lock/resume, together with all five clients' sound, menus and saves.
Do not merge into a public stable release on host tests alone.
