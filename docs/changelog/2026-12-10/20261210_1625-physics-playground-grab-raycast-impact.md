# Physics playground primitives: grab, raycast, input, impact v2, live logs

# Task

- Task ID: work-ef66db61a823
- Session ID: work-ef66db61a823
- Owner: creator-studio-physics-playground
- Focus: All-phases physics playground (grab/beam/carry/impact) foundation
- Summary: Added spring grab/release/scroll, aimed raycast, script input, metric contact-feature damage, persisted script warn/error, and a live playground project. Proved on generation 1176 with the same EXE hot-swapping.
- Status: Phase 1 primitives proven for parts; beam/hand/hum presentation, actor carry, fracture/flinch, sound, templates and full agent parity remain open.
- Date, time, timezone: 2026-12-10T16:25:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d (uncommitted working tree)

# Pre-existing changes

- The tree was already dirty with other agents' work; this session did not revert unrelated changes.
- Files not created or modified by this session remain as found.

# Requested behavior

The creator asked for the whole feature: a physics playground game authored with existing primitives, a gravity gun with a white beam/extended hand/hum, LMB hold, wheel distance with literal metric 0.01–999,999 m, any valid target, mutual actor carry (arcade mode 1), physical damage mass × speed × corner/edge/face × angle, Lua live editing with the same events.jsonl as the error log, AI-authored projects, and no EXE restart for a build.

# Decision record (required for every source or config change)

## Change: spring grab and metric raycast capabilities

- Problem and observed evidence (run/issue link): the old `part.grab` was a fixed kinematic 2 m tow with no strength/distance and no aimed selection; `world.get_aim_point` only returned a point. Handoff item "grab tool with adjustable strength"; `issue-5534074d9309`.
- Options considered:
  1. Keep kinematic tow and add UI-only distance (rejected: no adjustable force, no mutual carry, teleports/loses collision).
  2. Add a Spring constraint to the shared ConstraintSystem and a world/part/actor raycast (chosen).
- Why this option: reuses the existing constraint solver and physical bodies, keeps server authority, collides while held, and composes for mutual carry later.
- Falsifiable check: `luau.world.raycast` reports a part hit; `luau.world.part_grabbed` reports mass/strength/constraint; `luau.world.part_hold` reports rising speed; `luau.world.part_grab_distance` changes with wheel; release drops. Proven run `20261210_161722`.
- Rollback: remove the Spring case from `ConstraintType`/solver, restore kinematic `updateHeldParts`, remove the new bindings.

## Change: contact feature + angle damage and metric event fields

- Problem and observed evidence: `server-body-contact.cpp` used `clamp(mass*speed*1.5,1,80)` with no contact geometry, so corner/edge/face did not change damage. Creator formula v2 in `ctx-b2ec594c8a99`.
- Options considered:
  1. Keep the scalar formula and tune globally (rejected: no feature response).
  2. Classify the contact point on the source box and scale by feature and impact angle (chosen).
- Why this option: one owner, no new collision pass, uses the existing contact data and event.
- Falsifiable check: `impact.body_contact.applied` carries `feature`, `feature_scale`, `angle`, `angle_scale`, `mass_kg`, `speed_mps`; observed edge 1.5 and face 0.5 events on run `20261210_161308`.
- Rollback: remove `classifyContact` and restore the scalar damage.

## Change: persisted script warn/error and live loop

- Problem and observed evidence: `log.info` was Verbose and not written, so scripts could not use the journal as their error log. Creator: "get lua to link to the same events.jsonl".
- Options considered:
  1. Separate Lua log file (rejected: second log path, agents would miss it).
  2. Map warn/error to Important journal events and keep info Verbose (chosen).
- Why this option: one journal, one schema, already consumed by agents and the dev loop.
- Falsifiable check: `luau.script.log` with `message` and `script_id` in the run journal; external edit applies in 10–12 ms; invalid edit keeps last good.
- Rollback: remove `log.warn`/`log.error` and the Important level.

# Specification alignment

