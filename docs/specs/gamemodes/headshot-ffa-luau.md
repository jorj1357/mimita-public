# Headshot FFA in Luau

Status: DRAFT target contract for review. Implementation and runtime proof are pending.
Issue: issue-66dded389b23
Agent handoff: docs/workflows/ffatest-code-agent-prompt.md

## Purpose and acceptance destination

In MiMITA, open My Creations > ffatest and play a free-for-all match against
an NPC. The mode, equipment settings, movement policy and NPC decisions are
editable in the in-game Luau workflow. Live edits take effect without a C++
rebuild for supported settings. Native engine owners provide reusable validated
simulation and rendering capabilities. A human can join the same mode with
other players or NPCs.

## Existing owners and reuse

| Responsibility | Inspect first |
|---|---|
| Script lifecycle and permissions | docs/specs/mods/luau-scripting.md, src/luau/luau-script-host.cpp, config/luau/capabilities.json |
| World and creation discovery | docs/specs/world-projects/world-projects.md, docs/specs/creator-tools/code-editor.md |
| Match and HUD | docs/specs/gamemodes/gamemodes.md, docs/specs/gamemodes/objective-hud.md, src/network/server-gamemode.cpp |
| Actor appearance and pose | docs/specs/avatar/avatar-editor.md, docs/specs/animations/animations.md |
| Confirmed body regions | docs/specs/networking/visible-hit-volumes.md, docs/specs/networking/contact-authority.md |
| Equipment and presentation | docs/specs/weapons/weapons.md, existing client camera and viewmodel owners |
| Movement | docs/specs/movement/movement.md, shared player/NPC movement owners |
| NPC policy | docs/specs/npc-behavior/npc-behavior.md, registered Luau NPC capabilities |
| Live edits | docs/specs/hotreload/live-editing-and-hot-reload-architecture.md |

These paths are starting points. Verify existence and actual call paths before
claiming support. The registry describes interfaces; runtime evidence must show
that the interfaces reach the correct owner.

## R-HEADSHOT-FFA-01 — Match flow

Each actor competes independently. Reuse existing round and HUD owners where
possible. Server authority decides phase transitions and scores.

| Phase | Target |
|---|---|
| Intermission | 5 seconds by default, allow loading and spawning |
| Countdown | Reuse existing 3, 2, 1, GO countdown |
| Active | 5 minutes by default, first actor to 20 eliminations wins |
| Results | 5 seconds by default, display leader username and stable actor ID |

A time limit without a score-limit winner is a draw, even if one actor leads.
Show the leader on a draw. If tied, display tied leaders. Empty sessions,
disconnects and simultaneous threshold events need an explicit deterministic
policy in the reviewed implementation. Durations and score limit are Luau
settings. Prevent duplicate score and duplicate results transitions.

Good evidence records match ID, server tick, phase, score and winner/draw reason.
A premature transition, duplicate score or score after results is a failure.

## R-HEADSHOT-FFA-02 — Avatar and first-person view

Use the competitive boy/girl avatar set with equivalent gameplay dimensions
and hit volumes. Both human and NPC use normal third-person body animations.
Force first person for human clients while in this mode. The local view shows
only the separate equipment viewmodel, with no local body parts. Other clients
still see the animated body. Reuse the existing crosshair and normalized aim
input. Restore prior camera and movement policy on mode exit, disconnect or
script failure.

Good evidence records effective avatar/profile and camera policy. Visual review
must confirm no local body clipping and that remote bodies remain visible.

## R-HEADSHOT-03 — Head-only eligibility

Use actual intersections with the authoritative visible actor hit volumes.
The camera/head position is the first-person gameplay origin requested for
this mode. The visible aim reference and server-confirmed result must agree.
A body intersection is classified normally but causes zero damage and zero
score in this mode. A valid head intersection may cause damage and an
elimination under the mode rules. Do not reinterpret a body intersection as a
head hit. World obstruction, self hits and duplicate confirmations must be
handled by the existing authority. Verify camera/head ownership and network
pose sampling with the contact owner.

Good evidence joins the confirmed region, pose/tick, mode eligibility, damage
and score by event ID. Body damage or a score without a confirmed eligible
head event falsifies the rule.

