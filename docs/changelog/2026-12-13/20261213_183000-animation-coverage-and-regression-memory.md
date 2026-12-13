# Animation-wide coverage and regression memory

## Task

- Date: 2026-12-13 (UTC)
- Animation issue: issue-7c963343e9bf
- Workflow issue: issue-0eb35083fb73
- Status: Parent scope and future regression work expanded; no implementation claimed.

## Evidence

- The current animation regression directory contains one record: docs/regressions/animations/pose-jitter-REG-2026-11-30.md. It is an open investigation, not a passed regression test.
- The animation specification defines pose interpolation and arm stability events, including anim.pose.* and anim.arm.* events. Search found these missing diagnostic emitters in game source, so absence of a bad event cannot prove smoothness yet.
- Existing issue-1510df0047db covers the client/server pose-jitter investigation. The broader issue now explicitly includes supported human/NPC and local/remote animation paths.
- The user reports mace/chainsaw animations appear smooth while character animation does not; this is recorded as a user-reported positive control pending measured comparison.

## Decision record

- Problem: The user wants smooth animation and aim across supported human and NPC actors, and wants accepted behavior to stay protected after later edits.
- Options considered: claim one fix guarantees no jitter everywhere (rejected because finite scenarios cannot prove unseen actors/modes/workloads); leave the current single regression history as protection (rejected because it is not an executable suite); expand the animation issue into a supported-actor test matrix and persistent regression/knowledge task (chosen).
- Rationale: scope can be measurable and extensible: each supported actor/presentation path gets a regression row, and new paths add rows.
- Falsifiable check: required scenario matrix emits valid samples for every declared actor path; its specified snap/oscillation/tick-pair assertions pass on the pinned candidate and fail under a controlled behavior mutation; the restored candidate passes again. Future animation-owner candidates run the registered matrix.
- Residual: auto-selection, execution, candidate blocking and issue reopening are not implemented by this session.

## Changed work

- Appended the overall-animation scope and current regression coverage gap to issue-7c963343e9bf.
- Added unowned tasks animation-actor-coverage-suite and animation-knowledge-regression-lock with acceptance, methods and dependencies.
- Appended cross-feature regression-memory and candidate-suite proposal to issue-0eb35083fb73.
- Linked user context ctx-ad1d590377a7 to the animation and workflow issues.
- No source, spec, scenario, regression record, or runtime behavior changed.

## Validation and limits

- Verified current issue/task records and searched the animation regression folder, animation specs and scenario paths.
- No gameplay tests, build or live run were performed.
- Changelog validation is required before completion.
