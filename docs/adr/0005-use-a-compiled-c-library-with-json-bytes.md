# Use a compiled C library with JSON byte boundaries

Version 1 will expose C99 declaration headers and shared or static library
targets, and Consumers will pass UTF-8 JSON byte buffers into the library.
Plans and readback results will be opaque library-owned objects with separate
JSON renderers, keeping `json-c` and other implementation types out of the
public ABI.

## Considered Options

- Require Consumers to link `json-c` and manipulate its public types.
- Make every implementation available only as a header included in Consumer
  code.
- Expose an opaque C API with JSON bytes at the format boundary.

## Consequences

JSON parsing and ownership stay inside the library, while Consumers still use
the library in-process.

The later module-layout decision in ADR-0011 supersedes the header-only
deferment while retaining opaque library-owned JSON boundaries.
