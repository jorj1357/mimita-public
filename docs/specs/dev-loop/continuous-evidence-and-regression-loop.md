# Continuous Evidence, Regression, and Human-Optional Workflow

Status: DRAFT — for review. No implementation is authorized by this draft.
Owner: development workflow. Companion specs are listed below.

## Purpose

Define a development loop that steadily:

1. reduces human actions that the human does not want to perform;
2. preserves useful knowledge from each investigation and fix;
3. turns verified behavior into regression checks that future candidates must pass;
4. gives AI better evidence and tools so it can diagnose and fix problems with less human explanation.

The human should be able to spend more time inventing, playing, and deciding what MiMITA should feel like. Agents should increasingly handle observation, issue preparation, reproduction, diagnosis, code/config changes, verification, and durable record keeping.

## Scope and boundaries

This spec connects existing workflow owners. It does not create a second build system, logger, issue tracker, replay system, or source of gameplay truth.

It covers:

- runtime error and regression detection;
- issue creation, routing, deduplication, and agent wake-up;
- evidence-backed diagnosis and repair;
- candidate verification using accumulated checks;
- durable knowledge links from original report through fix and regression test;
- measurement of unwanted human work and evidence-to-fix time;
- dashboard visibility into current issues, agents, builds, runs, checks, and blockers.

Gameplay specifications continue to own desired game behavior. This workflow spec must not invent a gameplay requirement where human intent is not yet clear.

## Evidence contract

| Evidence | Good result | Bad result |
|---|---|---|
| Observation identity | Every detected problem links to a run, process, build/config identity, journal or other artifact, and timestamp where available. | Evidence is unpinned, from an unknown process, or presented as fact when identity is uncertain. |
| Human report | Original wording is preserved; AI interpretations and corrections are appended with their evidence and history. | The interpretation replaces the quote or loses the report's provenance. |
| Issue routing | A confirmed failure creates or updates one relevant issue, with deduplication and links to related issues. | Duplicate issues multiply, a failure is silently dropped, or a plausible event is mislabeled as a confirmed bug. |
| Agent work | A wake request names the issue, next discriminating check, required evidence, and authority limits. | A wake claims the issue is fixed, starts unauthorized work, or wakes repeatedly without new evidence. |
| Candidate verification | Every required check reports PASS, FAIL, NOT TESTED, INCONCLUSIVE, or BLOCKED and names the exact artifact/workload. | Missing evidence is treated as a pass, old artifacts are used as proof, or an aggregate green hides an untested requirement. |
| Knowledge accumulation | A verified fix links the cause, evidence, change, regression check, and prior knowledge used. | A repeated bug is fixed without finding or recording its prior history. |
| Human effort | Each required human action is recorded with reason and category so repeated unwanted work can be delegated. | Human effort is guessed from memory or time is reduced by skipping needed human judgment. |

These are workflow-level outcomes. Existing canonical event names and records must be reused where possible. Any new event name must be checked against the canonical naming contract before implementation.

## Current state from repository inspection

The repository contains pieces of the desired loop, but the full end-to-end behavior is not yet demonstrated by this spec:

- `docs/specs/dev-loop/agent-self-improvement.md` requires agents to identify repeated manual work and evidence gaps and propose measurable improvements. It describes a rotating issue-review process.
- `docs/specs/dev-loop/agent-coordination.md` describes an independent issue review scheduled after work-session/time thresholds. The scheduler runs at coordination sync/work-end points; it is not a continuously running model watching all game events.
- `devscripts/evidence-watch.py` can discover MiMITA processes and inspect their journals. Its documented observer role is read-only; it does not itself diagnose every event or repair the game.
- `devscripts/invariant-watch.py` evaluates the configured invariant registry and can report invariant failures. The inspected registry covers selected network lifecycle conditions, not every game feature.
- The issue contract and attempt ledger preserve reports, evidence, attempts, builds, runs, and proof links. The dev-loop and isolated scenario paths can pin tests to artifacts.
- `devscripts/scenarios/` contains focused runtime scenarios. These are not one complete, automatically run regression suite for every mode and feature.
- `docs/specs/dev-loop/agent-proof-and-verification.md` separates build success from runtime proof and records stale/unproven proof.
- `docs/specs/dev-loop/quality-gates.md` says the agent quality gate is not currently trusted as a completion gate.
- `docs/specs/dev-loop/dashboard.md` defines a desired dashboard contract. The spec itself is not evidence that all requested dashboard views are implemented.

