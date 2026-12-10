# Rocket League evidence-first fix prompt

**Purpose:** give an agent a reusable, evidence-linked prompt for investigating and fixing MiMITA Rocket League physics and presentation reports.
**Audience:** implementation, diagnosis, and verification agents working on Rocket League.
**Does not:** replace RocketSim behavior specifications, authorize broad rewrites, or treat source inspection or a build as gameplay or visual acceptance.

## Copy-ready prompt

```text
Work the Rocket League physics and presentation reports using the repository's
current specifications, issues, source, and pinned runtime evidence. Do not
rely on chat memory alone. The user's latest scope is Rocket League; future
gravity-gun work is recorded separately and must not take priority here.

Start by reading:
- docs/ROUTER.md and the AGENTS.md task gates;
- docs/specs/vehicles/rocket-league-recovery-plan.md;
- docs/specs/vehicles/rocketsim-parity.md;
- docs/specs/vehicles/rl-freeplay-1to1.md;
- docs/specs/vehicles/bullet-vs-mimita-parity-audit.md;
- docs/workflows/runtime-scenario-validation.md;
- docs/specs/dev-loop/agent-proof-and-verification.md;
- the issue history listed below and the latest relevant changelogs.

The canonical physics test map is rl_arena. Discover current MiMITA processes
and inspect their exact run/build/mode/map/journal before asking for a restart.
Never take control of another person's process. If no matching live run exists,
say so and use historical journals only as historical evidence. Do not claim
live proof from a stale build, different mode, or different run.

First produce a requirement-to-evidence table for every request below. For each
row show: exact user/context reference; existing issue and spec; owner function
and data path; current config/default and reload behavior when applicable;
implementation state; latest build/generation; matching runtime event/journal;
visible result; human acceptance. Mark each stage proven, failed, stale, missing,
or unknown. Find the first handoff where the request stopped progressing and
explain why it was requested but not implemented. Do not say “not implemented”
until searching src, config, docs, event names, and positive controls as required
by search-and-reference-coverage.md.

Then investigate these cases, one smallest root-cause slice at a time:

1. Wall contact and seams
   - Reproduce driving onto, along, and across arena-shell / authored-block
     seams at low speed and boost speed, including the wall-to-ceiling curve.
   - Correlate accepted input, per-wheel ray/contact state, surface normal,
     wheel loss, adhesion/stick, wall gap, surface transition, and any assist,
     extra reach, swept recovery, or arena containment event by vehicle and
     fixed tick.
   - Desired behavior: while real wheel contacts support the car on the wall,
     it remains attached and does not peel off at seams. A seam between collision
     sources should not cause an artificial contact break. Adhesion must obey
     R-RL-WHEEL-ADHESION-01; do not hide zero-wheel contact with an unbounded
     sticky force or another special case.
   - Identify the first wrong owner step. Compare shared collision geometry,
     normals, solver response, wheel support, and force direction before tuning.

2. Wheel position and landing
   - Inspect the actual render wheel centers, hub positions, wheel widths,
     ray/contact envelope, chassis collider, center of mass, and suspension
     contact points. Compare side view and front/rear view against the visual
     car; do not infer collision correctness from the model alone.
   - Test wheel offsets pushed outward to the sides, especially back-wheel-first
     versus front-wheel-first landings and side rests. If JSON/profile tuning is
     supported, use the canonical runtime-loaded setting and prove a live reload
     changes the exact wheel/hub geometry without rebuilding. If no such setting
     exists, identify its owner and propose the smallest safe editable setting;
     do not invent a parallel config path.
   - Measure first contact, wheel mask, suspension travel/force, chassis contact,
     penetration, angular/linear velocity, settling time, and bounce. Preserve
     the spec thresholds; correlate by tick before claiming a cause.

3. Ball reconciliation and hit disagreement
   - Inspect every relevant arena.ball.soft_correct, hard resync, contact,
     contact request/ack, rejection, reset, and goal event in client and server
     journals. For each correction record tick, reason, contact/reset identity,
     local and authoritative pose/velocity, error vector, correction magnitude,
     visible step, and whether the server already applied the hit.
   - Explain each snap individually or group only by a proven common cause. Find
     why client and server disagree about hits. Fix the earliest wrong simulation,
     ownership, ordering, or reconciliation step; do not suppress authority,
     silence correction events, or merely increase smoothing to hide a bad hit.
   - Acceptance follows rl-freeplay-1to1.md: normal free-play client/server
     position delta < 1 cm and velocity delta < 0.05 m/s; no silent correction
     over 0.25 m without an explicit reset/goal reason. Report all exceptions.

4. Dodge and control only if the evidence matches
   - Compare requested dodge axis, actual angular trajectory, cancellation
     timing, remaining spin, and landing orientation with the specified behavior.
   - Distinguish roll cancellation from forward/back cancellation. Do not change
     controls based only on an isolated event row.

5. Presentation and visuals are required work, not optional polish
   - Camera: verify configured angle/height/distance/FOV and near-ball angle
     behavior reach the rendered camera; ensure the car remains visible through
     wall/ceiling transitions and flips. Compare camera.state/camera.follow
     samples with an unobstructed visible framebuffer and record snap reasons.
   - Ball trail: verify the requested history of the last 10 ticks, fading from
     alpha 0.5 to 0.0, follows the ball and makes speed/direction readable in a
     static view. Inspect actual alpha/render material, not just a JSON value.
   - Boost: trace the previously requested transparency (user requested alpha
     0.5; earlier inspection found config/effects/vehicle-boost.json at 0.25)
     from active config through reload, effect instance, shader/material, and
     rendered pixels. Verify the field remains visible through boost. Resolve
     why the request did not become visibly accepted; do not assume the config
     value alone proves implementation.
   - For each visual, capture a valid framebuffer under docs/specs/dev-loop/
     visual-proof-screenshots.md and record creator acceptance separately from
     journal evidence.

Use the existing shared owners and events. Before editing behavior, name the
rule ID and read its evidence contract. If an owner event cannot distinguish a
cause, add bounded, categorized diagnostics at that owner first. Keep collision,
damage, and physics at the fixed authoritative 60 Hz tick. Preserve cached
broadphase and avoid allocations in hot queries. Do not stack unrelated fixes.

For each confirmed symptom, update its existing append-only issue with the
verbatim context ID, evidence, reproduction, owner, proposed falsifiable fix,
dependencies, risks, proof expectation, and exact next step. Record repeated
mentions and the failed handoff in the shared workflow issue. Do not create a
duplicate issue or silently resolve it by editing a spec. If the desired value
is unclear, ask only after completing independent evidence gathering.

Implementation is a separate phase after the root cause and spec owner are
clear. Follow shared build approval and the root dev-loop. Run the exact current
artifact in rl_arena, exercise the matching live behavior, and inspect client
and server events.jsonl. Keep source/build/runtime/visual/human acceptance
claims separate. After a behavior is repeatedly human accepted, add or update
its regression based on the accepted route; synthetic tests alone do not prove
gameplay.

Finish with: (a) issue links and updated user-context mapping, (b) first failed
handoff for each requested behavior, (c) evidence and unknowns, (d) exact
build/run/journal/framebuffer identities, (e) behavior and visual acceptance
status, (f) remaining next steps, and (g) one validated changelog.
```

## Evidence references embedded in the prompt

- User request and prior audit context: `ctx-d8ed21e965d6`.
- Rocket League implementation backlog: `issue-76c1a6c2ff82`.
- Parent Rocket League issue: `issue-e5a086b0a441`.
- Existing parity task/issues include ball reconciliation, wall contact,
  settling, and parity baseline. Search the live issue index before claiming or
  creating ownership; the applicable IDs are linked from the parent issue.
- Historical journal reviewed in the prior audit: run
  `20261209_184824_01`, RL interval through `2026-12-09T19:16:10Z`, build
  `2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610`.
  It contained 3,524 `arena.ball.soft_correct` rows (error p50 0.0545 m, p95
  0.2049 m, max 1.3317 m; 149 errors >0.25 m and five visible steps >0.25 m).
  It is historical evidence, not a current live run; metadata later switched to
  RPG. The next agent must inspect a fresh RL run before calling this current.
- Previous audit/changelog: `docs/changelog/2026-12-09/20261209_1935-rocketsim-bullet-rl-physics-parity-audit.md`.
- Future gravity-gun concept, explicitly out of current implementation scope:
  `docs/specs/moving-physical-objects/gravity-gun-and-materials.md`.
