# Build train, edit-conflict history, and build-performance specs

# Task

- Task ID: work-3c1f2a7d9e10
- Session ID: work-3c1f2a7d9e10
- Owner: build-train-spec
- Focus: Durable specs for one shared build train per N agents, edit conflicts, and build speed
- Summary: Replaced the per-agent integration build model with a train protocol, changed leases to advisory intent with a journaled dialogue conflict rule, and documented the build-speed/cache/RAM experiments. No code implemented.
- Status: Specs updated and lint-clean; implementation pending under `issue-141261659b8e`.
- Date, time, timezone: 2026-12-10T19:28:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d (uncommitted working tree)

# Pre-existing changes

- The tree was already dirty; unrelated agent changes were preserved.
- Spec-lint reports 0 errors; 7 warnings and 31 pending entries are pre-existing/planned events.

# Requested behavior

The creator asked for one shared build for all N agents (not one build per agent), free editing during a build, a Git-like conflict history where agents talk and decide A/B/combine, no waiting behind another agent's build, and an explanation of how debug/optimization/compiler/RAM/cache changes make builds faster.

# Decision record

## Change: integration builds are build trains

- Problem and observed evidence: seven phase-1 attempts (a3eebac, c5bf2d, ca4598, ab6012, 8ae9fc, 897680) hit stale packet ledgers, unqualified types from concurrent edits, a 653 s slot wait, and a link cache fault. The clean build was 58 s; generation 1179 took 1038 s with a 607 s TU. `issue-141261659b8e`.
- Options considered:
  1. Keep per-agent integration requests and coalesce them (rejected: a snapshot can omit another agent's edit and agents wait behind one another).
  2. One sealed train containing every joined agent's paths, built once; edits during the build go to the next train (chosen).
- Why this option: N agents produce one immutable manifest, one build, and no editing wait; a failed train is a shared retry, not a per-agent loss.
- Falsifiable check: a two-agent train publishes one generation containing both paths; edits during its build are accepted and appear in the next train; no participant waits for the build slot to save.
- Rollback: revert `R-BUILD-TRAIN-01` to the per-agent queue text.

## Change: optimistic edits, journal, and dialogue

- Problem and observed evidence: three agents edited `src/luau/luau-script-host.cpp` and the packet schema; leases did not prevent overlaps, and builds compiled unqualified types from another agent's in-progress edit.
- Options considered:
  1. Keep leases as hard locks (rejected: stalled work and did not stop mid-write builds).
  2. Journal every write, surface overlaps, and require the involved agents to agree on A/B/combine/revert/split with final hash and proof before seal (chosen).
- Why this option: matches the creator's "edit anything, see the overlap, talk, keep the right result" model and leaves a durable history.
- Falsifiable check: every tracked write has before/after hashes; an overlap appears as one conflict; a train cannot seal over an unresolved conflict; a returning owner can see who changed the path and why.
- Rollback: restore lease-as-lock wording and disable conflict gating.

## Change: build-speed diagnosis and experiments

- Problem and observed evidence: 279-343 MB free RAM, 94-100 % CPU, 653 s queue wait, 607 s `map-editor-commands.cpp`, 1038 s generation 1179, 58 s clean generation 1191.
- Options considered:
  1. Change compiler/language standard first (rejected: C++17 vs C++23 is not a speed switch and no measurements existed).
  2. Measure and fix the dominant causes: one train, RAM/job floor, `-O0` iteration experiment, TU split, cache identity verification, syntax preflight; benchmark Clang/LLD/modules after (chosen).
- Why this option: memory paging + one giant TU + queue latency explain the observed wall time; these fixes are measurable and do not risk the runtime.
- Falsifiable check: largest TU under 10 s after split; 1-3 file train under 5-10 s; no build below the RAM floor; zero incorrect cached objects; measured compiler matrix.
- Rollback: keep the current profile/toolchain until a measured result beats it.

# Specification alignment

- `docs/specs/dev-loop/agent-build-queue.md`: new `R-BUILD-TRAIN-01` (draft, pending implementation).
- `docs/specs/dev-loop/edit-conflicts-and-history.md`: new `R-EDIT-CONFLICT-01`, journal, dialogue, history.
- `docs/specs/dev-loop/agent-coordination.md`: leases advisory; `R-COORD-BUILD-WINDOW-01` superseded by the train.
- `docs/specs/dev-loop/build-performance-budget.md`: measured diagnosis and experiment matrix.
- `docs/ROUTER.md`: routes for the new train/conflict spec.
- `AGENTS.md`: build-train and advisory-lease rule.

# Evidence

- `issue-141261659b8e` (full issue, quote, tasks).
- Requests/attempts and timings: a3eebac, c5bf2d, ca4598, ab6012, 8ae9fc, 897680; generation 1179 (1038 s) and 1191 (58 s); run `20261210_185756`.
- Existing build evidence: `issue-136d4553ff92`, `issue-9e89c73e5209`, `issue-196c3045b4cb`.

# Validation commands

- `python devscripts/spec-lint.py --changed` → 0 errors.
- `python devscripts/changelog.py --validate docs/changelog/2026-12-10/20261210_1928-build-train-conflict-and-performance-specs.md`

# Gaps and next steps

- No code implementation: train commands, edit journal, conflict gating, cache verification, pressure guard, TU splits, syntax preflight, and compiler benchmark are tasks under `issue-141261659b8e`.
- The train/conflict events are pending (suppressed by the spec's `Pending` field).
- Human acceptance of the process change is not claimed; the creator approved the model in chat.

# Human acceptance

Not claimed. The creator approved the direction; implementation and measured proof are still required.
