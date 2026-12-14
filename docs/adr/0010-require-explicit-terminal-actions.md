# Require explicit terminal actions

Every Version 1 Term will contain exactly one explicit accept, discard, or
reject action represented by a true boolean inside the `then` object. Junos can
interpret a matching term with no action as accept, but that implicit behavior
creates a dangerous failure mode when configuration is malformed or
incompletely generated.

## Considered Options

- Accept omitted actions with Junos's implicit accept behavior.
- Warn when an action is omitted but generate the plan.
- Reject terms without exactly one explicit supported action.

## Consequences

Version 1 deliberately declines a valid but implicit Junos behavior. The
Filter-End Discard remains implicit after all terms because it is part of the
supported filter semantics rather than a missing term action.
