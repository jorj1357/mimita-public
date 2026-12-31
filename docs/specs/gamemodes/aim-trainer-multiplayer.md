# Multiplayer Luau Aim Trainer

Status: draft for human review. Issue `issue-61d8a9f0c427`, context `ctx-672df5ed7eaf`.
Audience: creators, gameplay and networking engineers, and QA.
This specifies the desired game. It does not certify any implementation.

## Intent and reuse

Build an editable world creation with a screen button opening an Aim Trainer menu.
Author the menu, modes, presets, bot policy and tool rules in Luau from the in-game
Map Editor. Keep engine primitives reusable by other creations. Preserve the
existing [trainer](aim-trainer-luau.md) and reuse its scenarios and statistics.
Use the existing [Luau host](../mods/luau-scripting.md), GUI, actor, movement,
combat, physics and networking owners. Inspect the FFA test creation for motion
policy and NPC setup. Native code supplies missing general capabilities through
reviewed bindings. Creators own rules and tunable values.

## Session and menu

The host chooses shared, private or mixed practice spaces. Players choose
their own mode by default. The host can propose a forced shared mode and
players can vote against that override. The server owns vote eligibility,
outcome and the applied revision. Confirm quorum, timing and tie rules before
implementing the vote. A private practice space can coexist with a group
space in the same server.

The [proof contract](aim-trainer-multiplayer-proof.md) maps each requirement
to observable events, negative cases and live checks.

### R-AIM-MP-01 — Visible GUI and authority

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | trainer menu | Luau GUI host `src/luau/luau-app-ui.cpp`, server Luau host | - | 2026-12-28 |

The client draws an accessible screen button, opens and closes the menu on
activation, releases and restores gameplay cursor capture, and supports pointer
and normalized navigation/activation actions. Settings show pending, accepted
and rejected changes. Ordinary participants can change personal practice
preferences. Only the host can change shared settings such as friendly fire,
allowed tools, NPC counts and difficulty. The server derives identity from the
connection, checks permissions and validates values on every request. Host
identity and password verification use the existing session authority.

Use the existing private server join flow when available. A join password is
optional and distinct from host permissions. Never replicate or log passwords.
Late joiners receive the current authorized settings and revision. Other clients
see the accepted shared state. Disconnect and reconnect cannot retain privileges
without a fresh server check. Host departure follows the existing session policy
and must not grant authority to an arbitrary client.

Numbers: proposed `trainer.session.max_players` target 100; host selects the
server limit. Record measured capacity and supported hardware separately.
Good events: `aim.gui.rendered` (widget, rect, frame), `aim.gui.activated`
(widget, input, frame), `aim.settings.requested` (request, revision, sender),
`aim.settings.applied` (request, revision, changed fields), `aim.settings.received`
(client, revision), `aim.session.joined` (role, protected flag, revision).
Bad events: `aim.settings.rejected` (reason, request), unauthorized apply,
duplicate activation, leaked secret, stale revision accepted.
Falsifier: a non-host changes shared settings, a click fails to change the visible
menu, or a late joiner sees a different accepted revision.

### R-AIM-MP-02 — Modes and settings

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | practice modes | creation Luau, existing actor and physical part owners | - | 2026-12-28 |

Mode 1 offers moving NPC strafe practice. Host controls NPC attacks, aim error,
attack frequency, allowed loadouts, movement profile, health and count. Each
participant has independent scores. Support the earlier one-NPC duel with
opposing spawn positions and immediate respawn on elimination. The server
owns each participant's spawn assignment and avoids duplicate NPCs. The
host selects the isolation policy. All players may share one space, each may
have a private space, or groups and private spaces may coexist. Friendly fire
is a host option scoped to the selected session.

Mode 2 places spheres on a wall approximately 50 m away. Creators set count,
size, seed, allowed X/Y/Z axes, speed and bounds. Only enabled axes move. The
center remains inside the configured bounds; decide separately whether the whole
radius must remain inside. Support the existing FFA rifle and the beam tool.

