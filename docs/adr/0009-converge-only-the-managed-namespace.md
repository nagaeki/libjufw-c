# Converge only the managed namespace

The iptables Firewall Plan will use `iptables-restore --noflush` to rebuild
declared `JUFW-*` chains, repair their jump rules, remove stale managed chains,
and leave all unrelated rules in place. `--noflush` is important because
rebuilding the complete filter table from an Observed Firewall Snapshot could
overwrite concurrent changes outside the Managed Namespace.

## Considered Options

- Rebuild the complete filter table from the snapshot.
- Flush every `JUFW-*` chain and reinstall all managed rules.
- Declare desired managed chains and apply explicit managed-only operations
  with `--noflush`.

## Consequences

The plan needs deterministic ordering for jump removal, chain rebuilding,
stale-chain deletion, and jump installation. If an unmanaged chain references a
`JUFW-*` chain outside the recognized managed jumps, generation fails with an
ownership-conflict diagnostic because the library cannot safely modify or
delete the unmanaged reference.
