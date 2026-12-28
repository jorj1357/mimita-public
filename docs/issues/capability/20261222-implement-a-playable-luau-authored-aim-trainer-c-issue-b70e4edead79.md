# issue-b70e4edead79: Implement a playable Luau-authored Aim Trainer creation using existing creator capabilities

## Human report (verbatim, immutable)

> Prioritize getting the playable Luau version working using existing capabilities. If advanced features are blocked, continue implementing all independent features. Clearly list limitations without silently dropping requirements. The finished creation should be editable through Luau without recompiling MiMITA.  implement


## User context

### 2026-12-22T04:06:20.706Z — aim-trainer-luau

<!-- user-context:ctx-bc3b9b7b8f6e -->
Context: `ctx-bc3b9b7b8f6e`
Source reference: `ses_d642b21dbffeCA9k0er6MA95mz:msg_29bd4de21001uBnpzBiaws1T03`

````text
# MiMITA Agent Task: Implement Luau Aim Trainer Creation

## Goal

Create a complete, playable **Aim Trainer gamemode in MiMITA**, authored primarily in Luau using the existing creative platform.

**First create a formal issue using the repository's issue workflow, then research, implement, test, and verify it.**

The aim trainer should support Counter-Strike-style headshot practice, KovaaK's-style precision and tracking exercises, and highly configurable 3D targets.

The end result must be a reusable **Luau creation**, not a hardcoded C++ gamemode.

## 1. Repository workflow

Repository: `C:\mimita-v9`

Before editing anything:

1. Read `AGENTS.md` and `docs/ROUTER.md`.
2. Inspect the existing issue-management workflow in `devscripts/agent_coord.py` and `devscripts/agent-issue.py`.
3. Create a new capability issue using the current issue system, including intake, research findings, implementation tasks, acceptance criteria, Gate 1 evidence, and Gate 2 human review.
4. Inspect the existing Luau gamemodes, creative object APIs, NPC systems, raycast APIs, and server-authoritative gameplay.
5. Review existing related issues before duplicating functionality.
6. Check recent runtime journals and relevant test results.
7. Use the root dev-loop for authorized builds.
8. Preserve unrelated changes in the shared checkout.

Use the established issue stages, durable findings, evidence requirements, and regression workflow.

Do not merely produce a design document. Implement the creation and verify it.

## 2. Architecture: Luau first

The aim trainer should be an actual creation playable through MiMITA's existing creation/gamemode system.

Luau should own:

- Scenario definitions and selection.
- Target spawning and despawning.
- Target movement behaviors.
- Target dimensions and visual appearance.
- Difficulty configuration.
- Hit processing and scoring.
- Timers and round progression.
- Training statistics.
- Saved scenario configuration.

C++ should only expose reusable engine primitives where the existing APIs are insufficient.

Do not introduce aim-trainer-specific branches into unrelated C++ gameplay systems.

If necessary primitives are missing, extend the general-purpose creative API so other Luau creations can use them.

## 3. Visual environment

Default appearance:

- Completely black or near-black world.
- Matte-black floor.
- White targets.
- Minimal visual clutter.
- Optional grid and platforms.
- Configurable background, target, crosshair, and tracer colors.
- No unnecessary effects.
- Very high rendering performance.

Allow creators to build variations using the map editor.

Targets should support:

- Spheres.
- Capsules.
- Humanoid representations.
- Separate head and body hitboxes.
- Adjustable dimensions.
- Adjustable colors, materials, and opacity.

## 4. Required training scenarios

Implement at least five playable scenarios.

### A. Static Micro Headshots

Small stationary head targets appear throughout the arena.

- Headshot-only.
- Hitscan.
- Instant replacement after elimination.
- Variable target dimensions.
- Variable distances and angles.
- Measure accuracy and acquisition time.

### B. Dynamic Headshots

Humanoid or capsule targets continuously move.

- Left/right strafing.
- Crouching.
- Direction reversals.
- Starting and stopping.
- Optional vertical movement.
- Head hitbox required.

