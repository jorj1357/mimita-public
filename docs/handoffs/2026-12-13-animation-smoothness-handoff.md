# Animation smoothness and pose jitter handoff

- **Purpose:** Let a new implementation agent continue the full animation issue from source/runtime diagnosis through measured fixes, regression protection, and human acceptance.
- **Audience:** The next cold-start MiMITA implementation agent and reviewers.
- **Does not:** Claim the behavior is fixed, replace the animation/network pose specifications, authorize bypassing build gates, or prove untested actors/maps/workloads.
- **Prepared:** 2026-12-13 (UTC)
- **Issue:** `issue-7c963343e9bf` — Walking pose stability, planted idle legs, and physical weapon aim alignment
- **Related jitter issue:** `issue-1510df0047db`
- **Checkout:** `C:\mimita-v9`, shared branch `codex/creative-studio`
- **Observed HEAD:** `3ebf8a17` (refresh before work)
- **First task:** claim `animation-owner-evidence-map`; then complete `animation-pose-diagnostics` before any pose/arm tuning
- **Human outcome requested:** the local player's rendered pose should not jitter; NPCs and remote actors should not jitter; arms should follow aim smoothly without huge swings, rapid snap-back, or random aiming; the result should look and feel smooth in live play.

## Objective and boundaries

Work the complete parent issue, not only the original Juggernaut arms symptom. Diagnose which stage first diverges for each supported actor path, measure it, correct the proven owner, and preserve the accepted behavior as an executable regression. Actor coverage is local predicted player, locally updated NPC, remote human replica, and replicated NPC. The focused case is armed walking/aiming in Juggernaut with the heavy shotgun; also cover idle planting and the broader reported client/server pose jitter.

“Zero jitter” must be stated against covered actor classes, actions, maps, and observation windows. Do not claim every possible actor/workload is covered from a finite run. Gate 1 is evidence from a pinned artifact and runtime journal. Gate 2 is the user's visible acceptance of the same candidate; numeric events do not replace visual/feel review.

The parent has ten unowned child tasks. Preserve their order and claim one unblocked task at a time:

1. `animation-owner-evidence-map` — trace current owners and reproduce/pin baseline; no behavior edits.
2. `animation-pose-diagnostics` — measurement-first implementation: add/verify the missing samples and detectors; no behavior tuning.
3. Behavior tasks after measurement readiness: `pose-aim-build-runtime-proof`, `physical-barrel-screen-target-alignment`, and `animation-local-npc-remote-smoothness`.
4. `animation-actor-coverage-suite` — stable scenarios/assertions for supported actor/action rows.
5. `animation-proof-regressions` and `animation-knowledge-regression-lock` — mutation sensitivity, restored-pass proof, durable learned behavior and regression record.
6. `animation-regression-auto-gate` — implement and prove automatic enforcement for each animation-owner candidate. This is a requirement, not an existing capability.
7. `animation-human-acceptance` — show the same pinned candidate to the user and record accepted/rejected details.

Read the current task methods and dependencies from `python devscripts/agent-coord.py issue brief issue-7c963343e9bf --cold`; this handoff is a starting map, while the coordinator issue/task records are authoritative.

## Current proven state and limits

- Parent issue readiness was reported `ready: true`, score `10/10`; this means the issue packet is ready to start, not that the animation is fixed.
- All child tasks were open and unowned at the last task-record inspection.
- No relevant live MiMITA process was present at handoff preparation (`evidence-watch list --json` returned `processes: []`). No current user-visible behavior was observed in this session.
- Dev-loop snapshot at handoff preparation: source generation 96, latest successful EXE source generation 92, `build_status: pending`, batch pending, and a DLL build reported building. The last successful published artifact is stale for current source and cannot prove this candidate. Re-run `dev-loop.py --status --json`; do not interrupt or replace another owner's build/run.
- Existing scenario checks are not animation smoothness proof: `npc_final_pose_soak_v1.json` checks NPC pose containment/collision, while `arm_ragdoll_probe_v1.json` checks a mace ragdoll action/motor.
- Existing evaluator tests prove evaluator behavior only. The existing `docs/regressions/animations/pose-jitter-REG-2026-11-30.md` is open investigation history, not a passing regression suite.
- Existing `anim.pose.aim` is selected-diagnostic-actor/approximately 1 Hz gated and does not include all aim-gate inputs. Search at handoff found no source emitters for several spec-required healthy samples/bad detectors. Confirm all findings at current HEAD before acting.
- Mace/chainsaw smoothness is user-reported as a positive control, not measured yet.
- No behavior fix, build/runtime proof, or human acceptance is claimed by this handoff.

