# Initial public C API

Issue 1 establishes the first stable in-process boundary. A Consumer includes
`<jufw/jufw.h>`, initializes request descriptors with
`JUFW_PLAN_REQUEST_INIT`, fills the configuration JSON, Observed Firewall
Snapshot, and Firewall Backend fields, then calls
`jufw_plan_configuration()`.

The call returns a `jufw_plan_result`. On success, `plan` points to an opaque
`jufw_plan`; on failure, `error` points to an opaque `jufw_error`. The Consumer
must call `jufw_plan_result_dispose()` when finished. Input pointers only need
to remain valid for the duration of `jufw_plan_configuration()`.

`<jufw/jufw.h>` is the umbrella header. Public modules are implemented inside
their own headers and can also be compiled header-only. Define
`JUFW_RESULT_IMPLEMENTATION` before `<jufw/result.h>` for the result module,
and define both `JUFW_RESULT_IMPLEMENTATION` and `JUFW_PLAN_IMPLEMENTATION`
before `<jufw/plan.h>` for the planning module. Define implementation macros
in exactly one translation unit. The compiled library does this through
`src/jufw_impl.c`.

Module implementations communicate only through public APIs declared by the
owning module. They must not call private helpers from another module, inspect
its private structures, or free its opaque objects directly. This boundary
still applies when every module is compiled through the aggregate
`JUFW_IMPLEMENTATION` translation unit.

`jufw_plan_render_json()` and `jufw_error_render_json()` return
library-allocated, NUL-terminated JSON strings. Release them with
`jufw_string_dispose()`.

## Supported request in issue 1

The configuration contains one `accept` Term and one Filter Attachment. The
Term may omit `from` to match all traffic, select `tcp` or `udp`, and may add
one `destination-port`. The Observed Firewall Snapshot is a canonical empty
filter table:

```text
*filter
:INPUT ACCEPT [0:0]
:FORWARD ACCEPT [0:0]
:OUTPUT ACCEPT [0:0]
COMMIT
```

The Firewall Backend name is `iptables`, the flavor is `legacy` or `nft`, and
the version is a nonempty string.

## Firewall Plan JSON

The initial plan schema is:

```json
{
    "format_version": 1,
    "backend": {
        "name": "iptables",
        "flavor": "legacy",
        "version": "1.8.9"
    },
    "change": true,
    "insert_position": 1,
    "diagnostics": [],
    "commands": [
        {
            "executable": "iptables-restore",
            "arguments": ["--noflush"],
            "stdin": "*filter\n..."
        }
    ]
}
```

`stdin` contains the generated restore document. It is data for the Execution
Service to pass directly to the executable; the library never invokes it and
does not emit a shell command string.

## Error JSON

Errors render with a versioned envelope and stable machine-readable code:

```json
{
    "format_version": 1,
    "error": {
        "code": "invalid_json",
        "status": 2,
        "message": "configuration is not exactly one valid JSON value",
        "location": "configuration"
    }
}
```

The numeric `status` matches the public `jufw_status` value. `location` may be
JSON `null` when no more specific location is available.