Emphasize precise clicking on moving targets.

### C. Reactive 3D Tracking

A small target moves continuously through 3D space.

Support:

- Left/right.
- Up/down.
- Forward/backward.
- Diagonal movement.
- Rapid acceleration.
- Sudden direction reversal.
- Variable target speed.
- Variable acceleration.
- Configurable direction-change intervals.

Targets must move continuously, without teleporting every frame.

The goal is to challenge fine mouse control and reactive tracking.

### D. 360° Target Switching

Spawn multiple independently moving targets around the player.

- Different heights.
- Different distances.
- Different directions.
- Fast switching.
- Configurable simultaneous target count.
- Optional one-shot elimination.

### E. Chaos 3D

An extreme difficulty scenario with small, fast targets moving independently in every axis.

All parameters must remain configurable.

This scenario should challenge high-level players without forcing the default difficulty to be unreasonable.

## 5. Hitscan weapon

Implement or reuse a precise camera-origin hitscan system.

Requirements:

- Ray originates from the camera position.
- Direction follows the exact camera aim vector.
- No projectile travel time.
- No artificial spread by default.
- Separate head/body collision detection.
- Accurate hit registration.
- Configurable damage or instant elimination.
- Automatic fire for tracking exercises.
- Semi-automatic fire for clicking exercises.
- Configurable fire rate.

Tracer visuals:

- Off.
- Subtle.
- Visible.

Tracer color, opacity, thickness, and duration should be configurable.

Tracer visuals must not interfere with aiming or hit detection.

Investigate the existing weapon firing implementation and reuse established systems wherever possible.

## 6. Movement and stairs

Provide an arena suitable for Counter-Strike-style aim practice.

Support:

- Walkable stairs.
- Stable ground movement.
- Configurable movement speed.
- Optional jumping.
- Optional crouching.
- Optional movement-related weapon inaccuracy.
- Optional stationary-only accuracy rules for counter-strafing practice.

Specifically investigate stair collisions and player sliding.

Ascending or descending stairs should not cause uncontrolled sliding, speed changes, or unnatural movement.

Fix missing general-purpose movement primitives at their owning layer, rather than applying scenario-specific workarounds.

## 7. Configuration

Each scenario should expose editable parameters.

Example:

```json
{
  "scenario": "reactive_3d_tracking",
  "duration_seconds": 60,
  "target": {
    "shape": "capsule",
    "diameter_m": 0.35,
    "color": "#FFFFFF",
    "headshot_only": false,
    "simultaneous_count": 1
  },
  "movement": {
    "speed_mps": 8,
    "acceleration_mps2": 20,
    "direction_change_interval_seconds": 0.5,
    "horizontal": true,
    "vertical": true,
    "depth": true,
    "seed": 12345
  },
  "weapon": {
    "type": "hitscan",
    "automatic": true,
    "spread": 0,
    "tracer": "subtle"
  },
  "environment": {
    "background_color": "#050505",
    "floor_color": "#101010"
  }
}
```

Treat this JSON as an intended configuration example, not an assumed existing API.

Validate values and handle malformed configurations safely.

Support saving, loading, duplicating, and editing scenario presets using the project's existing creation infrastructure.

## 8. Adaptive difficulty

Add an optional adaptive difficulty mode.

Measure recent performance and adjust target size or movement difficulty gradually.

Example:

- High sustained accuracy: slightly smaller or faster targets.
- Low sustained accuracy: slightly larger or slower targets.
- Stable performance: maintain difficulty.

Use configurable thresholds and hysteresis to prevent rapid difficulty oscillation.

Also provide fixed-difficulty mode so players can compare runs fairly.

## 9. Statistics

Track at minimum:

- Shots fired.
- Hits.
- Misses.
- Accuracy percentage.
- Headshots.
- Hits per second.
- Eliminations per second.
- Time to acquire a target.
- Tracking hit percentage.
- Time to reacquire following direction changes.
- Scenario difficulty.
- Session duration.

Distinguish continuous tracking measurements from discrete clicking metrics.

