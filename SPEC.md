# libjufw-c — Version 1 design specification

## Status

- Design status: Version 1 baseline defined; issue 1 implementation started
- Primary language: C99
- Primary production platform: Linux
- Deliverable: reusable, in-process C library
- Initial backend: common iptables behavior shared by `iptables-legacy` and
  `iptables-nft`
- JSON implementation dependency: private
- Public ABI version: 1

This document records the settled Version 1 behavior. Exact C function
signatures, internal component boundaries, output JSON field names that are not
specified below, and the readback report schema remain implementation
decisions. They must not contradict the boundaries and invariants in this
document.

## Summary

`libjufw-c` accepts:

1. a versioned Junos-style Configuration represented as UTF-8 JSON;
2. a backend descriptor identifying the iptables flavor and version;
3. an Observed Firewall Snapshot captured from the filter table.

It produces:

- a Firewall Plan describing the structured effects required to converge the
  Managed Namespace; or
- a JSON-compatible report describing observed rules.

The Consumer executes the plan. `libjufw-c` performs no authentication,
transport, host access, command execution, or transaction recovery.

## Goals

- Provide a small, embeddable C ABI that does not expose `json-c`.
- Translate a deliberately narrow Junos-style configuration with explicit
  failure for unsupported constructs.
- Preserve ordered term semantics and the filter's implicit final discard.
- Produce deterministic, idempotent plans from desired and observed state.
- Modify only the Managed Namespace.
- Reject snapshots or configurations whose ownership cannot be determined.
- Support the iptables behavior common to the legacy and nft compatibility
  frontends for the Basic Filter Profile.
- Keep translation independently testable from privileged execution.
- Preserve an extension path toward native nftables and richer Junos features.

## Non-goals

- A network API, daemon, sidecar, or remote execution protocol.
- Authentication, authorization, transport, privilege management, or host
  discovery.
- Invoking `iptables`, `iptables-save`, or `iptables-restore`.
- Durable Candidate, Revision History, Commit, Rollback, or recovery state.
- Complete or verbatim Junos configuration, XML, RPC, CLI, or output
  compatibility.
- IPv6, zones, stateful security policies, NAT, routing, traffic shaping,
  policing, queues, or interface-independent filtering.
- Native nftables translation in Version 1.
- Multiple source prefixes, destination prefixes, ports, or protocols in one
  term.
- A required command-line executable.
- State migrations between incompatible JSON formats.
- Licensing and public release decisions.

## System Boundary

### Consumer

A Consumer embeds the library in-process by including its public headers,
linking its shared or static library, and calling its functions.

### Execution Service

The Execution Service is a deployed Consumer. It owns:

- receiving and authenticating requests;
- connecting to the Linux host;
- running `iptables-save -t filter`;
- passing the snapshot and configuration to the library;
- deciding whether a snapshot is sufficiently fresh;
- serializing competing writers;
- executing the Firewall Plan;
- interpreting command failure or ambiguous outcomes;
- recovery and retry policy.

### Firewall Backend

The Firewall Backend is the Linux firewall subsystem being modeled. Version 1
models the iptables filter table through the command syntax shared by
`iptables-legacy` and `iptables-nft`.

The Consumer supplies the concrete flavor and version. The library may use
that information for validation and diagnostics, but does not discover it.

## Data Flow

### Planning

```text
Junos-style Configuration JSON
Observed Firewall Snapshot
Backend descriptor
        |
        v
configuration validation
snapshot parsing and ownership analysis
desired and observed comparison
        |
        v
opaque Firewall Plan
        |
        v
structured iptables command descriptor
```

### Readback

```text
Observed Firewall Snapshot
        |
        v
snapshot parsing
        |
        v
opaque readback report ─> JSON renderer
```

Planning and readback share one snapshot parser. The library does not maintain
a second source of live host state.

## JSON Document Envelope

Configuration input is a versioned object:

```json
{
    "format_version": 1,
    "metadata": {
        "insert-position": 1
    },
    "configuration": {}
}
```

Rules:

- `format_version` is required and must be the JSON integer `1`.
- `metadata` is optional.
- `metadata.insert-position`, when present, is a positive JSON integer.
- Omitting `metadata` or `metadata.insert-position` defaults the Insert
  Position to `1`.
- Unknown metadata fields are rejected.
- `configuration` is required and contains the Junos-style tree.
- JSON schema versioning is independent from the C ABI version.

