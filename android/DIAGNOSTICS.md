# Android diagnostics

Use the Gradle property -PDIAGNOSTICS=true (default for the repair build) or -PDIAGNOSTICS=false. Java reads org.libsdl.app.BuildConfig.DIAGNOSTICS. CMake defaults to ON and Gradle supplies -DDIAGNOSTICS=OFF for a disabled build.

Build the arm64 main, nblood and eduke_menu targets first. Run rebuild-rednukem-menus.ps1 and rebuild-exhumed-menu.ps1 with the same -CompileCommands file from that configuration and the existing -MigrationDirectory. Their compiler flags and shared objects come from that build. Assemble the release with the same property and NBlood source directory. APK verification rejects mismatched engine tracing. Use the CLAP Gradle profile and analyze all diagnostic logs with CLAP first.

In builds with diagnostics compiled in, open Game Setup and turn on Diagnostics. The setting starts off and persists across games. The top overlay updates at most once per second and reports submitted FPS over a one-second window. A missing GPU or refresh rate means the active renderer or display did not supply it. Turn Diagnostics off to remove the overlay, stop the optional logcat collector and disable the probes. Share Log can still collect a bounded warning and error snapshot on demand.

The flag controls optional timing, surface sampling, sprite texture queries and renderer traces. Core errors, session identity, Share Log, gameplay FPS and EGL checks required for resizing remain available. Submitted FPS measures 60 frame intervals after a display change, launch or restore. It does not measure panel presentation. A frame cap of -2 means Unlimited.

## Polymer lights

Look for the INFO line starting with 'Polymer lights' in Share Log after the CLAP report. The first submitted world view after each board load records the live settings. Subsequent samples cover one submitted view interval per second. Only changes to settings, counts, peak pass depth or rejection categories produce another line. Rapid changes between samples can be missed.

- pr_lighting uses 0 (Off), 1 (Full) or 2 (Map only). r_pr_defaultlights is a Duke game setting. Other engines report n/a.
- maxpasses_cfg and maxpasses_live are the requested and runtime loop limits. peak is the highest light slot actually used plus one. A first pass can run before the loop tests the limit.
- active is the engine light count at the start of the sampled view. visible counts distinct light slots bound after shader overrides, including models and linked views. first and extra count bindings, not pixels. A single light can affect many surfaces with zero extra passes.
- shadows_cfg and maps_cfg are the requested switch and count. allocated is the number of available Android shadow targets. limit is the usable count with the switch applied. shadows_live indicates a nonzero usable limit. rendered counts completed shadow views. Allocation alone does not prove that a spotlight cast a shadow.
- rejects counts calls refused by polymer_addlight since the previous sample, capped at 65535 per reason. Game-side decisions to skip calling the renderer are outside these counters.