## Required reading before edits

1. `AGENTS.md`, `docs/ROUTER.md`, and this handoff.
2. `docs/specs/README.md` and `docs/specs/animations/animations.md`, especially “No unintended pose jitter,” “Arm aim stability,” and “Camera-dominant upper-body pose.”
3. `docs/specs/networking/replicated-entity-pose.md` for remote actor root/limb presentation pairing.
4. `docs/regressions/animations/pose-jitter-REG-2026-11-30.md` and related issue `issue-1510df0047db`.
5. `docs/workflows/runtime-scenario-validation.md`, `docs/workflows/measurement-hypothesis-driven-improvement.md`, `docs/workflows/issue-intake-and-triage.md`, `docs/specs/dev-loop/agent-context-handoff.md`, `docs/specs/dev-loop/agent-coordination.md`, and `docs/specs/dev-loop/agent-proof-and-verification.md`.

Before behavior edits, follow the router's animation behavior review route and read `docs/skills/spec-behavior-review-v1.md`. Before any cross-owner/multi-frame behavior change, update/review the applicable spec first. Do not infer a missing capability without repo-wide searches in `src`, `config`, and `docs` and a positive control.

## Source map to recheck at current HEAD

These are candidate owners, not proof that any one is the cause. Recheck signatures, lines, branches, call sites, and actual data provenance before editing:

| Path / function | Likely responsibility | First measurements to trace |
|---|---|---|
| `src/entities/player-animation.cpp`, `Player::updateProceduralAnimation(float dt, const glm::vec3& camForward, const glm::vec3& camPos, bool movementPressed)` (previously near line 349; arm gates near 1754–1842; `anim.pose.aim` near 2163) | Local procedural pose, arm/head aim, fixed-tick pose | Actor class/ID, clip/AimLayer permission, `aimCfg.enabled`, `absoluteArms`, `hasAimData`, camera target, response, per-arm target/error/step, applied pose, shoulder/neck pivot delta, fixed tick. Confirm all four gates in the same sample.
| `src/entities/player-render.cpp`, `playerRenderPartTransform` (previously near line 78) | Local per-part render interpolation | Previous/current part transforms and ticks, alpha, `hasPrevious`, interpolation enabled, rejected/fallback reason, frame delta and step.
| `src/network/multiplayer-interpolation.cpp`, `buildReceiveTimeRender` (previously near line 126; callers near 1227) | Remote/root receive-time interpolation | Actor identity, older/newer server ticks, render alpha/tick, snap-gap/extrapolation path, and the tick pair used for limb pose.
| `src/combat/weapon-fire-raycast.cpp`, `WeaponFire::computeAim` (verify current name) | Physical weapon direction and shot result | Camera target vs final barrel/muzzle forward, request/shot ID, authoritative hit/miss. Do not replace physical barrel aim with a camera-ray shot or add a global upward pitch without evidence.
| Current local input and NPC pose call sites | Client prediction and local NPC update | Accepted input -> fixed tick -> pose update -> render sample; do not assume player and NPC share a pose producer.

The input-to-visible evidence chain should correlate the same actor and action IDs:

`accepted move/aim/fire input -> fixed simulation tick and pose update -> animation sample and gate result -> root/limb render interpolation sample -> visible final arm/barrel pose -> (if firing) shot request -> authoritative hit/miss`

Find the real command names/arguments and event producers before creating a scenario. If the scenario runner cannot express simultaneous walking and aiming, use a human-recorded or live input path; sequential move-then-aim is not proof of walking aim.

## Spec-backed starting oracles

Use these existing rules as contracts; do not invent new thresholds to make a run pass:

