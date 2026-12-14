# Map ingress filters to managed chains

Version 1 will support one ingress filter attached to one logical interface.
The filter will translate into a Managed Chain named `JUFW-<filter-name>` and
be referenced from both the iptables `INPUT` and `FORWARD` chains, because an
ingress filter sees packets addressed to the host as well as transit traffic.
Names that cannot produce a valid chain of at most 28 characters will be
rejected rather than truncated or hashed.

## Considered Options

- Attach generated rules directly to one built-in chain.
- Use only `INPUT` because the filter is described as input.
- Use a dedicated managed chain referenced from both ingress packet paths.

## Consequences

Chain naming is deterministic and readable, but filter names are constrained
to 23 characters after the five-character `JUFW-` prefix. Egress and
interface-independent filtering require later profiles.
