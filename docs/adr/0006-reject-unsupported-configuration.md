# Reject unsupported configuration

The library will accept only constructs defined by the current Basic Filter
Profile. Unknown fields, malformed values, unsupported Junos families, and
unsupported actions will fail with a precise configuration location instead of
being ignored.

## Considered Options

- Ignore unsupported configuration and generate a partial Firewall Plan.
- Convert unsupported configuration into warnings.
- Reject the complete configuration unless every construct is supported.

## Consequences

Adding a Junos feature requires an explicit schema and translation decision.
Inputs that work remain deterministic and cannot silently produce weaker
firewall behavior.