- Pose step budget: `max(0.05 m, speed_mps * frame_dt_s * 2.0)`. Zero `anim.pose.snap` over the spec's 10-minute idle/walk window, except explicitly identified teleport/respawn/action boundaries.
- For rendering above the 60 Hz simulation rate: interpolation must be enabled, previous pose must exist for moving actors, alpha must progress monotonically and wrap once per fixed tick, and root plus limbs must use the same `(previous_tick, last_tick, alpha)` pair.
- Arm correction step budget: `max(5 deg, camera_step_deg + shoulder_step_deg + 5 deg)` outside declared boundaries.
- Arm oscillation detector: at least three correction-direction reversals in eight fixed ticks while camera is still and target is in tolerance. Target zero `anim.arm.oscillation` over separate 10-second idle and walk windows at render rate above 60 Hz on the local player and at least one NPC or remote actor.
- Stale aim targets must be reported, not hidden by extra damping. After the camera stops, target error should reach tolerance within configured response plus one fixed tick and remain there.
- Camera-dominant pose contract: residual arm/head error at most `0.01 * preblend_error + 0.25 deg`; joint pivot translation change at most `0.001 m`.
- `cameraPoseWeight=0.99` and configured normal arm response `0.08 s` were observed in prior source inspection. Recheck before use. Do not increase weight or add a global pitch offset as an untested guess.
- Measure client FPS and server tick rate against the named project gates (240 FPS and 60 Hz) on the same workload; report actuals, distribution, duration, and run identity separately from animation correctness.

Events named by the animation contract include `anim.pose.interpolation.sampled`, `anim.pose.step.check`, `anim.pose.tick_pair`, `anim.pose.interpolation.disabled`, `anim.pose.snap`, `anim.pose.tick_pair_mismatch`, `anim.pose.previous_stale`, `anim.arm.follow.sampled` (or equivalent fields on `anim.pose.aim`), `anim.arm.oscillation`, `anim.arm.snap`, and `anim.arm.target_stale`. Verify canonical names and fields in the current spec/code. A missing emitter, disabled detector, missing actor row, or zero valid samples is NOT TESTED/FAIL, never a zero-violation pass. Keep diagnostics bounded and rate-limited while retaining every violation and enough sampling to prove coverage.

## First task: evidence map and baseline

1. Start with `python devscripts/agent-coord.py sync --agent <name>`, inspect `board`, current issue brief, task dependencies, proof status, build state, and active leases. Claim `animation-owner-evidence-map`; leave later children unclaimed until dependencies are met.
2. Run `python devscripts/evidence-watch.py list --json`. If a relevant process exists, use `evidence-watch show/tail` to verify PID, artifact/build identity, mode/map, actor and exact journals. Do not adopt, restart, or stop a human/other-agent process. If no live process exists, say so and continue code/spec tracing; do not invent runtime results.
3. Recheck current `dev-loop.py --status --json`. The preparation snapshot is stale as soon as builds advance. If current source is not published, do not use the older artifact for candidate proof.
4. Read prior attempts and record an event/owner map with producer function and line, input argument/source field, unit, gating condition, downstream consumer, actor class, and whether each field is emitted, gated, spec-only, or absent.
5. Reproduce local player, NPC, and remote actor paths separately where available: idle, walk, armed walk/aim, stop, reversal, slow camera sweep, and a declared sharp-turn/lifecycle boundary. Include Juggernaut heavy-shotgun aim. Record a control measurement for mace/chainsaw if reproducible.
6. Pin source SHA, executable SHA/artifact, EXE source generation, game DLL generation/path, build ID, run ID, mode/map/profile, client/server PIDs, FPS/tick workload, and each exact `EVENTS_JSONL_PATH`. Record baseline metrics and the first divergent event/stage. Missing path or sample stays NOT TESTED.
7. Make no pose/aim/damping edits in this task. Hand over the map and one next discriminating check; then claim diagnostics when ready.

## Diagnostics task: required before behavior tuning

For `animation-pose-diagnostics`, instrument existing owners and prove measurement coverage before fixing behavior:

- Healthy local and remote render interpolation, alpha progression, previous-pose validity, tick pairs, per-frame step and explicit rejection/fallback reasons.
- Arm follow sample and the four aim gates, selected clip, target, response, step, residual, pivot change, applied result, tick/actor/action identity.
- Required bad detectors: pose snap, mismatched tick pair, stale previous pose, arm oscillation, arm snap and stale aim target.
- Actor sample readiness per local predicted player, locally updated NPC, remote human and replicated NPC. Zero samples cannot pass.
- Positive and negative evaluator fixtures for missing/reordered events, wrong IDs, setup-only events, exact boundary and just-outside values, absent/disabled detector, and invalid sentinel only where the domain contract defines validity.
- A pinned live baseline that demonstrates the current diagnostics fire for each applicable scenario row. Fixture proof is not runtime proof.