## R-HEADSHOT-04 — Equipment presets and live settings

These are fictional game balance values exposed through the existing equipment
owner and Luau. Keep settings live-editable and scoped to this mode.

| Setting | AWP preset | Rifle preset |
|---|---|---|
| Magazine | 999 | 30 |
| Reserve | 9999 | 9999 |
| Fire cadence | 60 server ticks between accepted shots | Provisional, see below |
| Aim | Hold RMB | Hold RMB |
| Aim FOV scale | 0.5 | 0.5 |
| Aim movement speed scale | 0.5 | 0.5 |
| Head multiplier | 5 | 5 |

AWP charge while aimed reaches 100% at 60 server ticks. Requested approximate
base damage samples are 5 at 1 tick, 15 at 30 ticks and 65 at 60 ticks. Treat
these as base damage before the head multiplier for review. The resulting
head values would be 25, 75 and 325. The samples are not a single straight
line. Specify interpolation, minimum charge, reset and whether unscoped use is
allowed before implementation. The fire cooldown and reload duration are
separate settings. The proposed 60-tick delay is a cooldown after an accepted
shot, pending confirmation of whether a trigger delay was intended.

For the rifle, the user suggested 0.03 seconds and 5 ticks between shots.
At 60 server ticks/second these differ, about 2 versus 5 ticks. Keep the
cadence configurable and flag the default for review. Do not tie accepted
shots to client render rate. The virtual recoil feedback is deterministic,
accumulates equally per accepted shot, moves the view upward and leftward,
and affects the gameplay aim consistently. Crouch scales recoil feedback to
0.6 and movement speed to 0.5. Expose recovery and accumulation settings.
No random spread or airborne accuracy penalty in this mode.

Good evidence records accepted shot tick, charge, cooldown, ammo and feedback
state. Verify equivalent results at different client frame rates. Reject
invalid settings and keep the last valid revision on a failed live edit.

## R-HEADSHOT-05 — Movement

Allow WASD, crouch and jump. Disable other movement abilities for this mode.
Aim and crouch speed modifiers use shared movement with configurable
acceleration and deceleration. Large acceleration settings may approximate an
instant transition. Jump preserves horizontal momentum. Air friction is zero.
On landing, normal ground friction and deceleration apply. A timed jump in a
configurable narrow landing window can chain jumps with small capped gain.
Do not add an airborne accuracy penalty. Verify the shared movement owner
for both players and NPCs. Landing window, gain cap and acceleration defaults
require measurement and review.

Good evidence records ground contact, jump acceptance, velocity and policy.
Unbounded speed gain, lost airborne momentum or disabled abilities firing fail.

## R-HEADSHOT-06 — NPC participation

NPCs use the same avatar, scoring, equipment and movement rules as humans.
With no human opponent, NPCs can fight one another. Luau owns their decisions
and exposes configurable aim difficulty, reaction timing, strafe, crouch and
jump behavior. Randomized movement decisions should be reproducible from a
recorded seed for debugging. NPCs select opponents through existing validated
owners. NPCs obey the same accepted-action rules as humans. Verify at least
NPC versus NPC and human versus NPC. Record decision, input and outcome IDs.

## R-HEADSHOT-07 — Presentation and live authoring

Expose editable visual effect settings for firing feedback, including visible
origin, endpoint and actor attribution. Reuse the existing effects and
crosshair owners. The presentation should make it possible to see who acted,
from where and toward whom. Keep cosmetic effects separate from authoritative
hit and score decisions. Scope changes to this creation and respect replication.

The creation is discoverable as ffatest in My Creations. Its scripts and
settings persist, reopen in the in-game editor, and reload safely while
running. Preserve the last valid script on syntax or validation failure.
Expose useful diagnostics for missing capabilities and failed operations.
Do not require manual C++ edits for ordinary mode tuning.

## Capability gaps and failure handling

Audit existing APIs for mode registration, world creation, round events,
avatar policy, player/NPC movement, equipment settings, first-person
presentation, hit filtering, NPC decisions and effects. For each, record
the registered name, native consumer, scope, permissions and evidence. Mark
supported, partial, missing or unverified with exact paths and symbols.
Add only generic capabilities required by the target after spec review.
Never expose arbitrary memory writes or trust client score claims.

