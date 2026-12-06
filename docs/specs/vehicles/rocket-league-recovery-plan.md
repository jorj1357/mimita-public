// 2026-12-02
/* purpose
* give agents one persistent entrypoint for investigating and fixing the current Rocket League vehicle problems
* define an evidence-first, human-reviewed sequence that avoids stacking unrelated physics changes
* route behavioral details to the authoritative RocketSim parity specification
* this file DOES NOT replace the RocketSim parity or Vehicle Arena behavior contracts
* this file DOES NOT choose unreviewed physics constants, collision architecture, or network authority
* this file DOES NOT claim current runtime proof or authorize implementation while this draft is unresolved
*/

# Rocket League vehicle recovery plan

**Status:** DRAFT — creator decisions recorded; full parity-spec reorganization and first handling slice still need review. Diagnosis and evidence gathering may proceed; behavior changes wait until the relevant contract is agreed.
**Audience:** vehicle physics, collision, dev-loop, networking, and human playtest contributors.
**Issue:** `issue-e5a086b0a441`.
**Behavior authority:** [`rocketsim-parity.md`](rocketsim-parity.md), especially §1a, §2b, and its human acceptance table. This playbook owns task order and evidence handling; it does not copy or override handling rules.

## Purpose

Give an agent a single path that turns the creator's reported Rocket League problems into one reproduced failure, one diagnosed owner, one reviewable fix, and one human-accepted result at a time. The agent must be able to read this path without relying on chat history.

## Scope and boundaries

In scope:

- use `rl_arena` for every Rocket League baseline, scenario, and proof run; `arena1`/`arena2` are not RL physics proof maps;
- reproduce and diagnose the reported ground driving, wheel support, landing/rest, seam/corner collision, wall contact, and throttle recovery behavior;
- inspect the real visible game session with the creator using a controller while the agent observes bounded `events.jsonl` evidence;
- compare each proposed behavior change to the creator-approved contract in `rocketsim-parity.md`;
- make the smallest agreed fix, then repeat the same visible behavior and evidence review.

This playbook does not own:

- Rocket League's detailed behavior values, event schema, or physics acceptance table (`rocketsim-parity.md` owns those);
- general physical-object/contact design except when a reproduced Rocket League failure shares that generic owner;
- 1,000,000-actor capacity, broad server/client authority redesign, or speculative server sharding;
- the separate NPC-facing FPS investigation or the 60 Hz server tick deficit. Track and measure those through their performance issues; only reopen them here when a matched run shows the current vehicle slice caused a regression;
- reopening position correction without a fresh reproducible failure, consistent with the creator's latest instruction.

## Problems in plain language

The current report describes a car whose controls and contact with the world do not form one stable driving system. Boost and air roll have worked in some attempts, while ordinary ground movement, flat landings, wheel support, seam/corner behavior, wall climbing, and roof recovery remain disputed. A car that bounces or rests on an edge can make throttle, steering, and turning appear broken even if the input arrived. Conversely, missing throttle input can look like a physics problem. The agent must find the first wrong step in the input-to-visible-motion chain before changing forces or collision response.

The user also reported a metallic vehicle-ghost-like sound without touching the ball. Its event/source is unknown; do not guess from the sound label. Capture the sound event and correlate it with vehicle/ball contact before assigning it to this work.

## Evidence contract

Existing event names and actual emission behavior must be checked in source and the pinned live journal before use. A missing diagnostic means `NOT_OBSERVED`; it is not proof that the physical event did not happen. `rocketsim-parity.md` §2b is the full event/field contract.

