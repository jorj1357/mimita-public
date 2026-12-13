# Development Quality Gates

Time created: `2026-10-29T17:13:46Z`

Status: TARGET CONTRACT; AGENT QUALITY GATE NOT TRUSTED

## Agent quality gate status (2026-11-07 11:03)

The agent quality gate is **not trusted and is not required** as of
`2026-11-07 11:03` (jorj). Do not use it as a completion, acceptance, or
blocking check. Runtime `events.jsonl` evidence and human review remain the
acceptance path. The gate scripts and historical records may stay in the
repository for future repair, but they do not gate current work.

## Purpose

Define the automated checks MiMITA keeps in `devscripts/` so the project can
find unused code, duplicate logic, forbidden ownership paths, and untested
actor/weapon/network combinations over time.

These checks do not replace runtime scenarios. They narrow the search before a
real executable proves behavior.

## Spec-first rule

For behavior changes:

1. update the relevant specification first
2. update the authoritative function map
3. implement code to match the specification
4. prove it with the runtime scenario matrix
5. record the result in the changelog and, when applicable, the regression
   record

The specification is the desired behavior. Code is wrong when it disagrees until
a human changes the specification.

## Scenario assertion and event-trace contract

The existing dev-loop scenario evaluator is the one owner of scenario
assertions. Extend it in place; do not create a second runner. The JSONL record
schema and event-reference shape are owned by
[`../debug-logging/canonical-jsonl.md`](../debug-logging/canonical-jsonl.md).

Every assertion result MUST have a stable `assertion_id`. New proof-grade
scenario files MUST provide it explicitly. For older files without one, the
runner derives `scenario_id:assertion:<zero-padded-index>` and records that the
ID was generated. Reordering assertions with explicit IDs MUST NOT change their
identity.

The runner MUST support these general predicates:

- `event_sequence`: find an ordered chain of named events in one journal. Its
  `events` array contains `{ "event": "name", "where": {}, "bind": {} }`
  clauses. `bind` maps capture names to event field paths; a later `where`
  value may use `{ "capture": "name" }`.
  order is determined by canonical journal byte offsets, never by the order
  that separate journals happened to be read. Each sequence clause may capture
  a field with `bind` and refer to a prior capture in `where` using
  `{"capture":"name"}`. Missing events, reversed order, missing capture
  fields, or mismatched IDs fail.
- `event_fields_equal`: compare `left` and `right` event selectors, each with
  `event`, `field`, and optional exact `where` object. It passes only when both sides have
  matches and the selected identity values agree; the result records the
  matched record references.
- `event_causal_link`: require a `child` field to equal a selected `parent`
  event's identity field. Both selectors have `event`, `field`, and optional
  exact `where` object. The scenario must name the parent and child event/field paths;
  no causal link may be inferred from event names or wall-clock proximity.
- `event_field_approx_equals`: compare `event`/`field` numeric value to `value`
  using an explicit non-negative absolute `tolerance`; exact equality remains exact when no such
  predicate is requested.

An assertion may use `scope: "run"` or `scope: "experiment"`. Legacy files
default to `run`. For experiment scope, the runner MUST snapshot the canonical
journal cursors after the `setup` section has completed and before the first
experiment step. Only records whose journal reference begins at or after that
cursor may satisfy the assertion. Setup records remain in the journal for
diagnosis but cannot satisfy an experiment-scoped assertion. Where asynchronous
work may outlive setup, the assertion MUST also correlate the experimental
request/operation identity; a time delay is not a substitute for identity.

Every `scenario.assert` record MUST persist its stable ID, index, predicate
type, scope, expected value, actual value, tolerance (null for exact
predicates), pass/fail result, and references to the exact matched journal
records. A failure MUST identify the first missing, out-of-order, or mismatched
predicate and retain the relevant record references. The terminal
`scenario.finished` record MUST list the assertion count and first failed
assertion ID. A scenario cannot pass when assertions were not evaluated or when
any required assertion failed.

### Evaluator acceptance

Paired positive and negative fixtures MUST prove that:

1. an ordered chain passes with allowed intervening events, while missing or
   reordered events fail;
2. equal captured request/entity IDs pass, while mismatched IDs fail;
3. a declared causal parent link passes only for the matching parent identity;
4. a setup-only event cannot satisfy an experiment-scoped assertion;
5. numeric values at the tolerance boundary pass and values outside it fail;
6. every result persists expected, actual, tolerance, stable assertion ID, and
   exact matched event references;