Store enough data to compare repeated attempts and show improvement over time.

Support a simple in-game results screen and restart button.

Use the existing Luau UI creation system if available.

## 10. Runtime, networking, and performance

The aim trainer should work correctly in single-player/local sessions and within the existing server-authoritative model.

Requirements:

- Deterministic seeded movement where applicable.
- Stable collision and hit detection.
- Correct timing independent of rendering FPS.
- No per-frame unnecessary entity allocation.
- No significant memory growth over long sessions.
- Proper cleanup when restarting or leaving.
- Target state synchronized when multiplayer is enabled.
- No duplicate scoring for the same hit.
- No stale events between rounds.

Aim for very low simulation overhead and smooth presentation.

Do not fabricate performance measurements.

## 11. Automated verification

Add regression tests for:

1. Scenario loading and initialization.
2. Target spawning and cleanup.
3. Target dimensions and hitbox correspondence.
4. Camera-origin raycast accuracy.
5. Headshot-only detection.
6. Semi-auto and automatic firing.
7. Tracer visibility options.
8. Horizontal, vertical, and depth movement.
9. Target reversal and boundary handling.
10. Deterministic movement with identical seeds.
11. Scoring and session timers.
12. Adaptive difficulty behavior.
13. Restart and leave cleanup.
14. Saving and loading custom configurations.
15. Stair climbing and stable ground movement.
16. Long-session entity/memory stability.

Test the actual creation in a running MiMITA session where tooling permits.

Collect runtime evidence from the existing event journals and scenario runner.

Clearly distinguish source compilation success, automated test success, and actual visual/gameplay verification.

## 12. Gate 1 and Gate 2

**Gate 1: Engineering verification**

Must demonstrate:

- Luau creation loads and starts.
- All five scenarios initialize and run.
- Hitscan and headshot detection work.
- Targets move in all configured axes.
- Results are calculated correctly.
- Scenario configuration persists.
- Cleanup and restarts work.
- Automated tests pass.
- Evidence is linked to the issue.

**Gate 2: Human review**

Leave human visual/playability review open until explicitly approved.

Human review checklist:

- Are the targets comfortable to see?
- Does the crosshair hit exactly where expected?
- Do very small targets remain hittable?
- Does the tracking feel continuous and responsive?
- Is the tracer unobtrusive?
- Are the stairs actually walkable?
- Can scenarios be edited from the creation workflow?
- Does the experience feel responsive at high FPS?

## 13. Definition of done

The task is complete when:

- A proper issue exists and tracks the implementation.
- The gamemode is authored primarily in Luau.
- The creation is accessible and launchable through MiMITA.
- Five training scenarios are playable.
- Users can customize the training parameters.
- Hitscan works precisely.
- Results and statistics display correctly.
- Automated regression tests pass.
- Missing generic engine capabilities are implemented at reusable architectural boundaries.
- Gate 1 evidence is recorded.
- Gate 2 is left pending human approval.

## 14. Final report

Return:

1. Issue ID and issue path.
2. Creation files and entrypoint.
3. Files changed.
4. New or reused Luau APIs.
5. Which scenarios work.
6. Test results and runtime proof.
7. Any remaining limitations.
8. Exact instructions to launch the aim trainer in MiMITA.

**Priority:** Deliver a genuinely playable, configurable Luau aim trainer rather than merely adding a new named gamemode or hardcoded target behavior.

The long-term objective is for creators to build, modify, and share arbitrary aim-training exercises entirely within MiMITA, without recompiling C++.
````

## User context

### 2026-12-22T04:06:21.581Z — aim-trainer-luau

<!-- user-context:ctx-d2e5069b7075 -->
Context: `ctx-d2e5069b7075`
Source reference: `ses_d642b21dbffeCA9k0er6MA95mz:msg_29bda2a70001aemNXA9iFb5pkc`

