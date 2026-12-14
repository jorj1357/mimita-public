# Animation regression auto-gate

- **Status:** spec, implementation staged
- **Issue:** `issue-7c963343e9bf` (task `animation-regression-auto-gate`)
- **Applies to:** any candidate that changes an animation-owner path
- **Does not:** add a build authority, a second test runner, or a parallel CI
  system.

## Intent

A regression suite only protects a behavior if every relevant candidate is
required to run it and a missing, stale, or failed result blocks the candidate.
Today the animation scenarios can be run manually and nothing enforces it. This
spec defines the smallest hook on the existing authority so that:

- a candidate touching an animation-owner path cannot be reported as passing
  without a scenario report pinned to the exact game-DLL generation it built;
- a missing report is NOT TESTED and fails closed, never "zero violations";
- an absent detector cannot pass a behavior row.

## Existing authority (do not duplicate)

| Concern | Owner |
|---|---|
| Build requests and approval | `devscripts/agent-coord.py build request/approve/release` (`build_requests`, `build_approvals`) |
| Sole builder and publisher | root `devscripts/dev-loop.py`, `build/game/current.json` |
| Scenario execution and assertions | `devscripts/dev-loop.py --scenario-file` (`_evaluate_assertions`, `_scenario_validate`) |
| Scenario results | `logs/<date>/<run>/scenario-results/<id>-<request>.json`, `.dev/scenario-results/` |
| Proof records | `agent-coord.py proof` |

The gate adds **one read-only checker** plus a call site. It never builds, runs
a game, or mutates a report.

## Data shape

Machine-readable manifest: `config/coverage/animation-regression-gate.json`.

```json
{
  "schema_version": 1,
  "paths": ["src/entities/player-animation.cpp", "..."],
  "required": [
    {"scenario": "animation_pose_smoothness_walk_v1",
     "assertion": "A-POSE-STEP-PRESENT",
     "row": "local_player/walk"}
  ]
}
```

`paths` are the animation-owner paths. A candidate that changes any of them is
subject to the gate. `required` lists the scenario and assertion IDs that must
have passed for the candidate's generation.

## Checker contract

`devscripts/check-animation-regressions.py --generation <N> [--paths ...] [--json]`

- exit 0 only when every required assertion has a PASS result whose
  `game_dll_identity.generation` equals `N`;
- exit 1 with one line per unmet requirement otherwise;
- prints `NOT TESTED` for a missing or non-matching report and `FAIL` for a
  reported failure, so the caller can distinguish the two;
- read-only: it opens result JSON files and the manifest, nothing else.

Staleness rule: a report for generation `N-1` is **not** evidence for `N`, even
if the changed source list looks animation-free; the generation identity is the
only accepted pin.

## Ordering and failure modes

1. Build publishes generation `N` (`build/game/current.json`).
2. The candidate runs the required scenarios against `N` with
   `run_scope: isolated` and `game_generation: N`.
3. Results land under `logs/<date>/<run>/scenario-results/`.
4. The gate checks the manifest against `N`.
5. Only then may the candidate claim PASS or be promoted.

| Failure | Gate result |
|---|---|
| Manifest path changed, no report for `N` | NOT TESTED, block |
| Report for `N` but an assertion failed | FAIL, block |
| Report for `N` with a required assertion missing from the result file | NOT TESTED, block |
| Emitter removed so the event never appears | coverage assertion fails, block |
| Detector disabled so an `event_absent` assertion is vacuously true | coverage assertion fails, block |
| Checker itself errors | block (fail closed) |

## Acceptance

- Known-good candidate: every required assertion passes against its own
  generation and the checker exits 0.
- Omitted run for the same paths: checker exits 1 and prints NOT TESTED.
- Stale report from the previous generation: exits 1, NOT TESTED.
- Controlled behavior regression (disable the arm-aim gate or render
  interpolation for one build): the matching runtime assertion fails and the
  checker exits 1 with FAIL.
- Restore the behavior: the same candidate passes again with a report pinned to
  the restored generation.

## Open decisions

- Whether the call site lives in `agent-coord.py build approve` (blocks the
  request) or in the dev-loop publish step (blocks promotion). The approve site
  is earlier and cheaper, but the report cannot exist before the build; the
  publish site has the generation identity. **Recommended: publish site**,
  recorded as a `gate.blocked` event.
- How many generations a report may cover when no animation path changed
  between them. **Recommended: exactly one**, matching the staleness rule.