Keep server ownership of match state, eligibility and results. Clients
render replicated state. Failed scripts must report a bounded error and clear
mode-scoped overrides. Reloads must not duplicate callbacks, scores or actors.

## Acceptance and proof

1. Open My Creations > ffatest in the real game. Spawn a human and an NPC.
2. Observe standardized bodies, normal remote animation, forced first person,
   viewmodel only locally and the existing crosshair.
3. Exercise head and body intersections and confirm only eligible head events
   damage and score. Verify world obstruction and duplicate rejection.
4. Exercise the two presets, aim/crouch movement and live setting changes.
   Confirm charge, cooldown, ammo and deterministic feedback from journals.
5. Observe NPC versus NPC, configurable difficulty and movement behavior.
6. Observe both score-limit win and timed draw through all four phases.
7. Verify movement, camera and callbacks restore on exit and invalid reload.
8. Pin build/generation, script hash, run IDs, server/client journals and
   visual review evidence. Mark human visual acceptance separately.

Proposed evidence fields include match, actor, event ID, tick, script revision,
phase, classified region, eligibility reason, damage and score. Reuse existing
events where sufficient. Rate-limit diagnostics and record timing cost.

## Open decisions

- Confirm approximate damage interpolation, charge reset and unscoped behavior.
- Confirm rifle cadence and AWP cooldown versus trigger delay.
- Choose landing window, speed-gain cap, acceleration, deceleration and recoil
  recovery defaults after measurement.
- Resolve simultaneous winners, empty sessions and respawn timing.
- Confirm exact asset IDs and which existing Luau capabilities are usable.

## Current evidence and history

Existing Luau documentation includes round events, NPC movement input and hit
callbacks. Their presence does not prove end-to-end ffatest support. Initial
pinned runtime proof is recorded below; Gate 2 human visual acceptance remains
pending.

2026-12-21 implementation slice (source/config and initial runtime proof):

- Added creation-owned `working/mode.json` support: `creator_template` copies a
  template `mode` file, `MapEditor::playTest` resolves the working mode id for
  the resident listen-server launch settings, `serverPolicyStartup` loads the
  sibling `mode.json` into `GamemodeRegistry`, and `serverCommunityStartMatch`
  accepts a creation-owned mode id present in that registry. The resident EXE
  `startListenServer` is not part of the hot game DLL, so mode selection must be
  resolved in the hot Play Test path before crossing that boundary.
- Added generic `win_condition: "free_for_all"` routing so a creation-owned mode
  id reuses the shared FFA lifecycle, teamless assignment, individual score
  ledger, win/results/timeout-stalemate handling, and repeat loop without a
  hardcoded mode-name branch. `mode.json` filename stem is accepted as a
  creation-owned mode identity instead of requiring the id to match `mode`.
- Added `config/world-projects/templates/ffatest/` with `template.json`,
  `map.json`, `mode.json` and `scripts/main.luau`. The mode is FFA: goal 20,
  time limit 300s with stalemate timeout, 5s intermission, 3s countdown, 5s
  results, forced first person, aim FOV 0.5x, competitive pair allowlist
  (`abusiveboy`, `abusivegirl3`), weapon set 38, and NPC targeting for players
  and NPCs.
- Added `config/weapons/ffatest_sniper` and `config/weapons/ffatest_rifle`
  presets plus `config/actor-presets/ffatest.json`; both weapons set
  `damage_policy.allowed_body_parts=["head"]` so existing authoritative
  hitscan damage returns zero for body hits. The rifle default cadence is the
  provisional 5-tick choice; AWP charge curve is not yet implemented.
- Added `config/movement/movement-ffatest.json` with zero air friction and
  no auto-bhop; aim/crouch speed modifiers and crouch recoil scaling remain
  missing generic capabilities.
- Creation-owned `free_for_all` suppresses the global `config/spawnvelocity.json`
  respawn launch impulse on player and NPC spawn paths so actors start at the
  authored map spawn rather than being launched off an 80 m creation floor.
  Existing modes retain the global config behavior.
