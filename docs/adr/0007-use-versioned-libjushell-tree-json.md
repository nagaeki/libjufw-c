# Use versioned libjushell tree JSON

Configuration input will use the JSON shape emitted by `libjushell-c`:
objects and maps become JSON objects, while ordered collections such as
filters, terms, interfaces, and units become arrays whose items contain a
`name` identity leaf. The tree is wrapped in a document with
`format_version: 1` so JSON schema changes are versioned independently from
the C ABI.

## Considered Options

- Treat a bare Junos tree as the complete input document.
- Use object keys to represent ordered filter terms.
- Use the `libjushell-c` tree shape inside a versioned document envelope.

## Consequences

The Consumer can pass the canonical tree JSON directly into the envelope
without reordering terms. Every new JSON schema version requires an explicit
reader and migration or rejection policy.

The envelope may contain translation metadata separately from the
Junos-style tree. Version 1 uses an optional `metadata.insert-position`, with
position 1 as the default.