Numbers: `trainer.targets.distance_m` default 50; `count`, `radius_m`,
`bounds`, `axes`, `speed_mps`, `seed`, and `trainer.npc.*` live in the
creation configuration.
Good events: `aim.mode.started` (mode, session, owner), `aim.target.sample`
(target, center, bounds, axes), `aim.npc.configured` (actor, profile, health,
allowed set, aim error, attack rate), `aim.score.changed` (player, cause, totals),
`aim.respawned` (actor, assigned side, position, death and spawn ticks).
Bad events: `aim.target.bounds_violation`, `aim.npc.policy_violation`,
duplicate target or score, cross-session score change, wrong-side respawn.
Falsifier: a target leaves its center bounds, a disabled axis changes, or a
participant changes another participant's score.

## Reusable tools

### R-AIM-MP-03 — Continuous beam and existing rifle

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | beam practice | Luau tool rules and shared combat/presentation owners | - | 2026-12-28 |

The beam uses the accepted camera origin and forward direction. Its gameplay
query has zero radius and affects at most the first NPC. A light-blue visible
line represents the same ray and
ends at the first accepted contact or maximum distance. While held, each
authoritative simulation tick consumes one ammo and applies one damage to an
eligible intersected target. There is no extra damage for rendering frames.
Clip and reserve each start at 999999. Use the existing FFA rifle as a separate
selectable tool through its normal owner.

Numbers: `beam.damage_per_tick=1`, `beam.clip=999999`,
`beam.reserve=999999`, configurable range and presentation width.
Good events: `aim.beam.sample` (tick, origin, direction, hit, ammo before/after,
damage id), `aim.beam.rendered` (ray id, endpoints, color).
Bad events: `aim.beam.duplicate_damage`, `aim.beam.mismatch`, negative ammo.
Falsifier: over N accepted intersecting ticks the target loses anything other
than N damage, absent other damage or healing, or visual width changes hits.

### R-AIM-MP-04 — Scoped precision

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | scoped tool | Luau tool rules, camera/motion and combat owners | - | 2026-12-28 |

Scope enable is a normalized action. On the accepted tick, scope view, sensitivity
and maximum movement speed become 0.5 times their unscoped values. While scoped,
charge advances to full over 60 simulation ticks. Firing resets charge on that
tick and charging resumes automatically on subsequent scoped ticks. An accepted
shot uses the charge at firing, produces camera punch, and applies the
corresponding body or head damage. Damage received produces existing view punch.
NPCs use the same tool state and charge rules. Unscoping clears charge by
default. Unscoped fire uses minimum charge and damage.

Numbers: `scope.charge_ticks=60`, `scope.fov_scale=0.5`,
`scope.sensitivity_scale=0.5`, `scope.speed_scale=0.5`, body 15 to 75,
head 45 to 225. Linear interpolation is the proposed default.
Good events: `aim.scope.changed` (actor, tick, effective scales),
`aim.scope.charged` (elapsed, fraction), `aim.scope.fired` (charge before/after,
region, damage id), `aim.view_punch.applied` (cause, local client).
Bad events: `aim.scope.charge_invalid`, `aim.scope.damage_mismatch`,
duplicate damage or client/server charge disagreement.
Falsifier: full charge is reached early or late, or a shot fails to reset it.

### R-AIM-MP-05 — Charged physical projectile

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | charged bow | Luau tool rules, shared physical projectile owner | - | 2026-12-28 |

Holding normalized fire charges the bow. Release fires once, with at least one
tick of charge for an accepted short press. There is no scope change. Maximum
movement speed is halved while charging. The projectile follows gravity. The
visible sphere and authoritative swept collision use the same radius and pose.
The first contact sticks to the actor or world and applies damage at most once.
The stuck visual expires after approximately 60 client presentation ticks.
The server owns collision, charge and damage; clients may predict presentation
and reconcile to the authoritative projectile id and result.

