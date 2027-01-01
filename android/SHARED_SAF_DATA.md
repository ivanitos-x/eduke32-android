# Shared user data scope

Debug and Release versions containing this change use the same launcher metadata
folder, `Documents/EDuke32/Launcher-shared`, under the explicitly selected
read/write SAF tree. Each Android package still needs its own persisted grant.

Only user metadata (presets and touch layout) is written there. Earlier
`Launcher`, `Launcher-debug`, `Presets`, `Presets-debug` and `Presets-SAF`
documents are retained and read only. Older builds do not use the shared
namespace. If their backups diverge, no automatic winner is selected; a newly
installed package can still restore its own valid legacy snapshot locally.
No legacy documents, game assets or unrelated files are deleted.

Alternating packages is supported when the game has exited and the selected
provider can publish and rename documents reliably. A private per-package
journal retains each shared document's last remote digest and last local
digest. A clean local snapshot can follow a newer remote one. Local edits are
published only when the remote document is unchanged or absent for the initial
unconflicted publication. Concurrent divergent changes, a missing previously
known document, or an unfinished foreign transaction stop synchronization;
both copies are kept. In-game layout edits are retained locally and synchronized
after exit. Provider listings and read verification do not establish a
cross-package filesystem lock: simultaneous applications editing the same
data are not a supported workflow. Do not delete or rename a pending
transaction document blindly, especially after uninstalling its owning package.

Native saves and CFG files still use the selected game folder's existing
`saves/<game>/<addon>` namespace (addon for Shadow Warrior). The private
profile is refreshed before starting the engine only when its last confirmed
baseline proves it has no local divergence. If remote and local both changed,
or a known shared copy is missing, launch stops with a warning instead of
silently loading stale data. Legacy save recovery is read-only, once per
historical location. No game resources are modified.

Host fixtures cover alternating packages, preset rename/delete, layout edits,
save/CFG refresh, dirty conflicts, grant and active-session restrictions,
provider changes, pending journals and legacy preservation. Android provider
behavior and actual cross-package lifecycle still require device verification.