The Junos-style tree follows the JSON shape produced by `libjushell-c`:

- objects and maps are JSON objects;
- ordered collections are JSON arrays;
- ordered collection items carry a nonempty string identity leaf named
  `"name"`;
- scalar leaves are JSON strings, integers, or booleans according to their
  schema.

## Version 1 Configuration

`configuration` is either:

- empty, which requests removal of all managed chains and managed jumps; or
- exactly one complete ingress filter definition and attachment.

A complete configuration contains:

- exactly one `firewall.family.inet.filter` item;
- exactly one `interfaces.interface` item;
- exactly one interface `unit` item;
- exactly one `family.inet.filter.input` attachment;
- a filter reference that names the defined filter;
- at least one term in the filter.

Unattached filters, unknown filter references, multiple filters, multiple
attachments, and partial configurations are rejected.

### Example

This is the normative Version 1 shape:

```json
{
    "format_version": 1,
    "metadata": {
        "insert-position": 1
    },
    "configuration": {
        "firewall": {
            "family": {
                "inet": {
                    "filter": [
                        {
                            "name": "edge-in",
                            "term": [
                                {
                                    "name": "allow-ssh",
                                    "from": {
                                        "protocol": "tcp",
                                        "destination-port": 22
                                    },
                                    "then": {
                                        "accept": true
                                    }
                                },
                                {
                                    "name": "reject-other-traffic",
                                    "then": {
                                        "reject": true
                                    }
                                }
                            ]
                        }
                    ]
                }
            }
        },
        "interfaces": {
            "interface": [
                {
                    "name": "eth0",
                    "unit": [
                        {
                            "name": "0",
                            "family": {
                                "inet": {
                                    "filter": {
                                        "input": "edge-in"
                                    }
                                }
                            }
                        }
                    ]
                }
            ]
        }
    }
}
```

### Names

- Filter and term names must be nonempty strings.
- Term names must be unique within a filter.
- A filter name must contain only characters accepted for an iptables chain
  name.
- A filter name must be at most 23 characters so `JUFW-<filter-name>` fits the
  iptables chain-name limit of 28 characters.
- Version 1 requires interface unit name `"0"` and uses the interface `name`
  directly as the Linux ingress interface name. Logical-unit translation is
  deferred.

### Terms and Ordering

- Terms are evaluated in array order.
- The first matching term takes its Terminal Action.
- Term order is significant and must survive parsing, comparison, and
  rendering unchanged.
- Every term contains exactly one of:

```json
"then": {"accept": true}
"then": {"discard": true}
"then": {"reject": true}
```

- Missing `then`, an empty `then`, a false action, multiple actions, string
  actions, arrays, and unknown actions are rejected.
- `next term`, `count`, `log`, `syslog`, and other nonterminal actions are
  unsupported in Version 1.
- After all terms, the Managed Chain contains one unconditional `DROP` rule as
  the Filter-End Discard.

Although Junos can interpret a matching term without an action as accept, the
Basic Filter Profile rejects that implicit behavior to prevent a malformed
configuration from accidentally permitting traffic.

### Match Conditions

`from` is optional. Omitting it means the term matches every packet.

When present, `from` may contain at most one of each:

- `source-address`: one IPv4 address or CIDR prefix;
- `destination-address`: one IPv4 address or CIDR prefix;
- `protocol`: `"tcp"` or `"udp"`;
- `source-port`: one integer from 1 through 65535;
- `destination-port`: one integer from 1 through 65535.

Validation rules:

- An empty `from` object is rejected.
- Unknown fields are rejected.
- A bare IPv4 address is treated as a `/32`.
- IPv4 prefixes with host bits set are normalized to their network address.
- Hostnames, IPv6, arrays, negation, port ranges, service names, numeric
  protocols, TCP flags, ICMP conditions, and connection state are rejected.
- `source-port` or `destination-port` requires `protocol`.
- Omitting `protocol` means any IP protocol.
- Source and destination addresses may be combined with any supported
  protocol or omitted independently.

Multiple values per match field are a future extension. Any future expansion
must define rule multiplication and limits explicitly.

## iptables Mapping

### Managed Namespace

The library owns:

- chains whose names begin with `JUFW-`;
- the exact ingress jump rules it creates in the built-in `INPUT` and
  `FORWARD` chains.

The filter `edge-in` maps to the Managed Chain `JUFW-edge-in`.