Numbers: `bow.charge_ticks=60`, speed 10 to 50 m/s, body 20 to 80,
head 50 to 200, `clip=999`, `reserve=9999`, `stuck_visual_ticks=60`,
configurable radius and gravity. Linear interpolation is proposed.
Good events: `aim.bow.charged` (actor, ticks), `aim.projectile.created`
(id, radius, speed, tick), `aim.projectile.contact` (id, point, target, radius),
`aim.projectile.resolved` (id, damage id or none), `aim.projectile.expired`.
Bad events: `aim.projectile.visual_mismatch`, `aim.projectile.duplicate_damage`,
`aim.projectile.tunnel`, contact after expiry.
Falsifier: a visible sphere contact misses the corresponding authoritative sweep,
or a single projectile damages twice.

### R-AIM-MP-06 — Reusable grapple tool

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | grapple | Luau tool rules, shared projectile and constraint/movement owners | - | 2026-12-28 |

The independently equipable tool has a physical model. Its visible projectile
falls under gravity and attaches on first contact with an actor or world
position. A visible rod or beam
connects the owner to the hook while pulling toward the anchor with a
configurable maximum speed. A sphere is an acceptable hook placeholder. Release,
invalid anchor, owner death and tool removal end the pull and remove visuals.
Use the same tool in other creations and for NPCs. Attachment follows the
contacted actor when the anchor moves.

Numbers: `grapple.max_speed_mps=50` proposed, configurable projectile and
constraint parameters.
Good events: `aim.grapple.attached` (owner, anchor, contact id),
`aim.grapple.pull` (speed, cap, distance), `aim.grapple.released` (reason).
Bad events: `aim.grapple.speed_exceeded`, `aim.grapple.orphan`, duplicate pull.
Falsifier: pull exceeds the cap or continues after release.

## NPC parity and measurement

### R-AIM-MP-07 — Shared actions and smoothness

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | bots and analytics | Luau policy, shared actor input and metrics owners | - | 2026-12-28 |

NPCs use the same tool state machines and validation as players, including
scope, bow charge and grapple. Author left/right, mirror and anti-mirror
strafe policies, with configurable aim error, attack frequency and movement
profiles. Mirror policies use observed player movement and bounded reaction
delay. Attack disabled means no accepted NPC attacks. Store per-player accuracy,
tracking, damage, acquisition and aim smoothness over time. Smoothness samples
view direction on a fixed timeline, reports angular velocity and changes in
velocity, and records sampling rate and invalid gaps. Separate raw aim from
camera punch and deliberate target switching. Show trends alongside accuracy.
Show smoothness as personal feedback that the player can share later by choice.
Do not rank players from an unvalidated score.

Numbers: configurable `npc.*`, `metrics.sample_ticks`,
`metrics.window_ticks`, `metrics.gap_ticks`; publish units and aggregation.
Good events: `aim.npc.action` (actor, policy, accepted action, tool, tick),
`aim.metrics.window` (player, samples, gaps, angular units, accuracy, smoothness).
Bad events: `aim.npc.action_rejected` with unexpected reason,
`aim.metrics.invalid`, private samples exposed to other players.
Falsifier: identical recorded aim input produces different scores at different
render rates, or an NPC bypasses the common tool rules.

## Replication and proof

The server owns session revision, permission, accepted input, simulation,
damage, ammo and scores. Clients own menu drawing, immediate local feedback and
interpolation. Reconcile predicted presentation by action id and server tick.
Send bounded state changes and relevant snapshots, with interest management
for independent arenas. Do not broadcast raw per-tick aim or secret settings.
Use one clock mapping for client presentation and server ticks. A client frame
cannot create an extra authoritative action. At 100 participants measure tick
time, bandwidth, UI latency, memory and replication fanout under declared load.
Capacity remains unproven until measured.

Events above are proposed contracts. Use bounded edge events and sampled
aggregates with session, actor, request/action id, tick and revision where
applicable. Existing events should be reused when their semantics match.
Never log credentials or raw private input streams. Expected rejection events
are good evidence in negative tests. Unexpected rejection or missing evidence
fails the relevant proof.

