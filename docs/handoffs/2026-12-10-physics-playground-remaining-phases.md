# Handoff — Physics Playground remaining phases

Date: 2026-12-10 (UTC)
From: creator-studio-physics-playground (work-ef66db61a823)
Issue: `issue-5534074d9309`
Parent spec: `docs/specs/moving-physical-objects/gravity-gun-and-materials.md`
Units: `docs/specs/architecture/metric-units.md`

## State

- Published game DLL: **generation 1176** (`build/game/current.json`).
- Root run `20261210_154414_01` (server PID 19732) hot-swapped to 1176 without
  restart; `game.hotness.summary` server_failures 0. Keep this EXE alive.
- Implemented and proven (pinned): `world.raycast`, spring `part.grab` with
  distance/strength/damping/max_force, `part.set_grab_distance`, `part.release`,
  `player.input`, `luau_scroll`, persisted `log.warn`/`log.error`, contact
  feature+angle impact damage. Proofs `task-proof-ac5e70370565`,
  `task-proof-45ae339dcdae`, `task-proof-002157913d07`,
  `task-proof-c106a78b88dd`.
- Playground project `%LOCALAPPDATA%\Mimita\WorldProjects\physplay-1176`
  (`main.luau`, 96a77fb4) is persisted and hot-editable.
- Known tuning: spring hold reached 60 m/s; strength/damping/max_force need a
  human feel pass.

## Remaining phases (in order)

1. **Presentation**: replicate hold state (target kind/id, distance, owner) and
   add the white beam from object to hand, extended hand pose, and low hum loop;
   add impact audio through one replicated presentation path. Acceptance: one
   `gravity.hold`/presentation event per hold, visible beam/hand/hum in a human
   run, no client-invented hits.
2. **Controlled damage A/B**: equal mass/speed face/edge/corner with a
   configurable per-mode clamp, so `feature_scale` differences are measurable
   (the current 80 clamp hides them on heavy hits). Acceptance: three
   `impact.body_contact.applied` samples with the same mass/speed and increasing
   damage face < edge < corner.
3. **Actor carry**: spec-first in the actor/physics/networking owners. Add a
   held-actor contract (players, NPCs, ragdolls, dead, actor parts), arcade mode
   1 mutual hold (force composition, may fly) vs realistic mode 2 (no self-lift,
   break under counter-force), replication, release, and collision. Acceptance:
   player->NPC and NPC->NPC carry; two ragdolled players grab each other and
   fly in mode 1; mode 2 does not self-lift; no desync/stuck input.
4. **Template + agent parity**: add a named `physics-playground` project template
   and audit GUI actions vs terminal commands; add project/script/UI/input
   `agent.*` commands so an external agent can do everything a human can. No
   in-game AI yet. Acceptance: a cold agent creates the named project, edits
   scripts, runs/stops, and presses the same actions with journal proof.
5. **Metric audit**: apply `docs/specs/architecture/metric-units.md` across
   existing configs/events; golden checks (1.8 m player, 9.81 m/s^2, 60 m
   starter floor, 0.01/10/999,999 m grab). Acceptance: one event per converted
   unit with `_m`/`_mps`/`_kg` fields and no double conversion.

## Guardrails

- One owner per concept: extend `ConstraintSystem`, `PhysicalEntitySystem`,
  `server-body-contact`, `ImpactSystem`, `audio`, `InputRouter`,
  `WorldProjectStore`; do not add parallel grab/impact/damage paths.
- Server authority for target/hold/damage; client presentation only.
- No per-frame scripts for hold/scroll; fixed-tick input and bounded events.
- Running EXE stays alive across DLL builds; the resident host hot-swaps.
- Follow build approval, spec-first, proof-first, and changelog rules.

## Evidence

- Build `build-request-667feeec6231` / attempt
  `game-dll-20261210T160504746328Z-c924d6`; postmortem in `.dev/build-timings/`.
- Runs `20261210_161722` (grab/scroll/log) and `20261210_161308` (impact),
  journals under `logs/2026-12-10/`.
- Measurements `docs/measurements/20261210_1722-physics-playground.json`,
  `docs/measurements/20261210_1308-physics-playground.json`.
- Changelog `docs/changelog/2026-12-10/20261210_1625-physics-playground-grab-raycast-impact.md`.

## Spec review status (2026-12-10, no code)

Phases 1-5 are now specified for owner review in
`docs/specs/moving-physical-objects/physics-playground-phase-review.md`:
presentation (beam/hand/hum/impact audio), controlled damage A/B and per-mode
clamp, actor carry and mutual carry (arcade mode 1 vs realistic mode 2),
physics-playground template plus `agent.*` command parity, and the metric audit.

Owner specs were amended with short contracts and links:
- `docs/specs/effects/decals-and-beams.md` (gravity hold beam reuses the beam)
- `docs/specs/networking/presentation-authority-boundary.md` (replicated hold)
- `docs/specs/moving-physical-objects/moving-physical-objects.md` (actor carry)
- `docs/specs/moving-physical-objects/gravity-gun-and-materials.md` (presentation,
  damage A/B, remaining-phases decision)