The filter is attached to traffic entering the configured interface. Because
Linux separates host-destined traffic from transit traffic, one ingress jump is
installed into each of `INPUT` and `FORWARD`.

### Action Mapping

- `accept` maps to `ACCEPT`.
- `discard` maps to `DROP`.
- `reject` maps to the default iptables `REJECT` target.
- Filter-End Discard maps to `DROP`.

Exact reject-message parity with Junos and `REJECT --reject-with` variants are
deferred.

### Insert Position

The Insert Position controls the managed jump's position independently in
`INPUT` and `FORWARD`:

- position `1` is the first rule;
- the same metadata value applies to both chains;
- positions count the unmanaged rules remaining after existing managed jumps
  are removed;
- if the requested position is greater than the remaining rule count plus one
  in either chain, generation fails;
- a value is never clamped;
- the Firewall Plan reports the resolved position.

The default puts managed ingress policy before existing host rules for the
selected interface. Appending it later could let existing rules bypass the
Junos-style filter.

### Convergence

The iptables plan uses one structured `iptables-restore` command descriptor
with:

- executable arguments that include `--noflush`;
- the generated restore document as standard input;
- no shell interpolation.

The plan:

1. analyzes all managed chains and jumps in the snapshot;
2. removes recognized stale managed jumps;
3. declares and rebuilds desired `JUFW-*` chains;
4. removes stale unreferenced managed chains;
5. inserts each desired managed jump at the requested position;
6. leaves unrelated chains, built-in policies, and rules present.

`--noflush` is required because replacing the complete filter table from a
snapshot could overwrite unrelated concurrent changes.

If no managed changes are needed, the plan is a successful no-change result
with no executable command.

### Ownership Conflicts

A reference from an unmanaged chain or unexpected rule to a `JUFW-*` chain is
an ownership conflict. The library rejects the complete plan and reports the
source chain, destination managed chain, and available rule location.

It does not:

- delete the unmanaged reference;
- retain the supposedly stale managed chain;
- silently ignore the conflict;
- generate a partial plan.

A separate concurrent writer changing the Managed Namespace after the
snapshot is the Execution Service's responsibility to serialize or reject.

## Observed Firewall Snapshot

Version 1 accepts only a complete filter-table capture equivalent to:

```sh
iptables-save -t filter
```

The snapshot is supplied as caller-owned bytes. The library does not run the
command.

Requirements:

- exactly one `filter` table;
- syntactically valid iptables save data;
- no unsupported additional tables;
- deterministic rejection or preservation behavior for rules the parser does
  not understand;
- enough parsing to identify every chain and every jump to a `JUFW-*` chain.

Unmanaged rules must never be silently omitted from convergence analysis or
misclassified as managed.

Stale snapshots, concurrent writers, retries after ambiguous execution, and
locking across capture and execution belong to the Execution Service.

## Firewall Plan

A Firewall Plan is an opaque, library-owned object. It:

- records the backend flavor and version used for generation;
- differentiates no-change from applicable change;
- exposes the resolved Insert Position;
- exposes zero or more diagnostics;
- exposes an ordered command descriptor list;
- renders to versioned JSON without exposing `json-c`.

Version 1 iptables plans contain at most one command descriptor whose standard
input is the complete restore payload.

The exact plan JSON field schema is an implementation decision, but it must
preserve those semantics and remain versioned.

## Readback

The library parses an Observed Firewall Snapshot and can produce an opaque
readback report with a versioned JSON renderer.

The final report schema is deferred. It must not silently drop unmanaged rules,
conflate a Term with a backend rule, or claim full Junos fidelity. A
Juniper-style representation for the supported subset and a clearly separated
opaque or backend-specific representation for unsupported rules are preferred.

## Public C API

### Packaging

- C99 declarations and implementation.
- Public umbrella header under `<jufw/...>`.
- One header per public module, containing declarations followed by guarded
  implementation under `JUFW_<MODULE>_IMPLEMENTATION` or aggregate
  `JUFW_IMPLEMENTATION`.
- No conventional module `.c`/`.h` pairs or separate private implementation
  files.
- One aggregate implementation translation unit for the normal compiled
  library.
- Shared library with ABI major version 1.
- Optional static archive.
- CMake and pkg-config package metadata.
- Header-only Consumers may compile selected module implementations with their
  explicit dependency closure, or compile the aggregate implementation.