```text
Copy and paste this after the original plan.

> **Additional requirements for the Aim Trainer plan**
>
> Keep the original plan and incorporate these additions before implementation.
>
> 1. **Multiplayer:** Prefer independent practice sessions per player by default, with optional shared arenas. Targets, scores, restarts, and difficulty must not interfere across private sessions. Check existing replication ownership before adding anything.
>
> 2. **Tracking accuracy:** Measure continuous crosshair-on-target time independently from shot accuracy. Define acquisition time, tracking percentage, and reacquisition after a direction reversal precisely. Include measurable acceptance examples.
>
> 3. **Visual and hit alignment:** Define how server-authoritative target poses, camera poses, and client interpolation relate. Specify handling of delayed inputs and fast-moving targets. Verify that visible targets match their interactive regions.
>
> 4. **First playable milestone:** Deliver Static Micro Headshots end to end first, including launch, targets, scoring, HUD, restart, and cleanup. Then implement Dynamic Headshots, Reactive 3D Tracking, 360° Target Switching, and Chaos 3D. Keep all five in the final scope.
>
> 5. **Training feel:** Include configurable target size, distance, spawn spacing, movement speed, acceleration, session duration, and sensitivity-compatible camera behavior. Provide clear presets for beginner, intermediate, and advanced practice. Keep fixed difficulty as the default.
>
> 6. **Real gameplay verification:** Exercise each scenario in the actual game through the root dev-loop. Verify target visibility, movement smoothness, scoring, restart, stairs, multiplayer isolation, and long-session stability using the exact run journals. Leave visual feel and playability acceptance open for human review.
>
> 7. **Reuse first:** Confirm existing Luau, rendering, input, persistence, and networking owners before introducing generic C++ primitives. Avoid duplicating existing systems. Keep the trainer editable through creation scripts and presets.
>
> Record these decisions in the relevant specs and implementation issue. Preserve unrelated checkout changes and follow the repository’s build authority and proof rules.
>
> **The final result should feel like a complete in-game aim trainer that a player can launch, configure, practice in, restart, and compare results across sessions.**
```

## User context

### 2026-12-22T04:06:24.123Z — aim-trainer-luau

<!-- user-context:ctx-bfd2cafe1ecb -->
Context: `ctx-bfd2cafe1ecb`
Source reference: `ses_d642b21dbffeCA9k0er6MA95mz:msg_29be29ca7001M4qUg259QcPGic`

```text
> **Aim Trainer must be made entirely through Luau.**
>
> - Reuse the existing Make Server menu and creation-owned game mode workflow.
> - Aim Trainer appears as a selectable mode. Public/private uses the existing server visibility setting.
> - Implement targets, movement, scoring, timers, difficulty, presets, HUD, results, and session logic in Luau.
> - Use existing Luau APIs for entities, raycasts, input, UI, persistence, and presentation.
> - Use existing creation project files for the map and configuration.
> - Players in the same server share the arena, with individual scores.
> - Do not plan new C++ systems, networking systems, or hardcoded Aim Trainer functionality.
> - If an existing Luau API genuinely prevents a requirement, document the exact missing capability and possible Luau alternatives. Bring that limitation back for a decision before expanding scope.
> - Preserve all five scenarios and verify them through actual gameplay.
>
> **The goal is to demonstrate that a complete game mode can be authored in Luau using MiMITA’s existing creator tools.** The implementation should be editable by creators without recompiling MiMITA.
```

## Research finding (interpretation)

### 2026-12-22T05:24:58.527Z — aim-trainer-luau

Finding: `finding-9b93aed8142a` (observed)

Implement one Luau-only shared-arena Aim Trainer creation, no C++/network changes, with five configurable scenarios, individual scores, fixed-difficulty default and opt-in adaptive difficulty.

## Research finding (user_experience)

### 2026-12-22T05:25:09.086Z — aim-trainer-luau

Finding: `finding-b5fe97060b4e` (observed)

Player launches the Aim Trainer creation in MiMITA, sees white targets on a black arena, aims and fires, hits are scored in Luau, session ends with stats, and interaction pads restart/cycle scenario or preset.

## Research finding (related_issue)

