# 2026-12-09 Rocket League evidence-first fix prompt

## Task

- Task ID: codex-rl-evidence-prompt-20261209
- Session ID: session-e4045d9a5837
- Status: completed
- Scope: create a reusable agent prompt that ties Rocket League fixes to prior requests, current specifications, issues, runtime journals, and visible review.
- Branch: `codex/creative-studio`
- Base commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`
- Final commit: `efe18126ccb1e4bc3b987a2cda47040166220a5d`

## Requested behavior

The user asked for an evidence-referencing prompt for fixes to wall adhesion,
live wheel positioning experiments, ball correction snaps, and visual/presentation
requests (camera, ball trail, boost transparency), including tracing why requested
behavior did not become implemented/visible.

## Decision record

- Problem and evidence: earlier audit found explicit wheel reach/sweep and wall
  drive assist paths, historical ball corrections exceeding the current 0.25 m
  threshold, zero `vehicle.special_case` rows, and no current live process. Prior
  requests also include editable wheel positioning and camera/trail/boost visuals.
- Options considered:
  1. Return an untracked chat-only prompt — rejected because cold agents would
     lack the current specs, issue routing, and audit evidence.
  2. Put a reusable, copy-ready prompt in the routed workflow docs and link it
     from the Rocket League issue — chosen because the user requested an agent
     prompt and the document can travel with future work.
- Why chosen: this records the input-to-visible-output trace and separates
  source, build, runtime, visual, and creator acceptance without changing
  behavior specs or physics.
- Falsifiable check: every named request has an evidence trace row; each listed
  spec, screenshot contract, prior audit, and gravity-gun reference exists; the
  prompt requires exact run/build/journal/framebuffer evidence and explains the
  first failed handoff.
- Rollback: remove the added prompt and this changelog; no runtime or behavior
  state is changed.

## Specification alignment

- Current specifications: `docs/specs/vehicles/rocket-league-recovery-plan.md`,
  `docs/specs/vehicles/rocketsim-parity.md`,
  `docs/specs/vehicles/rl-freeplay-1to1.md`,
  `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`, and
  `docs/workflows/runtime-scenario-validation.md`.
- The prompt routes behavior values to those specs, keeps `rl_arena` as the
  proof map, requires owner-level diagnosis and live journals, and treats visual
  and human acceptance separately.
- No behavior specification or implementation was modified.

## Changed files

| File | Change | Reverse |
|---|---|---|
| `docs/workflows/rocket-league-evidence-fix-prompt.md` | Added copy-ready evidence-first investigation/fix prompt and audit references. | Delete the file. |
| `docs/changelog/2026-12-09/20261209_2010-rocket-league-evidence-first-fix-prompt.md` | Recorded this documentation session. | Delete the file. |

## Validation

- Confirmed all directly linked specification, workflow, screenshot, gravity-gun,
  and prior-audit paths exist.
- No build or gameplay runtime was started; this was documentation-only work.
- Changelog validation: `python devscripts/changelog.py --validate
  docs/changelog/2026-12-09/20261209_2010-rocket-league-evidence-first-fix-prompt.md`.
- `git status --short` was not used as a clean-tree claim because Git previously
  failed while entering submodule `external/libjuice` due to permission denied.
