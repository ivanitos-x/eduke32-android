package com.codex.eduke32;

import java.io.IOException;
import java.util.Objects;

/** Conservative sequential synchronization of a single canonical document.
 * The local and remote digests are separate because restoring JSON may normalize it.
 * An absent baseline is never permission to overwrite either existing copy.
 */
final class SharedSnapshotPolicy {
    enum Action { KEEP, PULL, PUSH }
    private SharedSnapshotPolicy() {}
    static Action decide(String local, String remote, String oldLocal, String oldRemote,
                         boolean virgin, String legacy) throws IOException {
        if (local == null) throw new IOException("Missing local snapshot");
        // A completed transaction may have retained only its remote digest before
        // the process stopped. Exact equality still establishes a clean baseline.
        if (remote != null && remote.equals(local)) return Action.KEEP;
        if ((oldLocal == null) != (oldRemote == null))
            throw new IOException("Incomplete shared snapshot baseline; kept both copies");
        if (oldRemote == null) {
            if (remote == null) {
                if (legacy == null || local.equals(legacy)) return Action.PUSH;
                if (virgin) return Action.PULL;
            } else if (virgin || local.equals(legacy)) {
                return Action.PULL;
            }
            throw new IOException("Different saved metadata exists; kept local and shared copies");
        }
        if (remote == null)
            throw new IOException("Shared metadata is missing; kept local copy");
        if (Objects.equals(remote, oldRemote))
            return Objects.equals(local, oldLocal) ? Action.KEEP : Action.PUSH;
        if (Objects.equals(local, oldLocal)) return Action.PULL;
        throw new IOException("Both copies changed; kept local and shared copies");
    }
    static final class LegacyConflict extends IOException {
        LegacyConflict(){super("Release and Debug backups differ; both legacy copies were retained");}
    }
    static String compatibleLegacy(String first, String second) throws IOException {
        if (first != null && second != null && !first.equals(second))
            throw new LegacyConflict();
        return first == null ? second : first;
    }
}
