# Limit generation to a managed chain namespace

`libjufw-c` will own dedicated firewall chains and the jump rules it installs
into built-in chains. It will not flush or replace unrelated host rules because
doing so would make ordinary host firewall administration conflict with
Junos-style configuration management.

## Considered Options

- Let the library replace the complete iptables `filter` table.
- Mix managed terms directly into built-in chains.
- Keep managed rules in dedicated chains referenced by managed jump rules.

## Consequences

Generation and readback must distinguish managed rules from unmanaged rules.
Configurations that collide with existing unmanaged chains or require mutation
outside the managed namespace must fail explicitly.