These statements describe repository docs and code presence, not proof that every path is currently operational. Each implementation phase must verify its real behavior.

## Existing owners and reuse map

| Responsibility | Existing owner to reuse | Existing role |
|---|---|---|
| Canonical build, launch, runtime and scenario orchestration | `devscripts/dev-loop.py` and `devscripts/dev_loop/` | Existing build/run authority and scenario execution surface. |
| Discover live game processes and map them to journals | `devscripts/evidence-watch.py`, especially `discover_processes`, `build_entry`, `tail_entry`, and `capture_entry` | Read-only live process and journal evidence. |
| Evaluate configured runtime invariants | `devscripts/invariant-watch.py`, especially `evaluate` and the invariant-specific `_check_*` functions; `config/invariants/` | Evaluate declared invariant predicates and report outcomes. |
| Preserve exact user reports, issue readiness, attempts, and proofs | `devscripts/agent_coord.py`; `docs/specs/dev-loop/agent-issue-contract.md` | Shared issue/knowledge records and append-only attempt history. |
| Wake an agent for eligible work | `devscripts/agent-wake.py`; coordination wake/scheduler path in `devscripts/agent_coord.py` | Durable, bounded agent activation. |
| Runtime behavior scenarios | `devscripts/scenarios/` and root dev-loop scenario runner | Reproducible, pinned exercise of selected game behavior. |
| Dashboard | `devscripts/dev_loop/gui.py` and `docs/specs/dev-loop/dashboard.md` | Existing dashboard implementation owner and desired contract. |
| Performance measurement | `docs/specs/performance/performance.md`, existing performance instrumentation and reports | Client frame and server tick requirements; exact collectors must be mapped during implementation review. |
| Agent workflow improvement | `docs/specs/dev-loop/agent-self-improvement.md` | Existing proposal, measurement, and review principles. |

Do not add a parallel owner if an existing one can be extended safely. If a named owner does not expose a needed capability, record the exact gap and evidence before proposing a new owner.

## Terms

- **Observation:** raw event, metric, screenshot/video/audio artifact, user report, or process/build record.
- **Interpretation:** an AI or human explanation of an observation. It is a claim, not raw evidence.
- **Knowledge record:** linked original report, interpretations, evidence, hypotheses, decisions, attempts, cause, fix, regression checks, and outcomes.
- **Candidate:** a specific executable/config/source identity proposed for acceptance.
- **Required check:** a check that the candidate must pass for the applicable acceptance level.
- **Human action:** an action a person had to perform, such as reproducing, explaining, deciding, reviewing, or approving.
- **Human judgment:** a choice that depends on intended gameplay, fun, aesthetics, risk appetite, or product direction.

## Desired workflow