| Evidence | Good result | Bad result / limit |
|---|---|---|
| User input and vehicle input/state | The exact throttle, reverse, steer, boost, and recovery input reaches the intended locally controlled vehicle and is visible in the physics tick record. | Missing or stale input, wrong vehicle/role, or no state transition. Input receipt alone does not prove motion is correct. |
| Ground drive | Throttle alone accelerates forward; reverse alone moves backward. No boost is needed. | No forward/reverse motion, unexplained speed collapse, or boost input introducing yaw/pitch/roll. |
| Wheel support and landing | A wheels-first landing enters stable four-wheel support with no upward wheel-ground rebound; a legal settle completes within the numeric bounds in `rocketsim-parity.md`. | Positive rebound, wheel mask inconsistent with the visible support, persistent chassis penetration, tilted/edge rest, or repeated bounce. |
| Seam/corner/world contact | Ordinary floor seams and authored corners do not arbitrarily flip or eject the car; each contact and response has an identified owner. | `vehicle.penetration`, `vehicle.jitter`, `vehicle.out_of_world`, unexplained speed/attitude change, or missing/incomplete trace at the failure tick. |
| Wall / ceiling contact | Gravity, support, throttle, boost, and carried momentum produce the creator-approved climb, slide, fall, and ceiling behavior. | Car sticks without support/momentum, slides when supported contrary to the accepted behavior, or requires an unrelated special-case force. |
| Roof recovery | Holding throttle produces the accepted recovery in about 0.5–0.75 seconds; boost alone does not right the car. | Automatic righting, boost-induced righting, recovery outside the accepted window, or no recovery under the intended input. |
| Performance guard | Client frame and server tick measurements are pinned to the same run/workload and stay within the current performance contract. | Attribute a frame/tick regression to this change without matched before/after workload or exact build/run identity. |

A journal result is not human feel acceptance. A human must drive the visible candidate, using a controller for the accepted input path, and record `human_accepted` or the exact remaining discrepancy separately from `runtime_proven`.

## Current facts and evidence limits

- On 2026-12-02, `evidence-watch list --json` found no MiMITA game processes. There is no live run to inspect or claim as current proof.
- The 2026-11-30 daily evidence review records run `20261130_000234`, game DLL generation 918, Rocket League wall-drive mode `rl_arena`, 83.6 seconds: three wall/ceiling/fall/roof/floor cycles and no post-arm out-of-world, jitter, or tilted-rest events. The same run still recorded chassis penetration of 0.15–0.24 m at 23 m/s and 0.44–0.45 m at 0.3 m/s in a corner wedge. It was a server journal only; no human driving acceptance was recorded. See [`20261130_0245-daily-implementation-runtime-evidence-review.md`](../../changelog/2026-11-30/20261130_0245-daily-implementation-runtime-evidence-review.md).
- On 2026-12-01, the creator-approved contract was added to `rocketsim-parity.md` §1a: ground throttle/reverse without boost; zero wheel-ground landing bounce; throttle-driven roof recovery in about 0.5–0.75 seconds; boost alone does not right the car; gravity and momentum govern wall/ceiling support; exact solver shapes and forces must be inspectable; shared physical-object defects should use the shared owner; creator drives after each understandable slice.
- Those decisions define desired behavior. They do not prove the current implementation meets it.
- `rocketsim-parity.md` contains older, conflicting proposals as well as the newer creator-approved contract. Section §1a says it takes precedence, but review must reconcile the remaining contradictory acceptance text before that specification is marked agreed.

## Source comparison: RocketSim and MiMITA

This is a source-level comparison, not evidence that either current runtime is
accepted. The local RocketSim checkout was at commit
`c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` on 2026-12-02.

- **RocketSim:** `Car::_PreTickUpdate` gathers wheel ray contacts, runs wheel
  drive/friction and the sticky-force calculation, updates jump/flip and air
  controls, then completes the custom `btVehicleRL` wheel update and boost.
  `btVehicleRL` calculates raycast suspension and applies it through Bullet's
  rigid-body/contact solver. The public `Car.cpp` path classifies three or more
  wheel contacts as grounded.
- **RocketSim temporary stickiness:** `Car::_UpdateWheels` applies a central
  force only while at least one wheel has arena contact. Its magnitude depends
  on whether throttle/boost or forward speed indicates active driving and on
  the average contact orientation. This is temporary contact support; it does
  not pin the car after wheel contact is lost. `RLConst.h` distinguishes
  car-ball restitution (0.0) from car-world restitution (0.3).
- **MiMITA:** `VehicleSystem::rlParityWheels` also raycasts four wheels and uses
  suspension/friction/drive impulses. The RL path runs two 120 Hz wheel passes
  within the fixed 60 Hz world tick. `PhysicalEntity` handles chassis/world
  contacts in the shared clustered impulse solver, rather than Bullet owning
  the whole car/ball/world step.
- **Important correction:** MiMITA already implements a RocketSim-style sticky
  force in `VehicleSystem::update` (current source around lines 2867-2908).
  It averages grounded wheel normals, applies force into the surface only while
  wheels are in contact, and raises the force under throttle/speed/boost. The RL
  model bypasses its legacy speed fade. Do not add another adhesion force before
  tracing this existing force's direction, magnitude, contact mask, and timing.
