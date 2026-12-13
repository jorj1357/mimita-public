# Changelog: explicit hitfx impact tick disable

- Task ID: issue-73e423aeeda7
- Owner: hitfx-impact-disable
- Rule: R-HITFX-IMPACT-TICK-01
- Summary: Added an explicit `impactTick.enabled` setting for config-driven weapon impact ticks, tagged replay records so the same setting controls them, and clarified the effects spec's config-field effectiveness contract.
- Status: Source and spec edits saved. Integration train is sealed and its build request was approved, but the root dev-loop control endpoint did not accept the build request. No build attempt or runtime proof exists; the feature is not verified.
- Date, time, timezone: 2026-12-13T01:34:00Z

## Pre-existing changes

- The worktree already contained a broad set of unrelated edits, including `config/hitfx.json`. That file had existing changes to alpha, directional shape, damage-number, movement burst, dash, and impact tick radius/lifetime values. Those values were preserved; this session added the `enabled: false` setting and explanatory comments in the impactTick block.
- Other agents had active edits to `devscripts/dev-loop.py` and other unrelated files. No dev-loop source was changed in this session.

# Decision record

- Problem and evidence: weapon-hit paths call `spawnImpactSphereTickCfg`; the loader read impact tick color/radius/lifetime but had no enable field, and the config-driven spawner always created the effect. Replay reconstructed `impact_tick` without identifying whether it came from the hitfx config. Direct `spawnImpactSphereTick` calls also serve explosion, disaster, and UI effects.
- Options considered:
  1. Treat zero radius as disabled — rejected because implicit zero-radius semantics are ambiguous, and the user's current zero radius did not provide a reliable off switch.
  2. Gate every `impact_tick` globally — rejected because unrelated explosion/disaster/UI effects are controlled elsewhere and must remain unaffected.
  3. Add a boolean to the hitfx config, apply it only to config-driven live effects, tag those replay records, and apply the same policy to those records during replay — chosen.
- Why this option: this gives the weapon impact marker an explicit editable switch while preserving separate callers and reusing the existing replay event path.
- Falsifiable check: with `impactTick.enabled=true` and `hitfx_trace 1`, a pinned real hit produces `hitfx.impact_tick.decision` with `decision=spawned`; with the setting false, it reports `decision=suppressed` and creates no tagged live/replay effect, while a direct non-hitfx tick still appears.

## Exact changes

- `src/effects/hit-effects.h` and `src/effects/hit-effects-config.cpp`: add and load `impactTick.enabled`.
- `src/effects/effect-part.h` and `src/effects/effect-part.cpp`: tag config-driven replay events and gate live config-driven spawns. Emit trace-gated decision events.
- `src/engine/engine-tick-camera.cpp`: preserve the tag and suppress tagged replay events when the setting is false; do not gate unrelated direct ticks.
- `config/hitfx.json`: set `impactTick.enabled` false and document this section's trigger, effect, units, and behavior.
- `docs/specs/effects/effects.md`: add the general JSON field-to-schema-to-loader-to-runtime-consumer contract and rule `R-HITFX-IMPACT-TICK-01` with good/bad events, numbers, and a falsifier.
- Issue discussion: issue `issue-73e423aeeda7` records the implementation and build blocker; existing dev-loop issue `issue-a5ca672b6628` records the unauthenticated control path observations.

## Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/hitfx.json` | Already had unrelated local effect tuning edits; no impact tick enable field | Adds `impactTick.enabled: false` and comments for this block | Give the reported marker a direct off switch and describe its effect | Remove only this session's enable key/comments; preserve existing tuning |
| `src/effects/hit-effects.h` | Impact tick config had color/radius/lifetime only | Adds an enabled state | Store the explicit config policy | Remove the added bool |
| `src/effects/hit-effects-config.cpp` | Loader did not read an enable field | Reads `impactTick.enabled` | Make the file setting effective | Remove the one parser assignment |
| `src/effects/effect-part.h` | Tick spawn API could not identify config-driven calls | Adds a defaulted source marker argument | Keep direct authored ticks outside the hitfx switch | Restore the prior function signature and call |
| `src/effects/effect-part.cpp` | Config-driven impact tick always spawned and replay event had no provenance tag | Suppresses it when disabled; tags it and emits trace-gated decision evidence | Apply policy to live weapon hits and identify its replay record | Restore the prior helper implementation |
| `src/engine/engine-tick-camera.cpp` | Replay reconstructed all impact ticks without config provenance | Suppresses only tagged hitfx ticks while disabled | Keep replay aligned with live config without gating direct ticks | Restore the prior replay branch |
| `docs/specs/effects/effects.md` | No explicit contract for field effectiveness or this impact tick switch | Defines the JSON effectiveness checklist and `R-HITFX-IMPACT-TICK-01` | Prevent parse-only fields from being called implemented | Remove the added section and rule |

## Validation and build evidence

- `git diff --check`: passed.
- `python devscripts/spec-lint.py --changed`: no finding for `R-HITFX-IMPACT-TICK-01`; reports 9 errors in pre-existing modified `docs/specs/dev-loop/dashboard.md` and `docs/specs/dev-loop/launch-feedback.md` rules (missing rule fields/events and stale review).
- Build authority: integration train `train-b9de4cd2d73e` sealed with seven paths; build request `build-request-dd3c33ec8a9c` was approved. `python devscripts/dev-loop.py --request train-build --train train-b9de4cd2d73e --json` returned `[DEV CONTROL] unable to contact daemon` before creating a build attempt.
- Recovery: `dev-loop-watch.py --once --force-source-change` recorded repeated authenticated status failures and daemon exits with unknown cause. It reported process identity access denied (`WinError 5`) for the old client, restarted daemon PIDs, and the build request still could not reach the endpoint. `.dev/last-dev-loop-exit.json` has no first error/cause. The old artifact is not proof of this change.
- Runtime: no hit scenario, enabled/disabled control, replay scenario, or human visual review was completed. No build generation, runtime run ID, or postmortem is claimed.

## Effects-spec review result

The new section states that a JSON value only counts as supported when the spec identifies its trigger and visible result, the runtime loader validates it, a named consumer uses it, and a positive experiment shows the visible result changing. It also says the Python checker must parse the same comment-tolerant syntax as the runtime and separately verify field-to-reader-to-consumer coverage. The issue's broader request to annotate/check every `hitfx.json` field remains open.

## Remaining work

- Restore one authenticated dev-loop control response, verify the current PID/port against `.dev/state.json`, and retry only the approved sealed train (renew through the train flow if its approval expired).
- Read the build postmortem, then run matched enabled/disabled live-hit scenarios and a replay scenario with `hitfx_trace 1`; verify other direct ticks remain unaffected.
- Complete the full `hitfx.json` field inventory and Python checker, including malformed syntax, unknown/missing/wrong-type fields, dead-field detection, and mutation checks.
- Obtain human visual acceptance before closing the behavior issue.