The diagnostics child is measurement-only. No pose tuning until it has verified proof. If adding events changes a shared/cross-owner contract, update the animation/network pose spec first and record the decision there.

## Fix, regression, and acceptance path

After measurement readiness, use the first proven divergence to fix only its existing owner. Compare the same baseline and candidate scenarios and report per-sample distributions and counts, not just averages. Retain good and bad attempts, exact diffs, first divergence, and why each hypothesis passed or failed.

Then:

- Add stable scenario/assertion IDs and an animation regression index for every human-accepted behavior. Link pinned source/build/run/journals and measured expected/actual values.
- Run evaluator mutations and a controlled behavior mutation: the matching runtime assertion must fail when aim/interpolation is deliberately disabled; restore and prove the final candidate passes.
- Prove the new `animation-regression-auto-gate`: the known-good candidate passes, while omitted suite run, stale report, and a controlled jitter/aim regression each block the candidate in the existing dev-loop promotion/integration path. No automatic protection may be claimed until this is implemented and demonstrated.
- Run relevant registered animation regressions and 240 FPS / 60 Hz workload checks on the pinned final candidate. Report PASS/FAIL/NOT TESTED separately.
- Gate 2: show the exact same pinned candidate for local walk/aim, idle feet, NPC and remote motion, and centered Juggernaut aim. Record the user's accepted/rejected feedback and remaining mismatch. Do not close the parent if a required row is untested or the user rejects the visible result.

## Build, run, and coordination rules

- Use the one shared checkout and branch. Do not create a worktree, lane, second dev-loop, or second builder.
- Read `AGENTS.md` build gates. For DLL compiler inputs, queue `build-note.py --changes ... --why ... --files ...` and request/receive approved build through `agent-coord.py build request --auto ...` before saving inputs. Use only the root dev-loop's approved request path. Never call a compiler, `build.py`, module worker, or `build_agent.py` directly.
- Current builds may be active from other tasks. Check `agent-coord sync`, `board`, edit leases, and dev-loop status; do not stop or overwrite another agent's work. A build finishing or compiling is not a reason to wait by timer or start a duplicate build.
- The root dev-loop is the sole runtime authority. Use a pinned isolated run where required and inspect its exact live journals. Record run/build IDs in the issue. Clean up only processes created by this task.
- Before edits, obey `agent-coord edit begin` for each shared file and coordinate overlap. Add evidence-backed findings to `issue-7c963343e9bf`; do not duplicate it or append status-only chatter.
- Final behavior claims require task proof records and current pinned artifact/run/journal identities. Build success alone is not behavior proof. Create and validate one final changelog for every repository-touching session.

## Suggested first activation commands

```powershell
python devscripts/agent-coord.py begin --agent animation-owner-evidence-map --issue issue-7c963343e9bf --task "Trace animation pose owners and capture baseline"
python devscripts/agent-coord.py sync --agent animation-owner-evidence-map
python devscripts/agent-coord.py board --agent animation-owner-evidence-map
python devscripts/agent-coord.py issue brief issue-7c963343e9bf --cold
python devscripts/evidence-watch.py list --json
python devscripts/dev-loop.py --status --json
```

After confirming dependencies and ownership, claim `animation-owner-evidence-map` using the current `agent-coord task claim` syntax. Continue only into the next unblocked child after recording its proof and updating the issue. If the agent's task request says only “make the arms smoother,” use this parent issue and handoff as full scope: diagnose, instrument, fix all proven actor paths, add regressions, implement the future candidate gate, then request human visual acceptance.

## Handoff file-change scope

This handoff session changes only `docs/handoffs/2026-12-13-animation-smoothness-handoff.md` and its final changelog. It does not edit source/spec, start or stop runtime processes, or claim animation proof. Any later implementation agent must inspect the live working tree and coordination board before editing because the checkout is shared and currently contains concurrent unrelated work.
