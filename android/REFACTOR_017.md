# EDuke32 Android 0.17 refactoring

## Goal
Reduce duplication and make the Android port maintainable without replacing stable game rules, resources, rendering APIs, or save formats. Both ordinary Debug and SAF Debug remain supported while their storage approaches are isolated behind the existing resource abstractions.

## Baseline and boundaries
- 0.16.32 SAF Debug (224): known-good notification-shade recovery and compact HUD keys; SW Polymost sky seam is unresolved.
- 0.16.33 SAF Debug (225): alternate tall ART sky path rejected in on-device use. Removed that experiment from 0.17; preserve the APK and source checkpoint externally.
- The previous attempt to fix Save As overwrote existing presets; it was reverted. Do not reapply it unchanged. SAF read/write grants, backup validation, and runtime storage regressions are deferred rather than described as fixed.
- Existing eduke_menu and eduke_core are intentional shared targets. Duke and VoidSW are separate native clients; NBlood and other legacy adapters have pinned/generated source integration. Keep per-game data and rules separate.

## Staged work
1. **Build contract**: extract identical CMake client definitions/options/libraries. Preserve include order, per-game definitions, source lists, linker order and the eduke_core compatibility boundary; compare before/after compile_commands for unchanged commands. Build ordinary Debug and SAF Debug; no automatic installation or publication.
2. **Common runtime contract**: map Android Java GameActivity, LauncherActivity and native adapters to the existing common menu/input/settings services. Start with one small behavior-preserving duplication reduction, then build and test both flavors.
3. **Storage contract**: review ResourceTree, SAF launch/resource adapters, presets and save-sync boundaries as a distinct task. Reproduce Duke3D -> SSTTC -> Save As -> restart using test fixtures; do not touch real saves or migrate user data as a side effect.
4. **Engine adapters**: unify only identical behavior (menu and touch contracts, audio settings, diagnostics). Keep engine-specific semantics in adapters. Do not merge large renderers or invent another virtual engine.
5. **Verification**: repeat smoke checks for Duke, NBlood, Shadow Warrior, Redneck and Exhumed, loading/renderer transitions/controls/save and audio. Confirm persisted paths and permission compatibility; report what remains unverified. Release only after user validation.

Graphify is a navigation aid, not a proof of complete dependency coverage. The main graph includes SDL; source/build requires its own graph root. Consult the compact architecture map, narrow graph queries, source, and compile database. Re-index only changed code when needed; no remote uploads or paid API. Keep local machine-specific AGENTS.md out of release commits.