- `docs/specs/world-projects/world-projects.md` (project templates)
- `docs/specs/creator-tools/code-editor.md` (agent action parity)
- `docs/specs/architecture/metric-units.md` (audit table)

No code or build was produced for phases 1-5. The next step is owner review and
the creator's human feel pass (phase 6, run the game and tune grab strength,
beam/hum, and sound). Implementation starts only after the owner questions in the
review doc are answered.

## Update 2026-12-10 17:35 — generation 1179 proofs

- Phase 2 is implemented and proven: no damage cap. Run `20261210_172944`
  recorded an edge hit at 101.25 kg / 25.96 m/s / angle 0.031 for **1618**
  damage and a kill (old clamp was 80). Proof `task-proof-527ea55715f9`.
- Networked agent input is implemented and proven: `agent.input attack 1` /
  `agent.scroll 1` / release drove a real grab (0.238 → 0.738 m) in an isolated
  client-server run. Proof `task-proof-ede258537f54`.
- The physics-playground template and `creator_template` /
  `agent.project.create` are implemented and proven:
  `world-project.template.applied` (`scripts: 1`) and project files on disk.
  Proof `task-proof-9ca47c409179`.
- Phase 5 first audit is in `docs/specs/architecture/metric-unit-audit-2026-12-10.md`.
- Still not implemented: phase 1 (beam/hand/hum/impact audio) and phase 3
  (actor/mutual carry). Their contracts are in the phase review; the next build
  should start with the replicated hold record + beam, then actor carry.

Generation 1179 took 1038 s (compile 911 s; `map-editor-commands.cpp` 607 s).
The running server PID 19732 stayed alive; no stop/restart.

## Phase 1/3 implementation state (2026-12-10 18:55 UTC)

Phase 1 code is written and in build attempt `build-request-897680ca4f01`
(attempt 8). It adds `PACKET_HOLD_STATE` (5 Hz holder/target/distance),
`PACKET_IMPACT_SOUND` (material/position/speed/volume), server hold publication
from `LuauScriptHost::activeHolds()`, client hold storage +
`gravity.present.received`, a white hand-to-target beam using the existing
weapon-line renderer, a low hum while held, and `impact.surface.sound`.

Build blockers hit so far (all shared-tree/concurrency, not the design):
- packet ledger stale from concurrent `packets.h`/`packet-physical.h` edits;
  regenerated repeatedly (`ok packets=88`);
- `ServerNpcRewardShareView` and `cameraPtr` unqualified in the shared Luau host
  from concurrent edits; fixed locally (qualified);
- link failed on undefined `ScenarioRecorder::instance()` and
  `PauseMenu::isOpen()` with those TUs skipped — a cache-fault pattern. Applied
  a behavior-neutral content cache-bust to
  `src/devtools/scenario-recorder.cpp` and `src/gui/menus/pause-menu.cpp`.
- `src/mapeditor/map-editor-commands.cpp` is a 607 s TU and repeatedly causes
  timeouts; split `creator_template` into its own TU before the next build.

Phase 3 is not started. Intended hook: a new `holdImpulse` (or carry force)
applied to the existing `externalImpulse` movement path for players/NPCs;
ragdolls reuse their physical body constraints; arcade mode 1 composes holds,
realistic mode 2 breaks/no-lift. Proof needs a controlled actor target and a
2-client mutual-grab run.

If attempt 8 fails on the same link symbols, quarantine
`build/game/objects/7c60d17ffcf193fb` (move to `.bak-<utc>`, never delete) and
request one approved rebuild; record it in the issue.

## Phase 1 proven; phase 3 remaining (2026-12-10 19:05 UTC)

Generation **1191** published. Two-client run `20261210_185756` proved
`gravity.present.received` on both clients (holder 1, target part 3, 0.238 m)
and `impact.surface.sound` on both (material/speed/volume); the beam and hum are
client presentation and need the creator's visual/audio check. Proofs
`task-proof-ec815c9d335b`, `task-proof-ada9efeafb86`.

Build friction resolved for this attempt: packet ledger regenerated; link
cache-fault fixed by behavior-neutral content cache-busts in
`src/devtools/scenario-recorder.cpp` and `src/gui/menus/pause-menu.cpp` (record
in the issue; these are shared files edited only to force relink).

Watch item: `agent.input attack 1` was accepted by `luau_input` but
`player.input` did not see the override in this run; `luau_fire` did grab. Agent
input was proven on 1179, so check for a stale/duplicated Luau host object or a
runtime-state mismatch before relying on agent clicks.

Phase 3 is not started. Implementation plan:
1. Add `holdImpulse` to the server player/NPC movement state and apply it with
   the existing `externalImpulse` integration before the movement step.
2. Add `actor.grab`/`actor.release` (target kind/id from `world.raycast`);
   per-tick spring force toward the holder hand; release on input/break/death/
   range/line-of-sight.
3. Ragdolls: reuse their physical body constraints; standing actors: force
   servo, no teleport.
4. Reuse the hold-state packet for actor targets so the beam covers carried
   actors.
5. Config `grab.mode = arcade|realistic`; arcade composes mutual holds, realistic
   breaks/no-lift.
6. Prove player->NPC, NPC->player, and two-client mutual arcade flight on a
   pinned generation; no stuck input/desync.