- **Concrete differences to investigate, not assumed causes:** MiMITA adapts
  RocketSim/Bullet suspension constants to a direct-impulse implementation,
  including its own damping and impulse cap; it also smooths nearby triangle
  normals and has a swept chassis speed clamp. These choices can change seam,
  landing, and corner response even when the high-level formulas look similar.
  The real diagnostic is the first incorrect state on the creator's route.
- **Ball reset candidate:** MiMITA currently restores the aerial flip when all
  four wheel centers fall within the ball radius plus a 0.30 m margin. That is
  a proximity test, so the trace must determine whether all four wheels truly
  touch the ball before `vehicle.flip.reset` fires. The user-described “slight
  bounce” still needs a decision: physical car rebound or the restored aerial
  jump/flip. RocketSim's 0.0 car-ball restitution makes those separate concepts.
- **Ground-jump candidate:** MiMITA's RocketSim profile currently treats three
  wheel contacts as grounded and resets jump availability there. The creator's
  earlier requirement says all four wheels must touch a surface before leaving
  to get an air jump. Confirm whether that means ordinary ground jump reset,
  ball flip reset, or both before changing the three-wheel rule.

## Terms

- **Report:** a user-described symptom, not yet reproduced in a pinned run.
- **Reproduction:** the creator performs the exact input on the visible game; build, mode, map, vehicle, run IDs, and journals are captured.
- **First incorrect state:** the earliest measured divergence between input, wheel/contact state, applied forces/impulses, and resulting pose/velocity.
- **Human acceptance:** the creator confirms the visible behavior feels and acts as specified. This is distinct from runtime event proof.
- **Known-route regression:** an automated replay of a human-recorded, accepted failure/success case. It covers only that route and geometry.

## Work sequence

Agents must take these phases in order. Do not combine several behaviors into one “physics tuning” patch.

### Phase 0 — Read the durable record and inspect live evidence

1. Read this playbook, `rocketsim-parity.md`, `vehicle-arena.md`, `vehicles.md`, `runtime-scenario-validation.md`, and the current linked issue discussion.
2. Run `python devscripts/evidence-watch.py list --json`. If the creator's relevant game is live, inspect its exact PID/run, executable and generation, mode/map, and journal read-only. Never adopt or control a human-owned process.
3. If no relevant run exists, state that no live proof is available and continue with source/issue inspection. Do not ask the creator to relaunch until the existing evidence and dev-loop state have been checked.
4. Separate direct observation, historical pinned evidence, user report, inference, and unknowns.

### Phase 1 — Creator-led reproduction, one behavior at a time

Use the visible dev-loop window and real controller path. The creator drives first; the agent watches the exact client and server journals and calls out which event or state is being observed. Once the creator has repeatedly accepted the behavior, the agent repeats the same human-recorded route against a pinned build. Do not substitute an AI-authored route for the creator's first discovery of an unfamiliar behavior.

Recommended first diagnostic slice: flat-ground throttle and wheel support. First verify the control reaches the intended car. Then compare supported state, wheel rays/contact, forces, velocity, and pose. This distinguishes an input-path failure from a contact/force failure without changing both at once.

After that, review separately: (a) wheel-first flat landing and rest; (b) low-speed and high-speed seam/corner collision; (c) wall approach, climb, release, slide/fall, and ceiling momentum; (d) roof-first rest and throttle recovery; (e) dodge and aerial control. The creator chose specification contradictions as the first work, before the next gameplay slice. The first behavior slice remains to be selected after the spec cleanup.

Record the exact action and expected result in the behavior table of `rocketsim-parity.md`. A case not driven is `NOT_COVERED`.

### Phase 2 — Diagnose one owner and register a falsifiable fix

For the selected failing slice, first map the matching RocketSim step to its MiMITA counterpart using the source comparison above. Record which details are already shared, which differ because of solver ownership, and which remain unknown. Then identify the first incorrect state and owning function/path from a bounded trace of the real simulation. Check the existing shared physical-object/contact owner before proposing a one-off correction. Compare collision shapes and render geometry before changing car/wheel scale.

Before implementation, write one hypothesis with:

- one proposed change and its owner;
- the exact before run/build and failing metric/event;
- expected after metric/event and bound;
- possible effects on other modes or generic physical objects;
- a rollback condition.