- The Luau script spawns up to 8 total actors, assigns sniper/rifle loadouts,
  grants/equips human weapons and refreshes deterministic NPC strafe/jump/crouch
  move inputs through existing owners. Full local-body hiding in first person,
  script-commanded NPC aim/attack, replicated scripted shot visuals, live
  mode-policy reload and Gate 2 human review remain pending.

2026-12-21 runtime proof (generation 1459, DLL
`build/game/generation-1459/game-g1459.dll`, SHA-256
`4d5ce55e10e0514588c0fbac95ac414e27012f8f58ea3e2dff9f8329d4201464`,
build request `build-request-bf1457cb2f8b`):

- `devscripts/scenarios/ffatest_v1.json` passed 18/18 assertions on run
  `20261221_231746`: template creation, creation-owned mode loading, server
  policy, managed FFA match configuration (goal 20, 300s stalemate timeout, 5s
  intermission, 3s countdown, 5s results, weapon set 38), 8 actors (1 human +
  7 Luau NPCs), 2 weapon grants, 0 rejections, NPC move inputs, allowed NPC
  avatar selection, camera-origin crosshair aim policy, intermission,
  countdown, GO, active and time-limit events. Screenshot:
  `logs/2026-12-21/20261221_231746/client-01/screenshots/3380-ffatest_play.png`.
- `devscripts/scenarios/ffatest_combat_v1.json` passed 9/9 assertions on run
  `20261221_231704`: torso shot produced local hit part torso with
  `primary_damage=0`, no authoritative `weapon.shot.hit` or
  `server.damage.applied`; head shot claimed target 102 body part head damage
  325, server accepted the claim, emitted `weapon.shot.hit` body_part=head
  damage=325, `server.damage.applied` body_part=head damage_applied=325
  killed=true, and `kill.reward` weapon `ffatest_sniper` for player killer over
  NPC victim. Screenshot:
  `logs/2026-12-21/20261221_231704/client-01/screenshots/4333-ffatest_combat.png`.
- Fast creation-settings lifecycle proof on the same generation: win scenario
  `devscripts/scenarios/ffatest_lifecycle_win_v1.json` passed 7/7 on run
  `20261221_232008` (goal 1, 1s timers; head kill scored, results phase 6
  observed, repeat countdown and active phase reached); timeout scenario
  `devscripts/scenarios/ffatest_lifecycle_timeout_v1.json` passed 5/5 on run
  `20261221_232050` (time limit 3s; `gamemode.match.stalemate`, results phase
  6 and repeat countdown observed). Working project mode/script were restored
  to the template after these tests.
- Remaining gaps for review: only head/cosmetics are hidden locally rather
  than the full local body; first-person equipment viewmodel remains attached
  through the existing arm/viewmodel path rather than a camera-attached
  viewmodel; AWP charge curve, aim/crouch speed modifiers, crouch recoil
  scaling, script-commanded NPC aim/attack, replicated scripted shot visuals,
  live mode/weapon policy reload, rifle cadence decision, avatar-pair hit
  volume normalization, and native FFA simultaneous/disconnect/respawn policy
  decisions remain open. Gate 2 human visual review is still required.

## Decision log

### 2026-12-20 — Playable creation target

Decision: Specify ffatest as a Luau-authored creation with shared native
simulation owners and server-confirmed outcomes. The user supplied the
balance values and requested in-game live editing.
Rationale: Mode changes should be editable without rebuilding the engine.
Context: issue-66dded389b23 and user context `ctx-33b684b31f0e`.
Agreement: Direction and stated values are user requirements. Items marked
provisional remain open for review.

### 2026-12-21 — Creation-owned mode data and reusable policy owners

Decision: Keep ffatest creation-owned. A world-project template may ship a
working `mode.json` beside its `map.json`; the host passes its mode id and the
game-generation startup loads that mode into the existing `GamemodeRegistry`
without adding a permanent native ffatest mode file. Reuse native FFA
phases/scoring/results, actor-preset weapon overrides with
`allowed_body_parts=["head"]`, weapon registry presets and shared movement
configs before adding new generic capabilities.
Rationale: The user requires the mode to live in My Creations and be editable
through the creation/Luau workflow while reusing existing server authority.
Context: issue-66dded389b23; user context `ctx-ed59b37555b8`.
Falsifiable check: creating `ffatest` from the template writes working
map/mode/scripts, Play resolves mode `ffatest`, and native FFA phase/score
events use the mode settings.

