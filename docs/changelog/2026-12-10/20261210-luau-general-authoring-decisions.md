# Luau general authoring decisions — 2026-12-10

## Summary

Recorded the user's answers as the general Luau authoring direction in
`docs/specs/mods/luau-scripting.md`. Luau should compose reviewed atomic engine
capabilities for new experiences as well as existing modes. The decision covers
the starter world, shared scripts targeting object groups, stable project object
references, readable external project files, live Lua edits without C++ builds,
asset history, three persistence scopes, event-backed generated project specs,
and a one-second edit-to-visible target. Account security and script context
packaging remain open decisions.

Explained the recommended networking model in the spec: server scripts request
authoritative changes through owning engine APIs; accepted state is replicated
through existing networking; client scripts control only local presentation;
server-to-client presentation requests use explicit replicated events. A server
does not execute code inside client VMs.

## Decision record

- Problem and evidence: the user clarified the intended creator workflow and
  asked how server/client scripts should relate. Existing Luau and code-editor
  specs already require capability registration and authority separation, while
  implementation evidence shows only a scratchpad runtime and project script
  storage. The new requirements and unresolved choices are in context
  `ctx-92ce7638086f`, linked to issue `issue-5534074d9309`.
- Options considered: treat Lua as a per-mode feature, or as a general language
  that composes shared engine operations. Per-mode bindings would duplicate
  behavior and leave new modes dependent on bespoke C++; the general composition
  model matches the user's intent and existing capability-registry direction.
- Chosen: record the general composition target and propose isolated server and
  client contexts sharing one project revision, with explicit capability
  boundaries. Keep account cryptography, project object ID format, and
  one-file-versus-paired-file organization open for owner review.
- Falsifiable check: a future prototype must load one project revision, run a
  server rule that causes a replicated gameplay change, run a client-only fog
  rule visible only to that client, reject client writes to shared state, and
  expose behavior-specific journal events. A valid external Lua save must
  activate without a C++ rebuild; edit-to-reload and reload-to-effect latency
  are measured separately against the one-second target.

## Validation and evidence

- Updated `docs/specs/mods/luau-scripting.md` with the dated decision and
  explicit open decisions.
- Linked context `ctx-92ce7638086f` to `issue-5534074d9309`; appended the
  evidence and recommendation to the issue discussion.
- No source or config changed. No build, test run, or gameplay proof was
  performed. The one-second goal is not yet measured.
- Skill review: `docs/skills/spec-behavior-review-v1.md`; result: the spec now
  distinguishes user-approved goals, the proposed networking shape, and open
  design choices. Human/owner review remains required before implementation.