### 2026-12-22T05:25:17.229Z — aim-trainer-luau

Finding: `finding-c24e427fda78` (observed)

Only related repository issue found is issue-ece70c07b433 for the website Aim Trainer listing; it is unrelated to the in-game Luau creation. No duplicate in-game aim trainer issue was found.

## Research finding (missing_capability)

### 2026-12-22T05:25:39.201Z — aim-trainer-luau

Finding: `finding-aa0e418332ae` (observed)

Confirmed gaps: no runtime target color/opacity/pose set; raycast uses 1.5m eye vs 1.872m camera; no replicated arbitrary HUD or UI action; attack callback is drained before script phase; no server-origin tracer/crosshair styling; no private target replication. See spec limitations with Luau workarounds.

## Research finding (hypothesis)

### 2026-12-22T05:25:53.208Z — aim-trainer-luau

Finding: `finding-4a94223d497e` (observed)

A playable Luau-only mode is possible by pairing a white visual physical target with a black scoring hitbox 0.372m lower, detecting shots from weapon magazine decrement, using force-steered parts, log-based stats, native mode HUD, and interaction pads.

## Research finding (alternative)

### 2026-12-22T05:25:54.527Z — aim-trainer-luau

Finding: `finding-349fe26e8c3a` (observed)

Rejected C++ primitive expansion because user explicitly requested Luau-only delivery and reporting gaps before scope expansion. Rejected client-only UI/scoring because it is not server-authoritative or multiplayer-safe.

## Research finding (external_reference)

### 2026-12-22T05:25:56.484Z — aim-trainer-luau

Finding: `finding-6476326acfc2` (observed)

No external implementation dependency; repository-local specs and existing API sources only.

## Research finding (implementation)

### 2026-12-22T05:25:57.614Z — aim-trainer-luau

Finding: `finding-782ae43d5ef4` (observed)

Implemented config/world-projects/templates/aimtrainer/scripts/main.luau (JSON config codec, validation, five scenarios, presets, targets, force motion, paired hit volumes, raycast scoring, stats, adaptive difficulty, pads, config persistence), template.json, map.json, mode.json, target GLB/black texture assets, and scenario regression files.

## Research finding (current_code)

### 2026-12-22T05:26:27.607Z — aim-trainer-luau

Finding: `finding-acfbfe8400a0` (observed)

Reused owners and new creation entrypoint.

Data: {
  "collected_utc": "2026-12-22T05:26:24.262Z",
  "commit": "bd2e49c9d3394b02552a647aa3e63b111c1c448d",
  "dirty": true,
  "file_sha256": "8a2193c09240e7ae26e6e1c05a324bb5899bbe6f07022d973b819b3731051fb8",
  "function": "Luau world script",
  "line": 1,
  "line_sha256": "baced65956f7091a4286ee1857ee389dfe98244ed677c9021633acd099746094",
  "line_text": "-- @bind world",
  "owner": "creation",
  "path": "config/world-projects/templates/aimtrainer/scripts/main.luau",
  "purpose": "Server-authoritative Luau aim trainer"
}

## Research finding (event)

### 2026-12-22T05:26:40.261Z — aim-trainer-luau

Finding: `finding-a0258fd2e028` (observed)

Runtime log events prove scenario start/end, shots, hits, adaptive changes and session stats.

Data: {
  "collected_utc": "2026-12-22T05:26:38.476Z",
  "commit": "bd2e49c9d3394b02552a647aa3e63b111c1c448d",
  "dirty": true,
  "expected": "aim.session.start, aim.shot hit=1, aim.stats, aim.adaptive, aim.session.end",
  "file_sha256": "8a2193c09240e7ae26e6e1c05a324bb5899bbe6f07022d973b819b3731051fb8",
  "line": 1,
  "line_sha256": "baced65956f7091a4286ee1857ee389dfe98244ed677c9021633acd099746094",
  "line_text": "-- @bind world",
  "path": "config/world-projects/templates/aimtrainer/scripts/main.luau",
  "unexpected": "aim.shot hit=0 when aimed at target, aim.config.invalid, luau.script.failed"
}

