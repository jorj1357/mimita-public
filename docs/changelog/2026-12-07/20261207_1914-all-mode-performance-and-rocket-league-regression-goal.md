# All-mode performance coverage goal and current evidence review

# Task

- Task ID: rl-performance-all-modes-review
- Session ID: work-aabb4d35a899 / session-250bf6b48be4
- Owner: rl-performance-all-modes-review
- Focus: Rocket League behavior/performance coverage and 240 FPS / 60 Hz testing across modes
- Summary: Audited existing Rocket League scenarios and performance gates, recorded the all-mode requirement in the performance spec, and opened a capability issue for the mode matrix and future-mode coverage enforcement.
- Status: Review and scope recorded; all-mode matrix and runtime passes remain open.
- Date, time, timezone: 2026-12-07T19:14:00Z, ISO 8601 UTC
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Final commit: working tree (not committed)

# Pre-existing changes

- Exact status output: `git status` could not complete because the `external/libjuice` submodule returned Permission denied. `git diff -- docs/specs/performance/perf-report-overlay.md` confirmed this session's spec edit. No unrelated files were changed by this session.
- Files not created or modified by this session: source, config, scenario implementations, build artifacts, and runtime processes.

# Requested behavior

The user asked whether Rocket League movement, controls, and performance have regression tests; whether 240 FPS / 60 Hz gates pass; and asked for consistent coverage across existing modes, with new modes required to add and rerun tests.

# Decision record

- Problem and observed evidence: performance acceptance currently covers one opt-in Payload scenario. Dec. 6 payload runs did not produce a valid combined PASS. The latest recorded Rocket League suite had 8 PASS and 9 FAIL, with a seed-7 settle case that returned inconsistent results on the same build.
- Options considered:
  1. Claim current all-mode compliance from target numbers and one Payload scene — rejected because no valid per-mode evidence exists.
  2. Make every dev-loop run pay for a long visible performance gate immediately — rejected because the existing user-approved policy keeps the costly gate opt-in until it is quick enough.
  3. Record the all-mode goal as a draft target and create a scoped issue for the matrix, per-mode evidence, Rocket League regressions, and future-mode enforcement — chosen.
- Why this option: it preserves the user's goal without claiming unmeasured passes or silently overriding the existing opt-in decision.
- Falsifiable check: `issue-f7be57b463a0` is complete only when every registered mode has a reproducible scenario with a pinned verdict, applicable Rocket League behavior regressions are stable, and a mode missing coverage fails registration/acceptance.
- Rollback: remove the draft target and decision entry from `docs/specs/performance/perf-report-overlay.md`; retain append-only issue/context history.

# Specification alignment

- Current specification paths: `docs/specs/performance/performance.md`, `docs/specs/performance/perf-report-overlay.md`, `docs/specs/vehicles/rl-freeplay-1to1.md`, `docs/specs/vehicles/rocket-league-recovery-plan.md`.
- Exact requirements: client 240 FPS is a per-frame 4.167 ms gate; server 60 Hz is a separate authoritative tick gate. Rocket League physics scenarios use `rl_arena`; creator handling acceptance is separate from automated evidence. The performance gate remains opt-in per scenario until the cost is acceptable.
- Why the change follows the specification: the draft leaves unmeasured modes unproven, keeps the existing execution policy intact, and links the all-mode target to a complete issue.
- Conflicts or decisions: none. Hardware profile, workload representation, and run-cost boundaries need review before the draft becomes active.

# Exact implementation changes

## File: `docs/specs/performance/perf-report-overlay.md`

- Lines/functions/headings: added draft `R-PERF-MODE-COVERAGE-01` and a Decision log entry.
- Old content or behavior: automated gate scope was the opt-in Payload scenario only; no documented cross-mode goal.
- New content or behavior: target coverage for all current and future modes; relevant regression reruns for mode-specific changes; affected-matrix reruns for shared engine, physics, rendering, or networking changes.
- Reason: record the user's direction for current and future modes.
- Why unrelated behavior is preserved: current opt-in policy, Payload gate, and numeric rules were not altered.

## Issue: `issue-f7be57b463a0`

