# EDuke32 Android 0.18.22 - SAF Release (300)

This cumulative maintenance release is based on the tested Debug checkpoint 300 (`8e07d74772409a2fced341cbbca3748464a74f81`), with production diagnostics disabled and the existing SAF app identity preserved.

## Changes since 0.17.51 (277)

- Shared more native Build Engine code across Duke Nukem 3D, Blood/NBlood, Shadow Warrior, Redneck Rampage/Rides Again and Exhumed, preserving game rules, file formats and client-owned runtime state. The common library now hosts additional CRC/fixed-point math, memory/raster kernels, ANM decoding, script preprocessing, palette matching, tile packing, voxel atlas/mesh generation, MD3 geometry and Ogg/Vorbis math/framing/synthesis.
- Gate Duke frame submission during Android notification-shade transitions. Debug and Release use the same SAF storage policy. This does not claim the occasional device-specific graphics stall is eliminated.
- Preserve campaign saves independently. Blood and Cryptic Passage use distinct save namespaces; Shadow Warrior keeps campaign-specific save slots and writes atomically. Export ordinary save files through SAF, recovering legacy backup only when a destination is missing. Keep only current launcher presets and touch-layout backups for reinstall recovery.
- Share Shadow Warrior player preferences across Original, Wanton Destruction and Twin Dragon within the same selected game tree. Preserve campaign-specific settings and existing explicit values, including zero volume.
- Route legacy Shadow Warrior Polymer voxels through the existing World renderer path when eligible. Correct legacy SW voxel yaw and wall scaling to match the Build/Polymost convention. Other rendering paths and external assets are unchanged.

## Known issue

A Blood voxel visual/placement issue remains reported after Debug 300 testing. The user requested publication despite this open issue. No device-wide voxel correctness, performance improvement or Android rendering regression-free claim is made; this Release is an interim maintenance checkpoint.
