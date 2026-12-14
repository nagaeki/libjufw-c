# libjufw-c

`libjufw-c` is a reusable C99 library for translating a Junos-style firewall
configuration into structured Linux firewall effects and for reporting observed
iptables rules as JSON.

The intended integration is in-process: a Consumer includes the public headers,
calls the library API, supplies an Observed Firewall Snapshot captured with
`iptables-save -t filter`, and receives a Firewall Plan or readback result. The
library never authenticates, contacts a host, runs a command, or persists commit
history.

```text
Junos-style Configuration JSON ─┐
                                ├─> libjufw-c ─> Firewall Plan
Observed Firewall Snapshot ─────┘

Firewall Plan ─> Execution Service ─> iptables-restore --noflush
```

## Project status

This repository currently contains the Version 1 design and architectural
decisions. No implementation is present yet.

The Version 1 baseline covers one IPv4 stateless ingress filter, common
`iptables-legacy` and `iptables-nft` syntax, safe convergence inside a reserved
`JUFW-*` chain namespace, and JSON interfaces that do not expose `json-c` in
the public ABI.

## Documentation

- [`SPEC.md`](SPEC.md) defines the Version 1 design and implementation
  expectations.
- [`GLOSSARY.md`](GLOSSARY.md) defines the project's domain vocabulary.
- [`docs/adr/`](docs/adr/) records decisions that are costly to reverse or
  surprising without their context.

## Deliberate boundaries

- The shell and Execution Service are Consumers; this library is not a daemon
  or network service.
- The Execution Service owns authentication, transport, host access, command
  execution, stale-snapshot policy, and recovery from ambiguous execution.
- Rules outside the Managed Namespace are not modified.
- Full Junos compatibility, IPv6, zones, stateful policy, NAT, routing, and
  native nftables are outside Version 1.

## Building

Build, installation, and test instructions will be added with the first source
implementation.