### 2026-12-21 — Mode-scoped camera/head hitscan origin

Decision: Add an optional mode-level `aim.origin` policy with values `muzzle`
(shared default) and `camera` (opt-in). ffatest sets `aim.mode="crosshair"` and
`aim.origin="camera"`, so its first-person hitscan trace begins at the
camera/head and follows the visible crosshair while shared modes keep the
existing muzzle-origin behavior from `docs/specs/weapons/weapons.md`.
Rationale: R-HEADSHOT-03 requires the camera/head position as the first-person
gameplay origin and the user required "u see it = u shooting at it"; the
shared physical-aim viewmodel muzzle is attached to the third-person arm,
which placed ffatest shots several meters ahead of the camera, missed
crosshair targets, and triggered muzzle-clearance blocks near the floor.
Context: issue-66dded389b23; user context `ctx-33b684b31f0e`.
Falsifiable check: `client.gamemode.presentation.applied` reports
`effective_aim_origin="camera"` for ffatest; a torso shot applies zero damage
and a head shot produces authoritative hit, damage and kill credit.

### Open conflicts still flagged for implementation review

- Rifle cadence: 0.03 s vs 5 ticks; implementation uses a provisional 5-tick
  default (`fire_delay=0.0833333`) and exposes the field for review.
- AWP charge interpolation/reset/unscoped behavior remains unresolved; current
  implementation uses the existing hitscan weapon owner with a 60-tick fire
  delay, not a new charge curve.
- Exact competitive boy/girl asset IDs: provisional pair `abusiveboy` and
  `abusivegirl3`; dimension/hit-volume normalization still requires proof.
- Simultaneous threshold, empty-session, disconnect and respawn policies remain
  native FFA defaults pending review.
- Eight-actor composition is configurable in the Luau script; expanded test
  still requires live proof.

## Luau movement, FOV and animation direction

Status: proposed extension. The user wants slower Counter Strike style movement,
editable FOV and more stable, distinct animation, with the existing body GLBs
reused. Context `ctx-8609dc495549`.

### R-HEADSHOT-08 — Movement policy

Luau owns the mode's movement choices and tuning. Use the existing shared
movement simulation for collision, integration and server authority. Expose
validated mode-scoped parameters for ground speed, acceleration, deceleration,
friction, air control, jump timing and crouch speed. Ground input must use
ground rules only. Air strafing applies only while airborne. The slower profile
must be selected by this creation without changing default MiMITA movement.

The current template selects `movement_preset=ffatest` through the actor preset.
`movement-ffatest.json` currently uses `movement_mode=mimita`, so its
Source-only tuning is inactive. `npc.set_move_input` controls NPC input and
does not establish a player movement policy API.

Use one validated policy revision on the server and predicting client.
Apply revisions at an agreed tick boundary and restore the previous policy
on exit. Expose errors for unsupported values. If Luau chooses state-dependent
policies, both sides must receive the same resolved state and revision.
Do not run arbitrary server-only decisions in the client prediction path.

### R-HEADSHOT-09 — Camera FOV

Luau selects the creation's base FOV and aim transition policy. Expose bounded
values for base FOV, aim scale and transition duration through the existing
camera owner. The client renders the effective FOV and restores the previous
setting on exit. The current actor preset forces FOV 100 and first person.
`camera.shake` is not a FOV setter. Define precedence with actor presets so
the camera has one effective FOV owner.

### R-HEADSHOT-10 — Authored animation policy

Reuse the existing boy/girl GLB meshes and rig part mappings. Luau selects
authored idle, walk, crouch, jump and land clips, transition durations and
layer weights for this creation. Reuse the existing animation registry and
fixed-tick pose evaluator. Existing avatar animation profiles support shared
clips and `poseComposition=authored_only`; audit which procedural layers
remain active before enabling the mode policy.