### Event ownership split (2026-12-28)

Native owners emit authority and engine facts. Creation scripts may emit only
visibly script-owned telemetry through `log.event(name, fields)`, which writes
`luau.script.event` with `producer: "luau_script"`, `script_id`, `context`,
`session_id`, `tick`, `name` and bounded `fields`. A script name may not use a
reserved native prefix (`luau.`, `gui.`, `session.`, `network.`, `server.`,
`combat.`, `weapon.`, `motion.`, `camera.`, `npc.`, `tool.`, `metrics.`), and a
script event can never impersonate an authority fact.

Canonical native events:

- Session authority (`luau.session.*`): `joined` (player, role, protected,
  revision, tick), `role_changed` (player, old_role, new_role, reason, tick),
  `request.received` (request, player, action, tick),
  `request.applied` (request, player, action, revision, tick),
  `request.rejected` (request, player, action, reason, revision, tick),
  `state.received` (client, revision, tick), `vote.opened`/`vote.cast`/
  `vote.resolved` (proposal, player/choice or outcome, deadline_tick,
  revision, tick), `cleaned` (reason, tick). These replace `aim.settings.*`,
  `aim.session.joined`, `aim.session.role_changed`, `aim.vote.*` and
  `aim.arena.assigned`; arena/mode/settings payloads travel in the validated
  request/state revision.
- GUI (existing owner `LuauAppUi`): `gui.rendered` (bounded edge sample:
  script, app, widget, type, rect, frame, tick), existing
  `gui.button.clicked`, `gui.widget.focus`, `gui.checkbox.toggled`,
  `gui.slider.changed`, `gui.text_input.changed`, `gui.window.cursor_mode`,
  `gui.widget.hover`, `gui.scroll.changed`, and `map-editor.gui.*` for
  map-authored GUI. GUI events carry frame/tick and request/session fields
  where applicable. `aim.gui.rendered` maps to `gui.rendered`; `aim.gui.activated`
  maps to `gui.button.clicked`/`gui.widget.focus`; `aim.gui.menu_changed` and
  `aim.input.context` are script-owned `luau.script.event` observations
  corroborated by native cursor/mode/state events.
- Tool and action owners (`luau.tool.*`): `action` (actor, actor_kind, tool,
  action, tick), `modifiers` (actor, movement/fov/sensitivity scales, reason,
  tick), `scope.changed`/`scope.charged`/`scope.fired`/`scope.charge_invalid`/
  `scope.damage_mismatch`, `view_punch` (cause, client, actor, tick),
  `beam.sample`/`beam.rendered`/`beam.duplicate_damage`/`beam.mismatch`,
  `bow.charged`/`bow.fired`/`bow.cancelled`,
  `projectile.created`/`contact`/`resolved`/`expired`/`rendered`/
  `visual_mismatch`/`duplicate_damage`/`tunnel`,
  `grapple.attached`/`pull`/`released`/`rendered`/`speed_exceeded`/`orphan`.
  Damage reuses existing `server.damage.applied`/`rejected`,
  `server.projectile.contact`, `combat.hit.resolved`, `weapon.shot.hit` and
  `luau.combat.hit` with actor/body-region/tool/damage-id fields added where
  missing.
- Metrics/feedback/load (`luau.metrics.*`): `window` (player, samples, gaps,
  sample_ticks, angular units, accuracy, smoothness, tick), `invalid`,
  `feedback.created`/`shared`/`received` (privacy/consent fields), and
  `load.window` (participants, tick p50/p95/p99, bandwidth, memory, errors,
  dropped samples, duration).
- Creation telemetry (`luau.script.event`, producer `luau_script`) covers
  creation-owned facts such as `aim.mode.requested/started`, `aim.target.*`,
  `aim.score.changed`, `aim.respawned`, `aim.npc.configured/policy/action`, and
  `aim.session.cleaned`; native events corroborate the operation that changed
  state. Proof rows use these canonical names.