7. scenario result records retain their stable assertion identity and matched
   source-record references.

These fixtures validate evaluator behavior only. Gameplay still requires a
pinned executable run and owner-produced journal evidence.

## Decision log

- 2026-12-13 — Extend the existing dev-loop scenario evaluator with ordered
  event traces, explicit cross-record identity joins, causal-link assertions,
  stable assertion IDs, journal record references, decimal-safe tolerance, and
  setup/experiment cursor scoping. Keep per-executable JSONL as the source of
  events and use byte offsets for order within a journal. Chosen because those
  are the existing authoritative event records and cursors; a second runner or
  timestamp-based ordering would create duplicate evidence owners and
  ambiguous ordering. Context: `issue-3100aa7b5807`. Falsifiable check: the
  focused scenario contract suite must pass paired valid and mutation-invalid
  cases for order, identity, causality, setup exclusion, tolerance, and record
  references. Multi-scenario suite execution remains a separate unimplemented
  capability and is not claimed here.

## Required repository tooling

All tooling lives under `devscripts/` and is versioned with the code.

### `devscripts/quality/lint.py`

Orchestrates the quality checks.

Modes:

- `--changed`: checks only files changed against a base revision
- `--all`: reports the whole tree
- `--gate`: fails on configured blocking findings
- `--baseline`: writes/compares the accepted baseline

Initially `--all` and `--gate` are report-only for the existing tree.

### `devscripts/quality/check_damage_authority.py`

Fails when combat damage bypasses `applyActorDamage`.

Forbidden outside the allowlist:

```text
npc.health -=
npc.health =
player.health -=
player.health =
knockbackImpulse +=
```

Allowlist:

- `src/network/server-damage.cpp`
- actor spawn/reset/death lifecycle
- tests
- explicitly documented gamemode scripted damage during migration

### `devscripts/quality/check_contact_ownership.py`

Detects new parallel contact/damage paths:

- duplicate melee/hitscan/projectile damage formulas
- weapon-ID branches in shared contact code
- new direct packet handlers for existing contact behavior
- a second damage application owner

This is a source-pattern check, not a proof of correctness. It exists to force
an explicit review when a new path appears.

### `devscripts/quality/duplicate_report.py`

Runs a duplicate-code detector when available (`jscpd`, PMD CPD, or an
equivalent local tool) over:

- `src/combat`
- `src/network`
- `src/physics/movement`

The report is advisory. Duplicate geometry helpers may be acceptable; duplicate
damage/validation owners are not.

### `devscripts/quality/dead_code_report.py`

Combines:

- `cppcheck --enable=unusedFunction`
- compiler/linker warnings
- linker map or coverage data when available

Output is a candidate list. External linkage and callback-driven code require
caller proof before deletion.

### `devscripts/quality/coverage_report.py`

Reads coverage from real scenario runs and lists never-executed functions in
combat and network owners.

Coverage is evidence, not permission to delete. A function may be reached only
through a mode or configuration not present in the current scenario set.

## Static gate for game-owned sources

`config/game-static-gate.json` and `devscripts/game_static_gate.py` reject raw
lifetime patterns in game-owned sources. A game source that matches a banned
pattern must use a host capability instead; a bypass is a build defect, not a
runtime proof problem.

Banned in game-owned sources:

- raw `gl*` calls (not only `glGen*`/`glDelete*`); use `CAP_RENDER`;
- hot-window GLFW probes (`glfwGetCurrentContext`, cursor/window size/position,
  focus/iconified, cursor mode, mouse/key, clipboard); use
  `HostCapabilityId::Window` or `InputRouter`; the three explicit exceptions are
  documented in `docs/specs/input/host-window-capability.md`;
- raw sockets (`socket`, `WSAStartup`, `closesocket`); use `CAP_TRANSPORT`;
- raw threads (`std::thread`, `std::async`, `CreateThread`, `.detach()`); use
  `CAP_JOBS`;
- persistent file handles (`fopen`, `CreateFile`); use `CAP_RESOURCES`;
- new raw diagnostic sinks (`printf`, `fprintf`, `std::cout`, `std::cerr`,
  `ofstream` debug writers); use `StructuredLogger`.

Resident files and the cutover-only legacy files are allowlisted; the
allowlist shrinks to zero at cutover. The hot/cold split and current decisions
are defined in `docs/specs/hotreload/hotreload.md`.

## Tool configuration

The repository keeps preset configs for:

- `.clang-format`
- `.clang-tidy`
- `cppcheck-suppressions.txt`
- duplicate-detector config

C++ checks focus first on:

- `bugprone-*`
- `performance-*`
- `readability-*`
- `modernize-*`
- `misc-unused-*`

Formatting and style checks do not prove behavior. They exist to keep diffs
small and reviewable.

## Multi-client scenario matrix

The dev-loop must support one server and N clients, each with:

- a unique name/player ID
- a unique command queue
- a unique client journal
- its own scenario or role
- its own assertions
- an optional bad-connection profile

The runner must:

1. start the one server
2. start all clients
3. wait for every client to be ready
4. synchronize scenario start
5. collect each client's result and the server result
6. keep journals separate and linked by run/session IDs

A client journal records what that client observed plus the server events it
received. The server writes its own journal. They are never silently merged.

## Required actor matrix

Every weapon family is tested against every actor pairing:

| Attacker | Target |
|---|---|
| NPC | NPC |
| NPC | Player |
| Player | NPC |
| Player | Player |

Weapon families:

- mace
- swordsword
- chainsaw
- hitscan
- rocket/projectile
- deathball

Network profiles are RTT-based:

- local
- RTT below 100 ms
- RTT 100 ms or more
- packet loss/reorder/jitter preset

Accuracy targets:

- RTT below 100 ms: 99.99% claim acceptance and exact damage match
- RTT 100 ms or more: 99% claim acceptance and exact damage match

Assertions:

- exactly one damage result per target/tick
- no duplicate damage or death
- friendly-fire policy respected
- no wall penetration
- client prediction and server confirmation converge
- contact and damage events carry attacker/victim identity and teams
- each client journal proves what that client saw

## Dev-loop module split

`devscripts/dev-loop.py` remains the only main entry point. The implementation
is split into a package so the runner is readable and testable:

```text
devscripts/dev-loop.py
devscripts/dev_loop/
  cli.py
  build.py
  launch.py
  control.py
  status.py
  state.py
  scenario.py
  matrix.py
  runtime.py
```

The entry command, flags, and scenario behavior remain compatible. The package
split is a refactor, not a second launcher.

## Baseline and rollout

1. Add all tooling in report-only mode.
2. Record the baseline.
3. Delete confirmed inert code.
4. Make changed-file checks blocking.
5. Make the full gate blocking after the legacy baseline is clean.
6. Never add a new special case to satisfy a gate; fix the owner.

## Relationship to regression records

A quality gate exists because a previous class of failure was found. The
regression record explains the failure and names the gate that prevents it from
returning.

Do not use the quality-gate document as a changelog. It defines standing rules;
changelogs record work, and regression files record confirmed failures.
## Matrix runner implementation

`devscripts/dev-loop-matrix.py` now has a runnable path:

```text
python devscripts/dev-loop-matrix.py --run \
  --plan devscripts/scenarios/matrix/duel-plan.example.json \
  --launch-mode 1
```

It reuses or restarts the dev-loop server, stops the dev-loop's single client,
launches N clients with unique `MIMITA_EVENTS_FILE` journals and command queues,
runs each client's step list, evaluates its assertions, and writes
`matrix-run.json` beside the run journals. Client processes are terminated after
the run; the server remains available for the next matrix case.

The example plan is `devscripts/scenarios/matrix/duel-plan.example.json`.

## Event-driven scenario completion — desired

An automated gameplay scenario should finish when its configured success or
failure condition is observed in the matching run's runtime evidence. Return
the observed condition and its event/tick context so the caller can distinguish
success from failure. Do not wait a fixed scenario duration after the final
event. For the requested gameplay-debugging workflow, do not use a
scenario-level duration or elapsed-time timeout as the completion condition.
If no result arrives, leave the run pending until an explicit stop or a
separately identified process failure; elapsed time alone is not a gameplay
verdict.

For human-recorded collision regressions, the decisive event is completion of
the recorded input through the next checkpoint or recording end. Position
divergence is evidence to capture, not an automatic stop. The run compares and
logs the segment through its bookmark, restores the complete recorded world
state at that bookmark, emits `scenario.checkpoint.restored`, and continues.
This checkpoint behavior and complete per-tick evidence are specified in
`scenario-input-recording.md`; a partial trace or failed restore cannot pass.

This is a target behavior, not a claim that the current runner supports
arbitrary event-based completion. Scenario definitions and the runner must
identify which server/client journals the condition applies to.