If the cause or shared owner remains uncertain, stop at a diagnostic proposal and update the issue/spec. Do not add a second adhesion force, anti-flip, automatic righting, penetration push, or second solver. The existing RocketSim-style temporary contact force is part of the requested RL model; compare it to the reference and inspect its shared physical-entity application before tuning. Any proposed numeric physics limit or exception must be reviewed with the creator before it becomes a requirement.

### Phase 3 — Implement the agreed smallest slice

After this playbook's relevant open decisions are resolved, implement only the reviewed slice through the shared owner. Keep collision, damage, and physics at the fixed 60 Hz authoritative tick. On every behavior pass, measure and report the 240 FPS client frame budget and 60 Hz server tick budget against a pinned, comparable workload; treat them as gates, not a reason to relax handling. Do not include unrelated HUD, bot, networking topology, map, or actor-scale work. Follow the build approval and live dev-loop requirements in `AGENTS.md`.

### Phase 4 — Visible review and pinned proof

Run the exact candidate in the visible game. The creator repeats the controller action; the agent watches live evidence. Capture the same inputs and surfaces as the baseline, and record executable hash, game DLL generation/hash, mode/map, run IDs, journals, relevant event counts/fields, measured values, and the creator's verdict.

If the journal is good but the behavior feels wrong, the behavior contract is wrong or incomplete: return to the spec and amend it before further implementation. If the behavior feels right but the evidence is missing, fix/clarify observability; do not claim runtime proof.

### Phase 5 — Mature regression only after accepted behavior

Keep automated checks diagnostic while the behavior is unfamiliar. After the creator has repeatedly accepted the same behavior (the current workflow baseline is at least three separate play sessions across launches/builds), the agent may repeat a human-recorded route and derive a narrow regression, following `runtime-scenario-validation.md`. The automated check guards only its recorded input, geometry, and metric. New behavior still receives visible human review.

## Fix selection rules

- Prefer one shared cause and one owner over stacked per-surface special cases.
- Do not tune car or wheel scale from appearance alone; inspect the solver's actual shapes and compare them with render geometry.
- If crate/box edge settling reproduces through the same generic contact owner, record the shared evidence and fix/review that owner separately. Do not infer a shared defect solely from the old crate report.
- Preserve accepted controller, camera, air-roll, and aerial behavior while changing ground/contact handling; recheck them after a shared vehicle change.
- Leave position correction alone unless a fresh run reproduces it.
- Keep NPC-facing FPS, 60 Hz tick stability, and million-actor capacity as separately measured tracks. A vehicle fix must not silently claim those goals.

## Acceptance

A behavior slice is complete only when all are true:

1. The creator's exact failure route was exercised in a visible, pinned runtime or marked `NOT_COVERED` with the reason.
2. The first incorrect owner/state was identified, or the attempt is explicitly inconclusive; no guessed fix is called complete.
3. The smallest agreed change produced the specified good events and numeric bounds with no corresponding bad event in a complete trace.
4. The creator drove the candidate in the visible game and recorded acceptance separately from journal proof.
5. Every pass includes comparable client and server samples against the current 240 FPS / 60 Hz performance gates, with workload, duration, pinned artifacts, and journals recorded. Report both gates separately from feel acceptance; neither may be claimed from an idle or unmatched run.
6. Any newly accepted behavior is written back to `rocketsim-parity.md`; issue discussion, proof state, and one final changelog link to the same evidence.

## Creator decisions recorded — 2026-12-02

- First work is to resolve contradictions in the specification.
- Reorganize the full parity spec for clarity; move conflicting old rules into a clearly historical section rather than keeping them as active requirements.
- RocketSim is a reference; the creator's driving judgment decides whether behavior feels right. Library integration may be considered only if comparative evidence supports it.
- Visible review order: the creator drives first; the agent repeats that human-recorded case after repeated creator acceptance. Fixed automated routes come after repeated acceptance, not before.
- Review each proposed physics limit with the creator before adopting it as a hard requirement.
- Avoid vehicle-specific physics rules; prefer the shared physical-object/contact owner.
- Include measured 240 FPS client and 60 Hz server gates in every behavior pass.

## Remaining decisions for collaborative review

1. After the contradictions are reorganized, choose the first handling behavior slice. The suggested first diagnostic is flat-ground throttle/input delivery and wheel support, but this is not yet a creator decision.
2. Confirm whether the first controller session should also include a keyboard comparison. Controller remains the primary path; keyboard is only a diagnostic comparison.
3. Identify how to reproduce and name the unexplained vehicle-ghost-like sound. No source is established yet.

