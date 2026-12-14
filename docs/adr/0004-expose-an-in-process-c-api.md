# Expose an in-process C API

Consumers will include `libjufw-c` public headers and invoke its functions in
the same process rather than communicating with a library-owned network
service, daemon, sidecar, or command-line process. In-process integration lets
the Execution Service own its existing authentication, transport, host access,
and recovery model without introducing a second protocol or service lifecycle.

## Considered Options

- Expose the library only through a network API.
- Run the library as a daemon or sidecar process.
- Invoke the library through a subprocess command line.
- Expose public C headers and an in-process function API.

## Consequences

The public C headers and ABI are part of the integration contract. The library
does not own sockets, HTTP, authentication, transport, command execution, or
process supervision. Any network interface provided by an Execution Service is
outside this repository.