1. **Observe:** collect live run journals and bounded measurements, or accept a spoken/written report.
2. **Preserve:** retain the exact report and evidence references. Append AI interpretations without overwriting earlier interpretations.
3. **Detect and classify:** compare observations against known invariants, approved behavior contracts, regression checks, and anomaly rules. State whether the finding is confirmed, suspected, or inconclusive.
4. **Route:** create/update one issue with the first incorrect or missing step, relevant owners, reproduction, evidence, acceptance, risk, and next discriminating check.
5. **Wake:** automatically wake an eligible agent for actionable, non-ambiguous work. Ask a human only for missing intent, risk/policy decisions, or human-visible acceptance.
6. **Investigate:** agent consults linked prior knowledge, reproduces the failure on the actual supported path, records a falsifiable hypothesis, and identifies the responsible owner.
7. **Repair:** agent changes code/config within its authority, preserving unrelated work and using the canonical build/run path.
8. **Verify:** run the new check plus all existing checks required for the changed owner and candidate acceptance tier. Pin every result to exact build, config, workload, and run.
9. **Challenge the check:** use a controlled negative case or mutation to show the check fails when the relevant behavior is broken and does not pass after its assertion is weakened.
10. **Accumulate:** after verified repair, link the causal explanation and the check into the durable knowledge record. Future issues should cite that record when applicable.
11. **Measure workflow:** record human actions, agent active/wait time, time to first useful evidence, time to verified fix, regressions, retries, and false alerts.
12. **Improve:** use those measurements to propose a workflow change. Do not silently alter shared authority or acceptance rules.

## Test and candidate gate model

One command or dashboard action should run the applicable test suite. It coordinates many focused checks; it is not one test that claims to cover the whole game.

The suite grows by verified behavior areas, including:

- client performance and authoritative server tick performance;
- networking lifecycle and multiplayer outcomes;
- NPC movement, objectives, and combat;
- vehicle/Rocket League controls, ball motion, and collisions;
- map loading and editor save/load/autosave;
- weapon input, projectile/contact/damage, and required meshes/assets;
- replay capture and export;
- menus, buttons, and other user-visible controls.

Each check declares its scope, setup, workload, required code-path evidence, expected and forbidden events, numeric predicates, artifact identity, run time, and whether visual/human acceptance is also required.

Checks run in practical layers:

1. fast isolated checks for pure logic, serialization, or tooling;
2. focused real-executable checks for changed behavior and its direct dependencies;
3. shared performance and lifecycle checks on the pinned candidate;
4. broad release suite for the accumulated required behavior matrix.

The exact cadence and which gates block a build, candidate acceptance, or release are open decisions. A candidate used to diagnose/fix a failing gate may be built and run, but must remain visibly blocked until its required checks pass. A PASS applies only to the stated workload and coverage; unvisited maps, actions, platforms, and modes remain NOT TESTED.

## Knowledge record requirements

For each solved issue, preserve and link:

- exact human quote and any later corrections;
- each AI interpretation, timestamp, evidence, and confidence;
- initial observation and pinned baseline run;
- issue ID, owner, source paths, and relevant specifications;
- hypotheses tried, including disproved and inconclusive attempts;
- first incorrect step and causal evidence, when found;
- fix identity and rollback path;
- regression check ID, its coverage, and mutation/negative-control result;
- candidate build/config/run identity and raw report paths;
- remaining uncertainty and human acceptance status;
- human actions required and why they were necessary.

Claims should cite these records by stable IDs/links. A new issue should include links to similar past failures and explain whether the prior cause/check applies.

## Automated issue response

The system should support rules that map a confirmed invariant or runtime error to an issue owner/category and wake condition. Rules must include:

- exact source event or metric predicate;
- required identity and evidence before action;
- deduplication key and update behavior;
- severity and routing target;
- confidence state and handling of missing evidence;
- wake retry/cooldown and pause controls;
- what the agent is allowed to inspect, edit, build, and verify;
- how the dashboard shows detected, queued, investigating, blocked, fixed, and regression-protected states.

Do not auto-create a new issue for every repeated log line. Group repeated observations under one issue while retaining counts and representative samples. Do not label an anomaly as a confirmed regression unless an approved check or owner review supports that conclusion.

## Human-optional work and autonomy

Track the human's unwanted work separately from valued work. Candidate categories include:

- bug reproduction and evidence gathering;
- repeating explanations or restoring lost context;
- issue writing and routing;
- test execution and result interpretation;
- manual code/config edits;
- reviewing proposed gameplay behavior;
- play for fun, exploration, and invention;
- product, aesthetic, or risk decisions.