GUI acceptance requires a real visible client, a human clicking the button,
and matching rendered, activated, server decision and replicated result events.
Capture before/after screenshots and journal paths. Repeat with a non-host,
keyboard/controller action and a second client. Automation can supplement
the human check. A widget creation log alone does not prove a click.

## Decision log

2026-12-28, `ctx-672df5ed7eaf` / `issue-61d8a9f0c427`. Preserve creator-owned
Luau and in-game editing as the goal. Reuse native simulation and authority
owners to avoid duplicate damage, physics and networking. The linked handoff
tracks current capabilities and open decisions.

2026-12-28, context `ctx-6cb8d6fd1bfa` / `issue-61d8a9f0c427`. The creator
confirmed host-selectable shared, private and mixed spaces. Players choose
modes individually and may vote against a host's forced mode. The beam affects
one NPC, unscoped sniper fire uses minimum charge, grapple attaches on first
contact, and smoothness is personal feedback shareable later. These choices
keep practice flexible while preserving server authority.

2026-12-28, `issue-61d8a9f0c427` planning answers (recorded in issue
interpretation findings). Host departure freezes shared settings and the server
continues without automatic promotion; existing session policy may still end
the session, and any reconnect/promotion needs a fresh server check. Host
override vote: simple majority of connected non-host eligible voters, one vote
each, 15 s server-tick window, early close when all eligible voted, tie keeps
the host proposal, disconnect removes the vote; server owns eligibility and
outcome. Beam: consume one clip ammo on every accepted held tick including
misses, miss deals no damage, empty clip stops the beam. Unscoping clears charge
to zero; unscoped fire uses minimum charge. Bow charge cancels without firing on
unequip/switch/death/disconnect; short presses still get at least one tick of
charge; stuck visual expires after 60 client presentation ticks. Feedback is
private by default; sharing is explicit per metrics window, revocable, and
never shares raw aim samples unless separately opted in. Wall targets keep the
whole sphere radius inside bounds (center inset by radius per axis). Private
and mixed spaces use the same shared world/simulation with per-player
visibility/interest filtering on physical entity replication and snapshots.

2026-12-28, `issue-61d8a9f0c427` T1 event ownership split. Native owners emit
authority facts under `luau.session.*`, `luau.tool.*`, `luau.metrics.*` and the
existing GUI, network, damage and projectile events. Creation scripts emit only
visibly script-owned `luau.script.event` telemetry through `log.event`, with
reserved native prefixes forbidden. The proof contract uses these canonical
names; proposed `aim.*` names map as described above. Context:
`issue-61d8a9f0c427`.


2026-12-28, `issue-61d8a9f0c427` integration findings (contexts/generations
1705-1709). The resident host EXE owns a private layout of `ServerPlayer` via
`host-server-entity-adapter`; do not add or reorder fields in `ServerPlayer` or
`ServerInput` without rebuilding the EXE. DLL-only secondary held/pressed and
duel-spawn-yaw state lives in `network/server-player-aux.h` keyed by player id.
Native aimtrainer mode countdown/active respawn resets must not relocate
script-owned player or NPC spawns; `server-gamemode.cpp` early-returns spawn
ownership for `matchMode == "aimtrainer"` so creation scripts own arena poses.
Scenario/terminal scheduled input may bypass the physical cursor-capture gate
for deterministic isolated runs while real cursor capture stays enforced.

2026-12-28, `issue-61d8a9f0c427` known proof limits at handoff. Cleanup on
`mapeditor return` emits session/tool/actor cleanup but not `luau.script.stopped`
or `luau.script.cleanup` (the latter only fires with owned parts); creator fork
still needs mode.json copy for a forked aimtrainer project to play as
aimtrainer. Load-stage runs measured only single-participant windows, so staged
8/32/100 participant capacity remains unproven pending a real multi-client
driver and budgets. Human visual/multiplayer acceptance remains pending.
