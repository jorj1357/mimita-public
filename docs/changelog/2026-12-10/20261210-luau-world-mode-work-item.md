# Luau world and mode authoring work item — 2026-12-10

## Summary

Linked user context `ctx-90dee7515d0a` to the existing Creator Studio issue
`issue-5534074d9309`. Added high-priority, unowned task
`creator-studio-luau-world-authoring` for a cold agent to build and prove a
Lua-authored new world plus integration with one existing game mode. The task
acceptance requires a gravity-gun crate loop, server/client authority proof,
fail-loud and last-good behavior, exact journals, and measurement against the
one-second live-edit target. Linked the RPG capability task as a dependency and
cross-linked the RPG issue `issue-f671d8d149fd`.

## Decision record

- Problem/evidence: current source audit recorded in issue
  `issue-f671d8d149fd` (2026-12-08) found the interpreter is a one-shot harness
  with no gameplay capability bindings, persistent lifecycle, event scheduler,
  external file watcher, or live gameplay reload. Project script storage is
  proven, but no gameplay scripting loop is proven. User request is preserved
  in `ctx-90dee7515d0a`; expanded design is in `ctx-92ce7638086f`.
- Options: create a duplicate top-level Luau issue, or add an implementation
  task to the existing Creator Studio program and depend on its current Luau
  and RPG capability work. A duplicate would fragment the existing owner,
  evidence, and proof history.
- Chosen: add the task under the existing Creator Studio issue, leave it
  unowned for discovery, and link the existing Luau P0/editor/state-handoff and
  RPG capability tasks as prerequisites.
- Falsifiable check: the task is discoverable under `issue-5534074d9309`, has
  explicit visible-runtime and journal acceptance, is unowned, and the parent
  issue remains readiness-true. Gameplay completion is not claimed.

## Validation and evidence

- `issue readiness issue-5534074d9309`: ready, score 10/10 before task addition.
- Task is linked to `issue-5534074d9309`, priority high, owner unowned; it has
  dependencies on `creator-studio-luau-p0`, `creator-studio-luau-editor`,
  `creator-studio-live-state-handoff`, and `rpg-luau-live-authoring`.
- Cross-linked `issue-f671d8d149fd`; no duplicate issue created.
- No source or config changed, no build/test/runtime proof performed.