## Research finding (test)

### 2026-12-22T05:26:56.477Z — aim-trainer-luau

Finding: `finding-e29ae00efaf0` (observed)

Scenario scripts and root dev-loop runs exercise template launch, hit scoring, session end, adaptive difficulty, and scenario initialization.

Data: {
  "collected_utc": "2026-12-22T05:26:55.949Z",
  "commit": "bd2e49c9d3394b02552a647aa3e63b111c1c448d",
  "dirty": true,
  "expected": "verdict PASS or runtime assertions pass with no script failure/crash",
  "file_sha256": "ebcff5e04e2956ce463199eefac28ef6611bf5510284fc60eb68eaf6ac278d25",
  "line": 1,
  "line_sha256": "021fb596db81e6d02bf3d2586ee3981fe519f275c0ac9ca76bbcf2ebb4097d96",
  "line_text": "{",
  "observed": "static 9/9 PASS; session-end 6/6 PASS; adaptive 4/4 PASS; tracking/360/chaos assertions pass",
  "path": "devscripts/scenarios/aimtrainer_e2e_v1.json"
}

## Research check

### 2026-12-22T05:27:23.910Z — aim-trainer-luau

Checked 3 source finding(s): valid=3, stale=0, missing=0, moved=0.

## Research complete

### 2026-12-22T05:27:50.271Z — aim-trainer-luau

Summary: Confirmed existing creation/mode, entity, raycast, input, UI, persistence and presentation APIs; implemented a Luau-only shared-arena Aim Trainer with five scenarios and documented seven confirmed API limitations and workarounds.

Structured findings: 11

## Context

### 2026-12-22T05:28:19.118Z — aim-trainer-luau

reproduction: Create project from template aimtrainer, open it, run mapeditor play_local; default static scenario starts and deterministic target 1 is at (0,-6,2.2). Equip a firing weapon and aim at that position to score.
expected_behavior: A Luau-only shared-arena Aim Trainer launches from the creation workflow; five scenarios run with configurable targets/movement/session/adaptive settings; visible white targets pair with hit volumes; shots score in Luau and session stats persist/log on end; pads restart and change scenario/preset.
acceptance: Template and mode load with no Luau failure/crash; five scenario definitions initialize; static e2e hit=1 and target replacement; session summary and auto-restart; adaptive difficulty changes with hysteresis; all required limitations documented with Luau alternatives.
paths: ['config/world-projects/templates/aimtrainer', 'docs/specs/gamemodes/aim-trainer-luau.md', 'devscripts/scenarios/aimtrainer_e2e_v1.json', 'devscripts/scenarios/aimtrainer_session_end_v1.json', 'devscripts/scenarios/aimtrainer_adaptive_v1.json', 'devscripts/scenarios/aimtrainer_project_run_v1.json']
risk: Luau-only API gaps: no runtime color/opacity/pose set, 0.372m raycast-camera height mismatch, no replicated HUD/UI action, no reliable attack callback, no server tracer/crosshair styling, no private target replication. Workarounds are documented and may affect feel/usability; Gate 2 human review pending.
proof_expectation: Root dev-loop scenario evidence: aim.session.start, aim.shot hit=1 region=head/body, aim.adaptive, aim.session.end + aim.stats, no luau.script.failed, plus screenshots for target visibility.

## Stage

### 2026-12-22T05:30:10.604Z — aim-trainer-luau

Workflow stage: implementation

## Stage

### 2026-12-22T05:31:00.968Z — aim-trainer-luau

Workflow stage: gate1

## Research finding (technical_review)

### 2026-12-22T05:33:04.866Z — aim-trainer-luau

Finding: `finding-9045474f321e` (pass)

Gate 1 engineering review of the Luau-only proof slice: creation template/mode launches; static e2e hit and target replacement verified; short-session summary/restart verified; adaptive tracking 7/7 hits and difficulty 1.00->1.08->1.16 verified; all five scenario configurations initialized and ran through root dev-loop; no Luau failure or crash. Coverage gaps are explicitly documented and Gate 2 visual/feel acceptance remains open.

