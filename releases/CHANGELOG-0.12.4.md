# EDuke32 Android 0.12.4

- Launcher presets and touch layouts are backed up as separate JSON files in Documents/EDuke32/Presets, outside the app's private directory.
- After reinstalling, grant storage access and use Preset backup to restore saved settings. Game files are never copied into the backup.
- Updated the factory touch layout with the captured FPS position and Quick Save, Quick Load, and Screenshot buttons. Existing custom layouts are retained.
- Production releases now use the original application ID and signing key, the EDuke32 app label, and a non-debuggable build with optional diagnostics compiled out.
- The separate Debug variant uses its own application ID and debug signing configuration.

Game data not included.