## Review checklist

- `docs/specs/vehicles/rocketsim-parity.md` — behavior, event fields, numeric targets, human case table.
- `docs/specs/vehicles/rocket-league-physics-and-glb.md` — pass log, exact
  code map, proof gates, and the arbitrary-GLB shape policy referenced by this
  playbook.
- `docs/specs/gamemodes/vehicle-arena.md` — mode-level vehicle and contact ownership.
- `docs/specs/vehicles/vehicles.md` — shared vehicle behavior and non-RL profiles.
- `docs/architecture/collision/collision.md` and the moving physical-object owner — generic contact/settling responsibility.
- `docs/workflows/runtime-scenario-validation.md` — human-first discovery and later regression maturity.
- `docs/specs/dev-loop/dev-loop.md` and `docs/workflows/multi-client-dev-testing.md` — visible window and identity-pinned runtime flow.
- `docs/specs/performance/performance.md` — independent frame/tick budgets.

## Migration phases

1. Review and agree the open decisions and remove contradictions from the authoritative parity contract.
2. Inspect current visible run/evidence; creator reproduces the first selected behavior.
3. Trace the first incorrect state and publish one falsifiable, smallest-change hypothesis.
4. Implement the approved slice and show it in the visible game for creator driving.
5. Repeat the pinned comparison, record acceptance and evidence separately, and update the authoritative behavior contract.
6. Proceed to the next creator-selected behavior; after repeated acceptance, add narrow regression checks.
7. Reassess the entire requested behavior set and linked performance/network issues without claiming unrelated completion.

## Decision log

### 2026-12-02 — Create a persistent investigation and fix entrypoint

Decision: route Rocket League recovery work through this playbook while keeping `rocketsim-parity.md` the sole behavior authority. Require live evidence inspection, creator-led visible reproduction, one diagnosed owner, one falsifiable fix at a time, and separate human acceptance. Leave the first slice and other listed questions open for review.
Rationale: event-only passes have not matched the creator's reported handling; persistent instructions need to tell an agent how to discover the actual failure and proceed to a reviewable fix without relying on chat.
Evidence/context: `ctx-bdd201dc32c1`; `issue-e5a086b0a441`; no live MiMITA process was present at the 2026-12-02 evidence-watch check.
Agreed by: DRAFT; creator review pending.


### 2026-12-02 — Creator decisions on spec order and evidence

Decision: resolve spec contradictions first and reorganize the full parity spec,
moving obsolete conflicting rules into history. RocketSim remains a reference;
the creator's driving judgment decides handling acceptance. The creator drives
before the agent repeats the same human-recorded route, and automated routes
follow repeated acceptance. Review every proposed numeric physics limit with
the creator, avoid vehicle-specific physics rules, consider RocketSim library
integration only when comparative evidence supports it, and measure the 240 FPS
client / 60 Hz server gates in every behavior pass.
Rationale: make the durable contract easier to follow while keeping feel,
engineering evidence, numeric thresholds, and performance as separate claims.
Evidence/context: `ctx-db6aa4a7aa3e`; `issue-e5a086b0a441`.
Agreed by: creator via ten-question response.

### 2026-12-06 — Physics and ball behavior before NPC work

Decision: prioritize diagnosis of car landing/edge settling, wheel support, wall contact, and ball prediction/reconciliation before Rocket League NPC behavior. Preserve the behavior the creator currently accepts while diagnosing these failures. Also record the requested higher camera and full-throttle, no-boost ground powerslide approaching a full turn as follow-up acceptance topics; they are qualitative requests, not approved numeric thresholds.

Rationale: the creator reports persistent edge/corner settling and partial wheel-contact failures, front wheels leaving the wall during a powered climb, and server corrections that make the ball feel floaty. Those physics and ball issues are the current blocker to shifting focus to NPC behavior. The creator explicitly asked for observable events and a repeatable AI-driven edge/corner landing case, while uncertainty about the cause remains; inspect existing owner events first and add only the diagnostic gap needed to distinguish chassis-first contact, wheel contact, support transition, settling, and network correction.

Evidence/context: `ctx-b13bfaed5fb9`; `issue-9a83c12db29a`. No new runtime reproduction or source diagnosis was performed in this documentation pass.
Agreed by: creator direction recorded; detailed acceptance and measurements remain open for review.