- `docs/specs/moving-physical-objects/gravity-gun-and-materials.md` (implement-now decision, literal metric range, any target, mutual carry, feature damage).
- `docs/specs/mods/luau-scripting.md` (new capability decision, persisted logs, live loop).
- `docs/specs/architecture/metric-units.md` (new policy).
- `docs/specs/creator-tools/code-editor.md` (live revision/last-good contract).
- No behavior completed without a pinned runtime event; human feel/visual acceptance is not claimed.

# Exact implementation changes

## `src/luau/luau-script-host.cpp` / `.h`
- Added `world.raycast(player, max_distance_m)` (world DDA + part OBB + actor sphere), `player.input` (held attack/grab/interact, attack-pressed, one-tick scroll), `part.set_grab_distance`, `part.release`, `log.warn`/`log.error`.
- Rewrote `part.grab` to create a mass-scaled spring constraint (distance, strength, damping, max_force, break_force); `updateHeldParts` updates the world anchor each tick and reports `luau.world.part_hold` at 1 Hz.
- Added `luau_scroll` client forwarding and `pushScroll`.
- Fixed Windows `near`/`far` macro locals (rayNear/rayFar) and `ServerNpc.pos`.

## `src/physics/constraints/constraint.h` / `-system.cpp`
- Added `ConstraintType::Spring` and `maxForce`; solver computes a capped spring/damper impulse with break force.

## `src/network/server-body-contact.cpp`
- Added `classifyContact` (face/edge/corner from the contact point on the source box) and `closestPointOnBox`; damage now `mass * speed * 1.5 * feature_scale * angle_scale`, clamped 1..80; events carry metric and feature fields.