For each human action, record the reason, whether evidence already existed, whether an agent could have done it, and the smallest safe change that would remove the future action. Report trends by category rather than claiming the human is “optional” from a single task.

Autonomy should increase when measured evidence supports it. A proposed autonomy level can let agents observe, draft issues, investigate, make reversible fixes, and validate candidates. Decisions about intended behavior, policy, shared build authority, release, or other high-impact boundaries must follow the confirmed authority rules. The precise autonomy levels and approval points remain open.

## Dashboard requirements

The dashboard should let a human quickly see:

- current priority issues and exact blockers;
- current agent activity, owner, next step, and wait reason;
- latest builds and candidate identities;
- required checks and their PASS/FAIL/NOT TESTED/INCONCLUSIVE/BLOCKED results;
- raw measurements and evidence links, not only a green/red summary;
- new detections, deduplication/routing decisions, and agent wake status;
- solved issues, lessons, regression checks added, and cited prior knowledge;
- human actions still needed and what caused them;
- the age of unreviewed high-priority failures and stale proofs.

Dashboard values must name their source and freshness. Unknown values remain visibly unknown.

## Metrics

Track these over comparable periods and task classes:

- human actions per issue, split by wanted and unwanted categories;
- share of investigation/fix/verification work completed by AI;
- time from first human observation to first pinned evidence;
- time from first evidence to verified fix;
- repeat-failure rate for previously solved issues;
- regression checks added and their exercised coverage;
- detection precision: confirmed actionable findings versus false/duplicate alerts;
- wake success, useful-work rate, retries, and blocked-for-human rate;
- candidate check time and release-suite time;
- stale proof and NOT TESTED coverage by feature/mode.

Do not optimize a metric by weakening acceptance, hiding failures, or transferring necessary human judgment into an unreviewed assumption.

## Failure modes and recovery

- **No matching live process:** record that live evidence is unavailable; do not invent a run or claim gameplay proof.
- **Journal is missing, rotated, or identity conflicts:** preserve available diagnostics and classify the result as BLOCKED or INCONCLUSIVE.
- **No approved behavior oracle:** gather evidence and ask for a decision; do not silently convert a guess into a permanent regression rule.
- **A test does not detect a controlled defect:** mark the test untrusted, create/update the test-strength issue, and do not treat its pass as protection.
- **A candidate fails existing tests:** keep it blocked, report the first failure and evidence, and route repair to the responsible owner.
- **Auto-wake unavailable or paused:** persist the pending work and show the reason; do not claim an agent investigated it.
- **Repeated or noisy event:** deduplicate/group it while preserving counts and evidence; tune only with a recorded false-positive/false-negative review.
- **Human decision required:** ask one precise question with evidence and options; continue independent work that does not depend on the answer.

## Acceptance

The workflow is accepted in stages, not by claiming the whole game is automatically reliable at once.

1. A human report can be preserved verbatim and linked to AI interpretations and corrections.
2. A pinned runtime observation can be linked to one correctly routed issue without losing provenance.
3. An eligible issue can wake an agent with enough linked context to investigate without the human restating it.
4. A verified fix adds or strengthens a behavior check and links the check to the issue and prior knowledge used.
5. A candidate report distinguishes code/build, runtime, behavior, performance, visual, and human acceptance claims.
6. A deliberately broken relevant behavior causes its check to fail; weakening that check is detected or invalidates the proof.
7. The dashboard shows the current issue, agent, candidate, check state, evidence, and human blocker without requiring manual log hunting.
8. Human-action and time metrics show whether unwanted work is decreasing without hiding necessary judgment.
9. For the first gameplay slice, use the explicitly selected mode/map/workload. Current candidate proposed by the user: Payload on Mimi to Pipes, with the 240 FPS client and 60 Hz server work proceeding separately. Exact map ID, NPC goals, and approved behavior criteria remain open.

## History and related knowledge