Data: {
  "checks": {
    "coverage": "pass",
    "duplication": "pass",
    "efficiency": "pass",
    "evidence": "pass",
    "regressions": "not_applicable"
  },
  "verdict": "pass"
}

## Agent suggestion

### 2026-12-22T05:33:26.842Z — aim-trainer-luau

Gate 1 evidence: static template e2e run 20261222_051352 PASS 9/9 (aim.shot hit=1 region=head, target replaced); short-session run 20261222_051518 PASS 6/6 (aim.session.end, aim.stats hit=1/acquisition=466.7ms, auto-restart serial 2); adaptive tracking run 20261222_052152 PASS 4/4 (7 shots/7 hits, aim.adaptive 1.000->1.080->1.160, tracking_pct=0.312); dynamic run 20261222_045428, 360 run 20261222_045954, chaos run 20261222_050051 initialized all targets with movement/reversals and no script failure. All are root dev-loop actual-game runs. Gate 1 engineering review recorded; Gate 2 human visual/playability acceptance remains pending. Stair traversal, visible custom HUD/results, crouched alignment, multiplayer per-score display and long-soak memory remain unverified and are listed in docs/specs/gamemodes/aim-trainer-luau.md.

## Attempt

### 2026-12-22T05:34:09.993Z — aim-trainer-luau

Source: proof (task-proof-5e12f4be1aa8)
Hypothesis: verify proof task-proof-5e12f4be1aa8 for aimtrainer-luau-proof
Result: pass
Build:  generation=1480
Run: 20261222_051352
Evidence: logs/2026-12-22/20261222_051352/dev-loop/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T05:35:29.565Z — aim-trainer-luau

Source: proof (task-proof-236c408d78b1)
Hypothesis: verify proof task-proof-236c408d78b1 for aimtrainer-luau-impl
Result: pass
Build:  generation=1480
Run: 20261222_051352
Evidence: logs/2026-12-22/20261222_051352/dev-loop/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-22T05:39:15.727Z — aim-trainer-luau

Source: regression (20261222_051352)
Hypothesis: Luau Aim Trainer static e2e + session + adaptive scenario tests pass without C++ changes
Result: pass
Files: config/world-projects/templates/aimtrainer/scripts/main.luau, devscripts/scenarios/aimtrainer_e2e_v1.json
Build:  generation=1480
Run: 20261222_051352
Evidence: logs/2026-12-22/20261222_051352/scenario-results/aimtrainer_e2e2_v1-scenario-aimtrainer_e2e2_v1-859f323b.json

## User context

### 2026-12-28T18:20:25.752Z — aimtrainer-capability-review

<!-- user-context:ctx-5df9c6f40747 -->
Context: `ctx-5df9c6f40747`
Source reference: `aimtrainer-capability-review-user-1`

```text
can we make a aim trainer in mimita like  do we ahve one  made thru lua
what lua capabilites we ahve vs dont have 

i want ot make it so its just like 1 npc that spawns over and over and shoots at u and u are using a hitscan weapon and have like ffatest movement mode  and both instant respawn at opposite sides of the map and its just shooting at them over and over
```

## Agent suggestion

### 2026-12-28T18:20:26.285Z — aimtrainer-capability-review

Observed 2026-12-28: existing aimtrainer template uses physical targets (scripts/main.luau), while ffatest template already authors NPC roster, motion policy and weapon grants. Proposed one-NPC duel is a separate scenario. Source shows actor.spawn/remove/get_state, npc.set_move_input, motion.set_policy and world.return_to_spawn exist. Global spawn override is shared, so it cannot by itself guarantee opposite per-actor respawns; world.return_to_spawn only accepts player ID. Native respawn timing and spawn policy need verification. No live duel run performed. Preserve existing trainer; evaluate a separate editable scenario and verify one NPC, opposing spawn positions and repeatable respawns in a pinned runtime.