Use the same state and clip revision for local, remote and NPC actors.
Blend transitions from the previous evaluated pose, preserve phase where
appropriate, and interpolate fixed-tick poses for rendering. Keep the
authoritative pose and hit volumes on the shared fixed-tick owner. Avoid
resetting clip time on every frame or overriding authored limbs with the
default procedural gait. First-person local-body visibility is a separate
presentation policy.

### Verification and open values

Expose the effective movement policy, FOV, clip/state, blend weight and
revision in bounded diagnostics. Compare player prediction with server
movement, ground versus air behavior, transition continuity and restoration
after leaving the creation. Check both avatar rigs and remote/NPC animation.
Test live edits and invalid-edit rollback. Record a pinned run and human
visual review for stability.

Exact speeds, FOV defaults, clip assets and blend durations need tuning.
Proposed APIs are capability work until the registry and native consumers
prove they exist. The requested Lua control is not yet runtime-proven.

### 2026-12-21 — Luau presentation and movement

Decision: Move ffatest policy selection and tuning toward Luau, reuse body
meshes, and author a more stable mode-specific animation set.
Rationale: Creators should be able to change the feel in the game without
editing C++ or changing the default mode.
Context: `ctx-8609dc495549`, issue-66dded389b23.

### 2026-12-21 — ffatest motion policy migrated to Luau

Decision: the ffatest template script owns movement tuning, base/aim camera
FOV and animation state/layer composition through `motion.set_policy`
(`docs/specs/movement/luau-player-npc-motion.md`); the ffatest template mode
and actor preset no longer select competing `movement_preset`, `camera_fov`,
`camera.aim_fov`, or forced FOV settings. Exact values are creator-editable
tuning choices in `config/world-projects/templates/ffatest/scripts/main.luau`.
Rationale: live creator edits must take effect without a C++ rebuild and
default modes must remain unchanged. Context: `ctx-8609dc495549`,
issue-66dded389b23, issue-f7861e3563d0.
Falsifiable check: a live script edit changes ffatest player/NPC speed, FOV
and clips while another mode reports no active motion policy and keeps its
default movement config.

### 2026-12-22 — ffatest motion policy runtime proof

Status: runtime-proven on game-DLL generation 1465
(`game-dll-20261222T000901883904Z-a9952b`, SHA-256
`a23bc518a80970dd18234fcd2808c0b79517e008896d86d90457dfc1c0a6894a`) with
main scenario run `20261222_000958` (PASS 17/17) and default-mode run
`20261222_001116` (PASS 7/7). The live script save changed policy revision
1 (6.5 m/s, FOV 95) to revision 2 (12.0 m/s, FOV 110, edited idle/walk clips)
without a rebuild; compile-error and range-invalid saves were rejected while
retaining revision 2; restoring the template produced revision 3 and
`camera.policy.restored` 95 -> 100 on Play Test exit. Clean post-teleport
reconciliation windows reported zero corrections and zero hard corrections.
Details and measurements: `docs/specs/movement/luau-player-npc-motion.md`
"Runtime proof (2026-12-22)". Human visual review (Gate 2) remains pending.

### 2026-12-22 — NPC attention and cosmetic timing clarification

Context `ctx-6b8bd62512aa`, issue `issue-66dded389b23`.

For R-HEADSHOT-06, NPCs should participate with both humans and other NPCs.
When no retaliation target is held, select an eligible opponent at random.
When an NPC is damaged by a participant, prioritize that participant. If a
different participant subsequently damages the NPC, retain the original human
target when that human is still eligible. Define and expose the retention
duration and release conditions before implementation. Dead, disconnected or
otherwise ineligible targets must be released. Record target selection and
release reasons so human-versus-NPC and NPC-versus-NPC cases can be checked.

For R-HEADSHOT-07, creators need editable cosmetic tracer appearance and a
client-side delay measured in client ticks. The effect should preserve actor
attribution. Cosmetic timing must not change authoritative outcomes. Validate
zero and nonzero delays and ensure effects do not appear after their lifetime
or after leaving the creation.

The reported lack of NPC engagement is unverified for ffatest in this review.
Recent dev-loop state referenced run `20261222_003533`, mode `current`, map
`funworld3`; process liveness could not be verified by native discovery.
This run does not establish ffatest behavior. Runtime investigation remains open.
