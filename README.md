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

Issue 1 is implemented as the first public tracer bullet. A Consumer can pass
one accept-only ingress filter, an empty filter-table snapshot, and an iptables
backend descriptor through the C API. The resulting opaque Firewall Plan
contains one structured `iptables-restore --noflush` descriptor whose standard
input creates the managed chain, installs the `INPUT` and `FORWARD` jumps,
accepts the configured traffic, and ends with the Filter-End Discard.

The broader Version 1 behavior described in `SPEC.md` remains future work.

The library follows the `libjushell-c` module layout: each module is one
public header with declarations followed by guarded implementation. The normal
compiled library uses one aggregate implementation translation unit, while
Consumers may also compile selected module implementations directly.

## Documentation

- [`SPEC.md`](SPEC.md) defines the Version 1 design and implementation
  expectations.
- [`docs/public-api.md`](docs/public-api.md) documents the initial C API,
  ownership rules, and JSON schemas.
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

The private implementation dependency is `json-c`. Public headers do not
include it or expose its types unless a module implementation macro is enabled.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix /desired/prefix
```

The build produces both shared and static libraries by default. Installed
CMake package metadata supports:

```cmake
find_package(jufw 1 CONFIG REQUIRED)
target_link_libraries(your_consumer PRIVATE jufw::jufw)
```

The installed `jufw.pc` describes the shared library and lists `json-c` only in
`Requires.private`, so the implementation dependency is not a public header or
dynamic-link requirement for Consumers.
