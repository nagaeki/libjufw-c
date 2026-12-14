# Return structured firewall effects

`libjufw-c` will return a Firewall Plan made of structured command descriptors
rather than a free-form shell command string. For iptables, the initial plan
will use one `iptables-restore` command descriptor with the generated
configuration as standard input, because independently constructed shell
arguments invite quoting errors and per-rule invocations increase the chance of
partial changes.

## Considered Options

- Return a single shell command line that the Execution Service passes to a
  shell.
- Return one argument vector per `iptables` mutation.
- Return structured command descriptors and keep renderable shell text
  separate.

## Consequences

Every Firewall Backend must describe executable arguments and input payloads
without relying on shell interpolation. Human-readable rendering can be added
for diagnostics, but the Execution Service must execute the structured form.