## `src/network/server-packet-chat.cpp`
- Added `luau_scroll <delta>` (no admin needed; affects the sender's script input only).

## `src/game/game-input-module.cpp`
- Wheel forwards `luau_scroll` while a world project is loaded; no EXE restart.

## Registry/specs
- `config/luau/capabilities.json` 19 → 25 entries; regenerated `docs/specs/mods/luau-api-reference.md` and `config/luau/mimita-api.luau`.
- Added metric-units policy, gravity decision log, Luau decision log.

# Evidence (pinned)

- Build: request `build-request-667feeec6231`, attempt `game-dll-20261210T160504746328Z-c924d6`, generation **1176**, 110.9 s, compile 82.4 s, link 17.3 s, 12 compiled / 727 skipped, no errors. Postmortem `.dev/build-timings/game-dll-20261210T160504746328Z-c924d6.json`.
- Same EXE hot-swapped: root run `20261210_154414_01`, server PID **19732 unchanged**, no stop/restart/relaunch event, `game.hotness.summary` generation 1176, `server_failures: 0`. Proof `task-proof-c106a78b88dd`.
- Grab/scroll: run `20261210_161722`, `luau.world.raycast` part 2 at 0.238 m; `luau.world.part_grabbed` mass 10.125 kg, strength 240, constraint 1; `luau.world.part_hold` speed 5.24 → 26.36 → 60.48 m/s; `luau.world.part_grab_distance` 0.238 → 0.738 m (wheel +0.5 m); `luau.world.part_released`. Proof `task-proof-ac5e70370565`.
- Impact: run `20261210_161308`, `impact.body_contact.applied` edge (`feature_scale` 1.5, `angle` 0.707, `angle_scale` 0.780, mass 10.125, speed 15.03, damage 80) and face (`0.5`, 0.927, 0.946, mass 101.25, speed 11.13, damage 80); low-speed face damage 7 vs high-speed face 69. Proof `task-proof-45ae339dcdae`.
- Live logs: `luau.script.log` messages persisted (`playground crate`, `grab part`, `wheel`, `heavy block`) on runs above. Proof `task-proof-002157913d07`.
- Reload latency: `code_editor.live_reload.applied` 10–12 ms across the edits; per-script swap retains other scripts.

# Known gaps

- White beam, extended hand pose, and hum loop are not implemented (client presentation + replicated hold state).
- Actor carry / mutual carry (arcade mode 1 vs realistic mode 2) is not implemented; `part.grab` targets physical entities only.
- Sound on impact is not implemented; the impact event exists but no replicated audio path.
- Corner vs edge vs face is classified and observed, but no controlled same-mass/same-speed A/B measurement yet; the 80 clamp hides differences on heavy hits.
- The playground proof uses a self-spawned crate for determinism; real LMB hold reads the same server input but was not exercised by an automated click.
- Template registry ("physics playground" preset), full agent command parity, and the engine-wide metric audit remain open.
- The running EXE kept alive across the build; no stop/restart occurred.

# Validation

- `python devscripts/changelog.py --validate docs/changelog/2026-12-10/20261210_1625-physics-playground-grab-raycast-impact.md`
- `python devscripts/measure-events.py 20261210_161722 ... --out docs/measurements/20261210_1722-physics-playground.json`
- Impact report: `docs/measurements/20261210_1308-physics-playground.json`.
- `python devscripts/agent-coord.py proof task-verify task-proof-ac5e70370565`

# Human acceptance

Not claimed. Physics feel, beam/hand/hum look, and sound need a human live check.

# Spec review for remaining phases (no code)

Phases 1-5 are specified for owner review in
`docs/specs/moving-physical-objects/physics-playground-phase-review.md`:
held-object presentation (replicated hold, beam/hand/hum, impact audio),
controlled damage A/B with a per-mode clamp, actor carry and mutual carry
(arcade mode 1 vs realistic mode 2), the physics-playground template and
`agent.*` command parity, and the metric audit.

Owning specs amended: `effects/decals-and-beams.md`,
`networking/presentation-authority-boundary.md`,
`moving-physical-objects/moving-physical-objects.md`,
`moving-physical-objects/gravity-gun-and-materials.md`,
`world-projects/world-projects.md`, `creator-tools/code-editor.md`,
`architecture/metric-units.md`. No source/config/build change; no runtime claim.
The creator's phase 6 human feel pass is the next step.

# Follow-up decisions and implementation (2026-12-10)

Creator decisions: damage has **no cap** (mass × speed × contact feature × angle
only; a fast heavy corner may one-shot), and external agents may drive input in
**networked** games.

Implemented:
- `src/network/server-body-contact.cpp`: removed the 1..80 damage clamp for
  actor and part contacts; the formula is unchanged otherwise. Published in
  generation 1177 (`current.json` changed source `server-body-contact.cpp`).
- `src/luau/luau-script-host.cpp/.h`: agent input overrides (`InputOverride`)
  exposed through `player.input`; `agent.input`/`agent.scroll` client commands
  forward to `luau_input`/`luau_scroll` on the server, applying only to the
  sender's player. (Not yet built at the time of this note.)
- `src/mapeditor/map-editor-commands.cpp`: `creator_template <project-id>
  [template-id]` and `agent.project.create`; reads a data-only template
  manifest/scripts and writes them through `WorldProjectStore`.
- `config/world-projects/templates/physics-playground/`: template manifest and
  `scripts/main.luau` (gravity gun + heavy block).
- `docs/specs/architecture/metric-unit-audit-2026-12-10.md`: phase-5 first
  audit; no cm/feet/inch fields found, anchors confirmed, bare UI names flagged
  for owner confirmation.
- Specs updated: no-cap decision, networked agent input, template contract.

Still open: phase 1 beam/hand/hum/impact-audio presentation, phase 3 actor and
mutual carry, building/proving the agent-input and template-loader changes, and
the controlled face/edge/corner A/B. No runtime claim is made for those.

# Generation 1179 proof: no cap, agent input, template (2026-12-10)

Published generation **1179** (`build-request-70ac273e8304`, attempt
`game-dll-20261210T170934185833Z-3a7f30`, 1038 s total, compile 911.6 s, link
22.2 s, 6 compiled / 733 skipped; `map-editor-commands.cpp` 607 s was the
slowest TU). The running server PID 19732 stayed alive; no stop/restart event.

Pinned run `20261210_172944` (generation 1179, mode `npc_waves_respawn_test`):

- **No-cap damage**: `impact.body_contact.applied` edge hit, mass 101.25 kg,
  speed 25.96 m/s, angle 0.031, damage **1618**, health 0, killed=true. The same
  contact under the old 1..80 clamp was 80. Proof `task-proof-527ea55715f9`.
- **Agent input in a networked run**: `agent.input attack 1` → `luau_input`
  server command → script read the override → `world.raycast` part at 0.238 m →
  `luau.world.part_grabbed`; `agent.scroll 1` → `part_grab_distance` 0.238 →
  0.738 m; `agent.input attack 0` → release. Proof `task-proof-ede258537f54`.
- **Template**: `creator_template physplay-tpl physics-playground` emitted
  `world-project.created` + `world-project.template.applied` (`scripts: 1`) and
  wrote the project files. Proof `task-proof-9ca47c409179`.
- Measurement `docs/measurements/20261210_1729-physics-playground-no-cap-agent-template.json`.

Still not implemented: phase 1 beam/hand/hum/impact audio and phase 3 actor/
mutual carry; see the review spec and handoff.

# Phase 1 presentation code (2026-12-10, build pending)

Written, not yet built:
- `PACKET_HOLD_STATE` + `HoldStatePacket` (holder, target kind/id/generation,
  distance, state) and `PACKET_IMPACT_SOUND` (material, position, speed,
  volume) in `src/network/schema/packet-physical.h` / `packets.h`; packet
  registry/ledger regenerated (`ok packets=88`).
- Server publishes holds at 5 Hz from `LuauScriptHost::activeHolds()` in
  `physical-entity-replication.cpp`; impact sound is broadcast from
  `server-body-contact.cpp` on actor hits.
- Client stores holds (`MultiplayerContext`), emits `gravity.present.received`
  on change, plays `impact.surface.sound`, draws a white hand-to-target beam
  with the existing weapon-line renderer, and plays a low hum while held.

Build status: the first attempt (`build-request-a3eebac07246`) failed
pre-worker on a stale packet ledger caused by concurrent packet-schema edits.
Ledger now passes; retry `build-request-c5bf2d58cb86` is proposed behind an
active `rpg-luau-cont` build. No runtime claim yet.

Phase 3 (actor/mutual carry) is not started; the intended hook is the existing
`externalImpulse` on player/NPC movement.

# Phase 1 presentation proven (generation 1191, 2026-12-10)

Published generation **1191** (`build-request-897680ca4f01`, 58 s, 3 TUs
compiled / 736 skipped, link 9.5 s). The two earlier blockers were shared-tree
concurrency: stale packet ledger (regenerated, `ok packets=88`) and a link
cache fault for `ScenarioRecorder::instance()` / `PauseMenu::isOpen()`; a
behavior-neutral content cache-bust of those two TUs fixed the link.

Two-client isolated run `20261210_185756` (generation 1191, mode npc_waves):
- server `luau.world.part_grabbed` (part 3, mass 10.125 kg, distance 0.238 m);
- both client-01 and client-02 emitted `gravity.present.received`
  (`count: 1`, `holder_id: 1`, `target_id: 3`, `target_kind: 1`,
  `distance_m: 0.238`) — the hold state reached both clients;
- both clients emitted `impact.surface.sound` events (material, position,
  `speed_mps`, `volume`) — the material impact audio path replicated;
- the white hand-to-target beam and the low hum are client presentation (not
  journaled; human visual/audio check still needed).
Proofs `task-proof-ec815c9d335b`, `task-proof-ada9efeafb86`; measurement
`docs/measurements/20261210_1859-physics-playground-presentation.json`.

Known issue observed on 1191: `agent.input attack 1` was accepted by
`luau_input` but `player.input` did not see the override in this run (the
`luau_fire` trigger did grab). Agent input was proven on 1179; this looks like a
stale/duplicated object or a runtime-state mismatch and needs one targeted
check before relying on agent-driven clicks.

Phase 3 (actor/mutual carry) is **not implemented**. Next: a new `holdImpulse`
on the existing `externalImpulse` movement hook, ragdolls via constraints,
arcade mode 1 composition, realistic mode 2 break/no-lift; then a controlled
2-client mutual-grab proof.