- Module implementations may depend only on APIs declared in the owning
  module's public header. Cross-module calls must not use private or static
  implementation helpers, inspect private structure layout, or release opaque
  objects without the owning module's public release API.
- Exact component headers and function names are implementation decisions.

### ABI

- `json-c` must not appear in installed declaration headers or public types.
- `json-c` must not appear as a public link requirement.
- Public handles such as plans and reports are opaque.
- Public descriptors are versioned by ABI and structure size where applicable.
- Enum values crossing the ABI are explicitly assigned and append-only.
- Library-owned memory is released through matching public functions.
- No process-global state or output streams are required.

### JSON Boundaries

- Configuration input is a byte pointer plus explicit length.
- Snapshot input is a byte pointer plus explicit length.
- The library validates UTF-8 JSON and rejects trailing content.
- Allocated JSON renderings are library-owned and released through the API.
- Input buffers need remain valid only for the duration of the call unless a
  public ownership rule explicitly states otherwise.

### Results

Fallible operations return structured results containing at least:

- a stable status code;
- a human-readable message;
- a JSON or configuration location when available;
- zero or more warnings where a warning cannot weaken an applied plan;
- an opaque result object when operation-specific data is available.

Unsupported or ambiguous configuration is an error, not a warning.

## Backend Compatibility

Version 1 supports only the iptables behavior common to the legacy and nft
compatibility frontends for the Basic Filter Profile.

The backend descriptor identifies:

- backend name: iptables;
- flavor: legacy or nft;
- version string.

Behavior that differs between flavors must be rejected or handled through a
future explicit adapter. The library does not claim support for optional
Xtables extensions outside the Version 1 profile.

Primary integration environments are Debian and Ubuntu. Tests should exercise
both flavors where available.

## Error Handling

- Invalid JSON is rejected before planning.
- Unknown or unsupported configuration fails with a precise location.
- Invalid IPv4 values and port dependencies fail before command generation.
- Snapshot ambiguity that affects ownership fails planning.
- Ownership conflicts fail planning.
- Out-of-range Insert Positions fail planning.
- Allocation and internal failures return stable internal-error statuses.
- The library never executes a command to verify a generated plan.

## Testing Expectations

### Configuration

- Parse the complete example and every optional match field.
- Reject unknown fields, wrong types, duplicate names, missing actions,
  multiple actions, invalid ports, and unsupported family or actions.
- Verify ordered terms survive JSON round trips.
- Verify the 23-character filter-name boundary.
- Verify empty configuration produces a managed-namespace cleanup plan.

### Snapshot and Ownership

- Parse canonical snapshots from `iptables-save -t filter`.
- Preserve unmanaged chains and rules.
- Detect stale managed chains and managed jumps.
- Reject unexpected references to managed chains.
- Reject malformed snapshots and snapshots containing unrelated tables.

### Planning

- Verify accept, discard, reject, and Filter-End Discard mapping.
- Verify no-change planning.
- Verify Insert Position at the top, middle, invalid boundary, and differing
  chain lengths.
- Verify one `--noflush` restore descriptor and no shell command string.
- Verify stale managed cleanup and repeated convergence are idempotent.

### Integration

- Run `iptables-restore --test --noflush` against generated payloads where
  available.
- Test equivalent basic rules under `iptables-legacy` and `iptables-nft`.
- Verify fixtures remain kernel-independent for normal unit tests.

### ABI and Packaging

- Compile every public header independently as C99.
- Compile module implementation guards and the aggregate header-only path.
- Check that module interactions use only APIs declared by the owning module.
- Confirm declaration-only headers do not expose or include `json-c`.
- Link through CMake and pkg-config.
- Test shared and optional static consumers.
- Reject unsupported ABI and descriptor versions.

## Deferred Implementation Decisions

The following may be resolved during implementation without changing the
settled architecture:

- exact public component headers and function signatures;
- exact plan and readback JSON field schemas;
- internal parser and intermediate representation structure;
- diagnostic codes and message text;
- maximum JSON, snapshot, rule, and generated-output sizes;
- preservation format for unmanaged rules in readback;
- exact `REJECT --reject-with` behavior;
- handling of interface units other than `"0"`;
- build and package test harness details;
- whether a thin diagnostic CLI is useful after the library API stabilizes;
- native nftables and broader Junos profiles;
- licensing and distribution.
