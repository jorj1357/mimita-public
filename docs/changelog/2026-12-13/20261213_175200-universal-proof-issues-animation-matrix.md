# Universal proof-ready issues and animation evidence proposal

## Task

- Date: 2026-12-13 (UTC)
- Issue records: issue-0eb35083fb73 (universal issue workflow); issue-7c963343e9bf (animation quality and Juggernaut aim)
- Status: Proposals recorded; no implementation started.

## Evidence

- Existing issue-intake workflow already has proof design, runtime Gate 1, human Gate 2, mutation and retrospective stages.
- Scenario evaluator contract supports stable assertion IDs, ordered event traces, captured identity links, causal links, experiment-scoped setup exclusion, expected/actual values, tolerance and exact record references.
- Current animation sources inspected: Player::updateProceduralAnimation in src/entities/player-animation.cpp:349; aim-gate/composition logic around 1754-1842; anim.pose.aim logging around 2086-2197; player render interpolation in src/entities/player-render.cpp:84-132; network pose updates in src/network/multiplayer-interpolation.cpp around 1462-1466.
- Existing animation specification contains numeric contracts for pose snap, tick-pair equality, arm-step/oscillation and camera-facing residual/pivot movement. Several diagnostic events are specified but not yet implemented. Runtime sample is gated to one selected actor at one hertz.
- Prior Juggernaut inspection found no live player run and a stale published artifact; no runtime behavior is claimed in this session.

## Decision record

- Problem: Issues need requirement-by-requirement evidence provenance, reproduction commands, causal event traces, assertions, mutation checks, regression results and explicit unknowns; the animation issue also needs coverage beyond one Juggernaut case.
- Options considered: create another runner/database (rejected because existing issue and scenario owners already exist); add detailed proof/readiness proposals to existing issues (chosen, reusing current workflow and evaluator).
- Rationale: preserve one issue system and make each missing event or test capability a visible prerequisite.
- Falsifiable check: a future issue cannot be implementation-ready without an applicable proof matrix or explicit reasoned exemption; the Juggernaut runtime predicate fails on missing/mismatched/reordered evidence and on a controlled game-level aim mutation, then passes on the restored candidate.
- Scope: proposals only; no gameplay requirements or tuning changed.

## Changed work

- Appended a reusable proof-readiness field contract to issue-0eb35083fb73, including source/field provenance, exact commands, IDs/order, predicate units, mutations, regression and performance reporting.
- Appended an animation scenario/assertion matrix to issue-7c963343e9bf for local player, NPC and remote actor smoothness, fast arm rotation, pose interpolation, and Juggernaut weapon alignment.
- Current instrumentation gaps and NOT TESTED state are explicitly distinguished from requirements and proposed events.

## Validation and limits

- Read the existing workflow, scenario-evaluator contract, animation specification and relevant source call sites.
- No tests, build, live game run or human visual acceptance were performed in this session; the proposals are not proof that the behavior works.
- Universal all-feature regression command/readiness enforcement is not currently demonstrated; issue records it as automation work to track.