Created a complete capability issue with evidence, unknowns, acceptance, risk, and dependencies on the existing performance-gate and Rocket League physics issues.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/performance/perf-report-overlay.md` | Payload-only gate scope | Draft all-mode target and decision | Preserve user intent and track the design gap | Remove this session's appended draft section and decision entry |
| `docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md` | Absent | Complete all-mode coverage issue | Track inventory, runtime evidence, and enforcement | Keep append-only history; defer/close with reason if superseded |

# Contract / ABI changes

- Contract: documentation target only; no runtime behavior changed.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: remove draft spec addition; issue remains append-only.

# State / schema changes

- Domain: none.
- Old schema: none.
- New schema: none.
- Migration: not applicable.
- Reverse: not applicable.

# Deleted paths

- None.

# Diagnostics

- Owner/category: performance gate coverage.
- Input: current specs, issues, changelogs, and pinned evidence summaries.
- Decision: keep behavior and performance verdicts separate; preserve PASS/FAIL/INCONCLUSIVE semantics.
- Output: draft matrix target and capability issue.
- Failure or rejection reason: missing, mismatched, or invalid run evidence stays inconclusive and never becomes a pass.
- Rate limiting: not applicable.

# Validation

- Focused skill paths and results: `docs/skills/documentation-checker-v1.md` consulted; spec routing and performance rules reviewed.
- Tests and exact commands: `python devscripts/spec-lint.py --changed` completed with 0 errors and 6 existing missing-event warnings for dev-loop-generated `R-PERF-GATE-01` events. The Dec. 7 overseer record reports 15 RL helper tests passed and baseline self-comparison exit 0, but also a discrepancy between the suite summary and baseline JSON counts (8 PASS/9 FAIL versus PASS=6/FAIL=7/UNSTABLE=4); helper tests and self-comparison do not prove gameplay passes. No runtime test was started in this session.
- Build status: no build; no compiler inputs changed.
- Runtime or hot-reload evidence: latest recorded evidence remains the Dec. 6 Rocket League 8 PASS / 9 FAIL suite and Payload performance attempts with no valid combined PASS. No current run was performed.
- Output files: `docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md`.

# Measured evidence

- Before values: performance gate coverage = one opt-in Payload scene; Rocket League suite changelog says 8 PASS / 9 FAIL in the Dec. 6 generation-1092 run, while its baseline JSON reports PASS=6 / FAIL=7 / UNSTABLE=4 and observed PASS=9 / FAIL=8; counts need reconciliation. No valid all-mode performance matrix.
- After values: documentation and issue coverage only; no new runtime metrics.
- Timestamps: source evidence is in Dec. 6 artifacts; review dated 2026-12-07.
- Tick/frame/network measurements: none collected in this session.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: this is a coverage gap and capability goal, not a newly observed game regression.
- Related regression paths: `docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md`.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed in this session.
- Multiplayer review: not performed.
- Still unverified: 240 FPS and 60 Hz across all modes; Rocket League full suite green and deterministic; reconciliation of suite/baseline verdict counts; proof that a broken scenario predicate is caught; supported hardware tiers; mode-registration enforcement.

# Agent handoff context

- Owner: unassigned; issue `issue-f7be57b463a0`.
- Focus: enumerate registered modes and propose canonical workload scenarios, then pin current PASS/FAIL/INCONCLUSIVE results.
- Files to check: `devscripts/performance-scenes.json`, `devscripts/perf-goal-gate.py`, Rocket League suite and baseline, mode registry, performance rule config.
- What another agent should not redo: the Dec. 6 Rocket League baseline audit and all-mode issue intake.
- Next exact step: build the mode matrix and identify a canonical workload per mode; keep visible client evidence distinct from server-only evidence.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `fa2a9e59cb0530a8bb799f1d900e81e32b531f3c` / working tree.
- Git status: unavailable due `external/libjuice` submodule permission error.
- Diff stat: one existing spec file changed; one capability issue file created by validated issue intake.
- Build identity: none.
- Generation: none.
- Artifact: none.
- Journal path: none; existing evidence is linked from prior records.
- Session ID: `session-250bf6b48be4`.

# How to reverse

Remove only the draft rule and decision entry added to `docs/specs/performance/perf-report-overlay.md`. Preserve the append-only issue and user context unless explicitly resolved or superseded.

# Related feature record

- `issue-f7be57b463a0`
- `issue-e69d9b2c3837`
- `issue-e5a086b0a441`