- Existing self-improvement, issue-contract, proof, live-observer, wake, dashboard, runtime-scenario, and performance specifications provide the reuse base listed above.
- The user wants knowledge accumulated and cited, unwanted human work measured and delegated over time, and checks to protect previously verified behavior as new behavior is added.
- The user's exact request for this spec remains in the conversation/shared user-context record. This draft summarizes the intent without replacing the original wording.
- No new implementation or runtime result is claimed by this draft.

## Open decisions for the human

1. Which human actions should agents be allowed to perform automatically after evidence identifies a failure: create issue, investigate, edit code/config, request a candidate build, or all of these within current authority?
2. Which actions should always remain yours, such as choosing priorities, judging fun/feel, approving behavior contracts, or declaring release-ready?
3. Should one-minute 240 FPS and 60 Hz checks run on every candidate build, every shared integration candidate, or only at named verification/release stages?
4. What is the first complete gameplay slice after the performance work: Payload NPCs on Mimi to Pipes, or another feature?
5. For Payload NPCs, what minimum observable outcomes define acceptable behavior: reaching the cart from high/low routes, attacking/defending, arrival rate, time-to-objective, or other measures?
6. Which automatic errors should create/update issues first: invariant failures, save/load failures, missing assets, networking/spawn failures, crashes, or performance regressions?
7. Where should the durable knowledge record be easiest to use: issue tracker, feature spec, dashboard, or linked records across all three?
8. How much test evidence is required before an agent may call a fix verified: runtime event proof, visible client evidence, mutation testing, repeated runs, or a combination by feature risk?
9. Should the dashboard show every test, or prioritize a short “what is broken / what is being fixed / what needs you” view with drill-down details?
10. What metric best represents success for reducing unwanted human work: fewer human actions per issue, fewer repeated explanations, lower human time, or a combined score?

## Review checklist

- `docs/specs/README.md`
- `docs/workflows/spec-first.md`
- `docs/specs/dev-loop/agent-self-improvement.md`
- `docs/specs/dev-loop/agent-issue-contract.md`
- `docs/specs/dev-loop/agent-proof-and-verification.md`
- `docs/specs/dev-loop/agent-coordination.md`
- `docs/specs/dev-loop/agent-wake.md`
- `docs/specs/dev-loop/live-evidence-observer.md`
- `docs/specs/dev-loop/dashboard.md`
- `docs/workflows/runtime-scenario-validation.md`
- `docs/specs/performance/performance.md`

## Migration phases

1. Resolve the open decisions and review this spec against existing owners. Do not implement a parallel tracker or test runner.
2. Map current checks and evidence sources by feature, owner, workload, runtime path, and candidate gate. Mark gaps as NOT TESTED.
3. Select one initial end-to-end slice and verify its current baseline using the real executable.
4. Connect one confirmed failure signal to evidence capture, issue routing, and bounded agent wake. Exercise success, duplicate, missing-evidence, paused-wake, and false-positive paths.
5. Connect candidate verification to the accumulated check manifest and visible dashboard results. Prove negative controls and test mutation detection.
6. Add more feature checks incrementally: Payload/NPC, networking, save/load/map editor, assets/weapons, replay, and other agreed priorities.
7. Measure human-action reduction and knowledge reuse. Adjust automation only when results show fewer unwanted human actions without worse false alerts, regressions, or hidden uncertainty.

Each phase needs its own issue, owner, acceptance evidence, rollback, and proof. This draft does not authorize code, authority, or release-policy changes.

## Decision log

### 2026-12-05 — Draft the connected evidence and regression loop

Decision: Treat reduced unwanted human work and accumulated, cited knowledge as the two top-level outcomes. Integrate existing observation, issue, wake, proof, dashboard, and test owners before adding new systems.

Rationale: The repository already has partial capabilities, while the user wants them connected into a repeatable detect → investigate → fix → verify → learn loop.

Evidence/context: Current conversation; stable coordination context ID not available in this draft.

Agreed by: Draft only; human review pending.
