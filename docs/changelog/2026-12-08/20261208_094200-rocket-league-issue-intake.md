# Rocket League issue intake and cold-agent readiness

## Task

- Owner: `rocket-ball-issue-intake`
- Issue: `issue-76c1a6c2ff82`
- User context: `ctx-acaa88771f13`
- Date: 2026-12-08
- Scope: issue intake, evidence review, and spec decisions; no runtime implementation

## Work performed

Added the user's full report verbatim to the existing Rocket League end-to-end backlog and linked the user context. Refined its reproduction, expected behavior, acceptance, risks, evidence labels, and proof expectations around the local client/server ball divergence. The backlog's existing first task, `rl-ball-authority`, remains the P0 and is unassigned for a cold agent. The issue readiness check reports `ready=true` with no missing fields.

Source inspection of `src/network/multiplayer-physical-entities.cpp` found that the current client compares local predicted ball position with an aged server-position estimate, applies a bounded position correction above 0.05 m, and snaps for its reset heuristic or divergence above 1.0 m. Its `arena.ball.soft_correct` event is emitted through a global 250 ms rate limit and does not identify the originating car-ball contact. This is a diagnostic gap and a possible explanation path, not a proven root cause. `python devscripts/evidence-watch.py list --json` returned no processes, so the reported trajectory and crash remain un-reproduced on a current pinned runtime.

Source review also found a likely stale-indicator path: the action eligibility check in `src/vehicles/vehicle-system.cpp` compares `airTimeSinceJump` with `profile.jump.doubleJumpWindowSeconds`, but the flip-indicator predicate does not. This explains how the visual sphere can outlast the actual dodge window; it remains source-level evidence until exercised in a pinned visible run.

Linked the map-wall workflow portion of the report to existing issue `issue-5f1baa6376cf`. That issue records run `20261208_093116`: authored blocks were applied, while two faces aligned coplanar with the arena GLB shell and were hidden. Closed this session's duplicate issue `issue-dae207153b7e` against that canonical record.

Recorded the requested flip-expiry presentation in the Rocket League spec.
Source inspection found that the second-jump/dodge gate checks
`airTimeSinceJump <= doubleJumpWindowSeconds`, while the indicator predicate
omits that check; current RL Free Play JSON uses 1.25 seconds. The user's
~1.5-second estimate remains approximate. Added a canonical expiry event name
and specified that timeout expiry differs from flip use. Also recorded the
reversible profile-tuning preference and goal-volume Map Editor requirement in
the vehicle, arena, editor, and naming specs. These are desired contracts, not
proof of current runtime support.

## Decision record

- Problem: A new Rocket League report overlaps an already-open ball-authority task and an existing geometry-inspection issue. Creating independent duplicates would fragment evidence and ownership.
- Options considered: create a new general Rocket League ticket; assign the existing physics work immediately; extend the open backlog and preserve its ordered first task. A new ticket was rejected because `issue-76c1a6c2ff82` already owns the P0 ball authority slice. Assigning it here was rejected because another agent has shared map/vehicle work in flight and the report asks for issue readiness, not an uncoordinated source change.
- Chosen: append the full report and cold-start evidence to `issue-76c1a6c2ff82`, leave implementation unassigned, link wall workflow evidence to `issue-5f1baa6376cf`, close the duplicate intake record, and promote the user's flip, JSON-tuning, and goal-volume requirements into their owning specs.
- Falsifiable check: `issue readiness` must return `ready=true` for both canonical issues; a cold agent can start from `issue brief issue-76c1a6c2ff82 --prompt`, select `rl-ball-authority`, and begin with the pinned `rl_arena` local client/server trace. A fresh run must identify the first divergence and attribute each correction before any physics fix is called proven.

## Evidence and limits

- Issue readiness: `issue-76c1a6c2ff82` ready, 10/10; `issue-5f1baa6376cf` ready, 10/10.
- Runtime discovery: no relevant live process at intake; no current user behavior or crash proof.
- Spec lint: `python devscripts/spec-lint.py --changed --json` returned 0 errors and 10 warnings. Two warnings are the existing draft Map Editor transform event names not found under `src/`; eight are Luau event names in its spec not found under `src/`. The new goal-volume event is documented as a target contract and has not been implemented or runtime-proven.
- Crash routing: sent a bounded signal to `agent-mimita-overseer` asking whether the reported server-browser map-reload crash matches its client-crash investigation in run `20261208_075749`; no reply was present at final review. The crash remains unassigned/unproven in the Rocket League issue.
- No build or code change was made in this session.
- A correction logger rate limit can hide separate corrections; the next run must not infer a zero count from missing rows.
- The server-browser reload crash still needs a fresh reproduction with process and journal identity.

## Files and records

- `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md`
- `docs/issues/improvement/20261208-ai-geometry-visibility-map-editor-blocks-vs-base-issue-5f1baa6376cf.md`
- `docs/specs/vehicles/rl-freeplay-1to1.md`
- `docs/specs/gamemodes/vehicle-arena.md`
- `docs/specs/entity-editor/entity-editor.md`
- `docs/architecture/naming/canonical-names.md`
- `docs/changelog/2026-12-08/20261208_094200-rocket-league-issue-intake.md`
- `issue-dae207153b7e` (closed as duplicate of `issue-5f1baa6376cf`)
