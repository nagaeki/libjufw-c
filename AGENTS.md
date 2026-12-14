## Agent skills

### Issue tracker

Issues and specs live in GitHub Issues for `nagaeki/libjufw-c`. See `docs/agents/issue-tracker.md`.

### Triage labels

The five canonical triage roles use the same-name GitHub labels. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context domain documentation uses a root `GLOSSARY.md` and `docs/adr/`. See `docs/agents/domain.md`.

### Module layout

Each module is one public header under `include/jufw/`. Put its declarations
first, followed by an implementation block guarded by its own
`JUFW_<MODULE>_IMPLEMENTATION` macro or the aggregate `JUFW_IMPLEMENTATION`
macro. Do not create conventional module `.c`/`.h` pairs or separate private
implementation files.

The compiled library uses one aggregate translation unit,
`src/jufw_impl.c`, which defines `JUFW_IMPLEMENTATION` and includes the umbrella
header. `<jufw/jufw.h>` includes the component headers. Declaration-only
inclusion must remain strict C99 and must not expose `json-c`.

Modules must communicate only through public APIs declared by the owning
module. Do not call another module's private or static implementation helpers,
inspect or modify its private structures, or free its opaque objects directly.
Private helpers belong to one module and remain invisible across module
boundaries, even when the aggregate translation unit makes them visible to the
compiler.
