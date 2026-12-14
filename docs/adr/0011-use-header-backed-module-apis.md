# Use header-backed module APIs

Each public module will be one header under `<jufw/...>`. The header contains
the module declarations followed by an implementation block guarded by a
module macro such as `JUFW_PLAN_IMPLEMENTATION`, or by the aggregate
`JUFW_IMPLEMENTATION` macro. The normal shared and static libraries compile one
aggregate translation unit, `src/jufw_impl.c`, rather than one `.c` file per
module.

`<jufw/jufw.h>` is the umbrella header. Declaration-only inclusion remains
strict C99 and does not expose `json-c`. Header-only Consumers can compile
selected module implementations with their dependency closure, or the complete
aggregate implementation.

## Considered Options

- Use conventional public `.h` files with separate module `.c` files.
- Put everything in a single header with no component boundaries.
- Keep each module's declarations and guarded implementation in one component
  header, with one aggregate translation unit for compiled distribution.

## Consequences

Module boundaries follow `libjushell-c`, making integration patterns shared
across the sibling libraries. Moving a module's declarations and
implementation together avoids private cross-module header files.

Modules interact only through APIs declared in the owning module's public
header. They do not call another module's private or static implementation
helpers, inspect private structure fields, or release opaque objects directly.
This rule applies even though the aggregate translation unit can make private
declarations visible to the compiler.

The implementation macro may be defined in only one translation unit.
Selected-module header-only use requires defining the implementation macros
for its dependencies. This supersedes ADR-0005's deferment of header-only
implementation modes while preserving its opaque C ABI and JSON boundaries.
