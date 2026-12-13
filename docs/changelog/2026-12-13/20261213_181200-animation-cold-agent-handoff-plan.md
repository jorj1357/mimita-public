# Animation issue cold-agent and regression plan

## Task

- Date: 2026-12-13 (UTC)
- Primary issue: issue-7c963343e9bf
- Workflow issue: issue-0eb35083fb73
- Status: Issue plan expanded; implementation not started.

## Findings

- The workflow document docs/workflows/issue-intake-and-triage.md already defines intent, capability inventory, proof design, change plan, Gate 1 runtime proof, Gate 2 human acceptance and retrospective.
- The animation issue already contained a user quote, reproduction, acceptance, proof expectation, paths, two open tasks and prior attempts. The compact issue brief shows tasks and next action but omits their methods and dependency graph, so it is not yet the fully self-contained cold-start prompt desired.
- Current animation specification names pose interpolation, snap, tick-pair, arm oscillation/snap/stale-target contracts. Some diagnostics remain specified but unimplemented. Existing code/source map and runtime evidence are recorded in the issue's appended proposals.
- No source, config, spec, build or live game behavior was changed or tested in this session.

## Decision record

- Problem: A cold agent needs an ordered issue-local plan and must know that local prediction, NPC pose, and remote interpolation are separate paths. The parent must remain open when any required actor class or proof is untested, and future candidates need persistent regression checks.
- Options considered: treat the existing two open tasks as a complete handoff (rejected because they omit diagnostics, local/NPC/remote separation, mutation coverage and regression lock); create a new tracking system (rejected because the issue tracker and two-gate workflow already own this); add unowned child tasks and cold-start/closure proposals to the existing issues (chosen).
- Falsifiable check: a cold agent can identify the next unblocked task, exact source map, implementation gates, mutations, regression workload and remaining runtime proof from the issue/task records; the parent remains open if any required child proof is missing or stale.
- Residual: current issue brief --prompt omits child task methods/dependencies, and tracker closure does not yet demonstrate automatic proof enforcement/reopen-on-regression. These gaps are recorded on issue-0eb35083fb73.

## Changed work

Added five unowned child tasks to issue-7c963343e9bf and recorded methods/acceptance for them and existing aim/barrel tasks:

1. animation-owner-evidence-map
2. animation-pose-diagnostics
3. pose-aim-build-runtime-proof
4. physical-barrel-screen-target-alignment
5. animation-local-npc-remote-smoothness
6. animation-proof-regressions
7. animation-human-acceptance

Recorded dependencies in that order, linked the current user context ctx-a1724bc6767c to the animation and workflow issues, and appended the parent done/closure conditions. The tasks were released unowned for future claim; no implementation was assigned in this session.

The workflow issue now tracks cold-brief completeness, parent-child proof closure, regression suite execution and automatic regression reopening as capabilities to implement and verify.

## Validation and limits

- Verified the cold issue brief fields, task list, task methods/acceptance and the current issue prompt output.
- Changelog validation is required before completion.
- The issue is not behavior-ready for a one-pass fix until a pinned runtime reproduces the first divergence and missing diagnostics are implemented. No runtime or human acceptance is claimed.
