# Keep firewall planning outside execution

`libjufw-c` will translate Junos-style Configuration and produce the effects
needed to converge firewall rules, but it will not authenticate requests,
connect to hosts, or execute commands. An Execution Service owns those
responsibilities because separating privilege and system mutation from
translation keeps the C library deterministic, testable, and usable without
network or daemon dependencies.

## Considered Options

- Let the library invoke a local firewall backend directly.
- Embed authentication, transport, and execution in the library.
- Keep translation and planning in the library and execution in an external
  service.

## Consequences

The Execution Service must supply an Observed Firewall Snapshot and carry out
the generated effects. The library cannot determine an ambiguous execution
outcome or perform recovery by itself.
