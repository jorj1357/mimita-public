# Luau-authored Team Deathmatch

Status: target contract; migration in progress under `issue-734b62c71cd1`.
Owner: Team Deathmatch mode behavior (Luau project) over reusable native
primitives.
Companions: [Team Deathmatch](teamdeathmatch.md),
[Gamemodes](gamemodes.md), [Luau scripting](../mods/luau-scripting.md),
[Luau movement and animation](../movement/luau-player-npc-motion.md),
[NPC behavior](../npc-behavior/npc-behavior.md),
[Animation ownership](../animations/animations.md),
[Weapons](../weapons/weapons.md).

## Purpose

Selecting the normal `Team Deathmatch` entry from the game menu must run the
recognizable RED-versus-BLUE match, while editable Luau owns the mode's
decisions and authored behavior. Native code supplies reusable, validated
rendering, physics, collision, navigation, damage, networking and server
authority primitives. Native code must not retain a second TDM policy that
competes with the Luau owner after a behavior has migrated.

## Ownership boundary

| Area | Luau owner | Native primitives |
|---|---|---|
| Match lifecycle | phases, timers, countdowns, results, map pick/vote, round transitions | replicate state; apply phase-driven spawn/freeze/reset operations; authorise requests |
| Teams and scoring | roster policy, team assignment, score and win/timeout decision | validated team membership, actor state, kill/damage facts, replication |
| NPC behavior | target choice, navigation destination, combat decisions, move input | navigation queries, shared movement kernel, physics, collision, weapon execution |
| Movement | shared movement/action policy values selected by mode | one shared movement kernel, validation, client prediction and replication |
| Animation and limbs | which rig nodes move and their local transforms | skeleton, validation, final pose writer, client presentation and replication |
| Weapons | weapon model/animation/effect definitions and gameplay policy for revolver, shotgun, rocket launcher | projectile/explosion primitives, collision, damage authority, ammo/runtime safety, replication |
| Live edit | server script revision and preserved/reset state | validate, activate at a safe fixed tick, reject with last-good retention, sync clients |

The normal mode ID remains `tdm`. The Luau mode project is bundled and loaded
automatically for that mode; it is not a second competing menu mode. During
migration a native fallback may remain, but each slice records exactly which
responsibility has moved and which native path is still temporary.

## Rules

### `R-TDM-LUAU-HOST-01` — Host Public starts the TDM lifecycle

The bundled Team Deathmatch creation has a working `mode.json` seeded from
the TDM mode definition when absent. Existing creator-authored mode files
remain untouched. Host Public resolves this file to `tdm`, starts the
authoritative server and loads the Luau policy. It retains the creation map
through repeated rounds. A five-second intermission precedes the three-second
countdown, GO, active play until the time or score limit, and five-second
results. The next intermission starts another round. The existing roster
owner fills vacant slots to five actors on each team.
The HUD receives the score and time limits
from the same Luau match settings and starts its clock at active play.

Proof: `map-editor.playtest.started` has `public_host=true` and
`mode_id=tdm`; `gamemode.creation-mode.loaded` and
`luau.tdm.project_loaded` identify the mode and script. Match commits and
phase events show intermission, countdown, GO, active, results and the next
intermission. Roster events show four allied and five opposing NPCs for one
human. A missing or invalid mode file must be visible in diagnostics.

### `R-TDM-LUAU-PROJECT-01` — Bundled TDM project and identity

The server loads the editable `scripts/modes/tdm/init.luau` source into a
bundled `tdm-luau` project when the authoritative mode is `tdm`. The project
and script hash are reported in journal events. Existing explicit project
overrides are preserved. Missing, unreadable or invalid bundled source leaves
the normal native TDM path usable and emits a bounded failure event.

Proof: `luau.tdm.project_loaded` (or the existing bounded project-load event)
contains `mode_id=tdm`, `project_id=tdm-luau`, script path and source hash;
`luau.script.loaded` names the same script. A bad bundled edit preserves the
last valid script and does not stop the match.

### `R-TDM-LUAU-MOVEMENT-01` — Shared movement preset

TDM selects the existing `source` movement preset through the mode's
`movement_preset` setting. The preset resolves to
`config/movement/movement-source.json` through `MovementJsonConfig`.
The TDM script clears its previous motion policy once on startup so its
former inline movement values cannot override the preset. NPC input remains
Luau-authored. Other modes retain their settings.

Proof: server actor movement profile and client
`client.movement.profile.applied` identify `source`; effective movement
samples must match the preset on both sides. A missing preset or a surviving
inline movement policy is a failure. Verify in a TDM run after starting the
mode with the updated definition.

Decision log — 2026-12-31, context `ctx-79ff0a020728`: select the existing
source JSON preset for TDM as requested. Rejected copying its numeric values
into Luau because subsequent JSON edits would diverge. The check is a TDM
run with source profile events and matching effective movement samples.

### `R-TDM-LUAU-NPC-01` — Authored NPC targeting and movement decisions

For living TDM NPCs the script selects a hostile target and a destination
sector. Outside engagement range it submits that destination through
`npc.request_goal`; native navigation computes the validated path and the
shared movement kernel executes it. Within engagement range the script owns
the close-range orbit input through `npc.set_move_input`. Every request is
bounded by duration and linked to native application/outcome events. Dead
actors receive no submit. When the script stops owning an NPC, its prior
scripted goal/input expires or is cleared rather than persisting.

The policy spreads teammates across targets by adding a load penalty when a
hostile is already targeted, assigns each NPC a stable ring sector around its
target, and adds a separation offset from nearby same-team actors before
sending the goal. A bounded progress check counts consecutive decision
windows with less than 0.12 m of planar movement while outside engagement
range; eight such windows (0.8 s at the 0.1 s refresh) rotate that actor's
approach sector by 90 degrees, request a fresh goal, and emit
`TDM NPC detour actor=<id>` once. The count resets when movement resumes.

Proof: `luau.world.npc_goal` and `npc.goal-changed`/`npc.nav.result`
correlate the chosen destination sector and native route; close-range
`luau.world.npc_move_input` and `npc.move-input.applied` correlate the orbit
input; stuck and detour events are bounded. Editing target selection,
destination sector or movement policy in the script changes decisions after
reload without a C++ rebuild. Measurements are computed from server
positions (`npc.move-input.applied`, `npc.nav.result`, `npc.goal-changed`),
destination `npc.nav.result` cells and native stuck events:
nearest-neighbor p05/median/min, overlaps below 1.2 m, unique goal and nav
cells per actor, and `npc.stuck-episode`/`npc.corner-stuck`/
`npc.movement-progress-failed`/`npc.stuck-recovery` counts. Good evidence has
non-zero distinct destination cells for every moving NPC, wider spacing and
fewer overlaps than the baseline, fewer progress failures/corner-stuck/
recovery events than baseline, bounded script detours below the baseline
progress-failure count, and no detour loop by one actor.

### `R-TDM-LUAU-RIG-01` — Shared limb ownership for all actors

For TDM, claim every available living actor's full pose at the first script
tick that exposes its rig. Submit a complete pose for each claimed actor on
each configured pose refresh, using the same tick for the whole roster. The
existing full Luau claim suppresses legacy pose layers. Client application
starts from the rig rest transforms for every node before applying the six
authored limbs, so unlisted nodes cannot retain legacy animation. Keep the previous
valid pose on rejection and interpolate replicated poses through the existing
client presentation owner. Derive pose phase from the server world clock so
a script reload does not reset the wave to its starting phase. Keep a
Luau-authored death hold for claimed dead actors and blend back to the live
pose on respawn, so a full claim does not release to legacy death rotation or
ragdoll when an actor dies. Mode-5 pose packets carry the actual server tick,
ownership mask/revision and all authored local channels; clients sample them on
the actor root's server-tick presentation clock and suppress legacy writers for
fully owned local and remote actors (R-ENTITY-POSE-08).

Decision log — 2026-12-31, context `ctx-d1346ed9b04e`: the current script staggers three pose submissions
across a ten-actor roster, producing uneven per-actor sampling. Select a
whole-roster refresh. Raising the refresh rate alone leaves the stagger.
Verify with a visible TDM run, per-actor pose revisions and client
`luau.pose.received` samples. Legacy contribution must remain zero and
human review must confirm continuity.

The same `animation.claim` / `animation.set_pose` surface controls individual
rig nodes for both players and NPCs. Submitted poses are complete owned-node
local poses; unknown nodes and invalid values reject atomically while last
valid pose remains. The native skeleton owner remains the sole writer.

Dedicated-server actors intentionally have no render skeleton loaded. For those
actors the shared rig contract exposes the canonical six-limb virtual rig
(`torso`, `head`, `leftArm`, `rightArm`, `leftLeg`, `rightLeg`, rig hash
`virtual-canonical-6`). Claims validate those names atomically; the server
replicates each limb's authored local Euler rotation through the existing
six-limb pose wire (`RAGDOLL_NET_LUAU`), and every client applies the local
delta to its own skinned player or NPC replica at the declared pose delay.
This keeps one authoritative pose owner without forcing the server to load
render meshes. Unknown nodes still reject atomically, and capped limit above
applies per actor.

Proof: `anim.script.activated` for a player and an NPC in one TDM run;
`anim.script.pose_applied` includes actor, rig hash, script hash, revision,
node transforms and `legacy_contribution=0`; a live edit changes one named
limb and produces a new applied pose revision. Client-visible convergence is
claimed only when the replicated presentation path emits its own proof.

### `R-TDM-LUAU-LIFECYCLE-01` — Luau-owned lifecycle and scoring

The mode script owns phase selection, durations, round transitions, map
selection/voting, team score decisions, win/timeout decisions and respawn
scheduling. Native code validates and applies the resulting state, resets
physical actors when a round begins, and replicates the authoritative phase,
score, timer, winner and roster. Same-team kills do not score. A timeout
without the configured score winner resolves as a stalemate unless the mode
declares another rule.

Proof: events show script revision causing periodic intermission, frozen
countdown, GO, active, results and repeated rounds; score and result fields
match the authoritative packet state on two clients; a script edit changes
the next transition; an invalid edit leaves the prior revision active.

Map candidates are either registered map IDs (`config/maps/<id>.json` plus
`assets/maps/<id>.glb`) or authored project map IDs written as
`project:<project_id>`. The server reads the project's `working/map.json`,
uses the constrained `arena1` base world, applies the authored geometry to
both server physics and the existing authoritative map-config snapshot, and
replicates the same map ID to every client. A client with no local project
copy loads the `arena1` base from the snapshot's `creation_base_map` marker.
The server validates the project before queueing the map change; an unreadable
or missing project map is rejected without changing the current map. After a
successful swap the server emits `map.swap.applied` with the map ID, base
world and tick, and `network.mode.active` on both clients reports the same
new map ID. The hosted-creation map-retention rule remains in force for the
bundled TDM creation; ordinary TDM votes may select a project candidate.
The server-only read capability `game.project_maps()` enumerates saved
authored world projects whose `working/map.json` is readable, returning
`{id, map_id="project:<id>", title}` entries and excluding internal runtime
projects (`tdm-luau`, `settings-ui-runtime`, `updater-ui-runtime`). The TDM
script appends these candidate IDs to `CONFIG.maps` (deduplicated, capped at
8 vote candidates) for every vote; the client vote UI labels
`project:<id>` as `AUTHORED PROJECT: <id>` and still votes through the existing
`game.vote_map()` owner. Decision log 2027-01-01: reject hardcoding project
IDs into `CONFIG.maps` or letting the client read the host filesystem; reuse
the existing `WorldProjectStore` list/read owner and authoritative vote path.
Falsifiable check: with a saved authored project, `luau.game.map_vote_opened`
includes its `project:<id>` candidate, a real pointer click on that vote
button emits `luau.game.vote_map_sent`, and the selected project map loads on
server and both clients through `map.swap.applied`.

### `R-TDM-LUAU-WEAPON-01` — Authored revolver, shotgun and rocket launcher

Each weapon's model assembly, pose/animation, effects and gameplay policy are
defined by editable Luau. Native code validates the definition and executes
authoritative projectiles, spread, explosions, cooldowns, ammo and damage
through existing owners. Shotgun pellets remain independent; explosion damage
is server-authoritative. Removing or rejecting an authored definition restores
the documented baseline rather than silently mixing half a definition.

Proof: one complete weapon definition hash is used by server execution and
client presentation; attack, projectile, collision/damage and visible effect
events correlate; two clients observe the same authoritative outcome.

### `R-TDM-LUAU-BEAM-01` — TDM beam and five-actor teams

The editable TDM script configures the shared beam tool and equips living
players when enabled. Holding primary fire uses normal player input and the
server's existing beam collision and damage owner. NPC loadouts remain under
the existing TDM policy. The script's team capacities remain five per team.
The existing roster owner fills each team's vacant human slots with NPCs.
With one human on RED, RED has four NPCs and BLUE has five NPCs.

Proof: `luau.tool.equipped` and `luau.tool.action` identify the player and
beam, `luau.tool.beam.sample` identifies an NPC hit with positive
`damage_applied` and decreased `health_after`. Roster creation events and
the live actor roster establish four allied and five opposing NPCs. Invalid
tool configuration or equip must be visible in the script log. A script
edit can stop auto-equipping without changing the team capacity.

Runtime evidence: isolated run `20261230_055651`, generation 1714, loaded
source `d2f964dfa667…`. At tick 600 the roster created five team-0 NPCs and
four team-1 NPCs with one human on team 1. The tick-606 match commit counted
10 assignments at capacity 5/5. In a separate controlled phase of that run,
a temporary NPC was placed in the player's beam path. Player input produced
`luau.tool.beam.sample` and `luau.tool.damage.applied` at tick 27548,
damage ID `beam:1:27548`, reducing NPC 103 from 100 to 75. The original
script was restored at tick 27553. The controlled NPC placement does not
establish unaided aiming at a moving roster NPC. See
`docs/changelog/2026-12-30/20261230-tdm-beam.md`.

### `R-TDM-LUAU-HUD-01` — Luau-authored TDM HUD, scoreboard and results

The bundled client script (`scripts/modes/tdm/client.luau`, project doc
`tdm-client`) owns TDM HUD, scoreboard, results and map-vote presentation
through the existing `LuauAppUi` widgets, input focus/pointer owner and
`gui.rendered` / `gui.button.clicked` events. It reads the read-only
client-context `game.match_state()` (replicated `CommunityMatchClient` state
plus existing `MP_CONTEXT` roster names/states) and existing
`game.map_vote_state()` / `game.vote_map()`. It does not add a second score,
roster, timer, renderer or action owner. While the Luau HUD is active, native
TDM score/timer/phase/countdown/result presentation and the native Tab
player-list render are suppressed for TDM; native presentation remains the
fallback when the client script is not loaded/ready.

HUD widgets (`tdm_hud_*`) show mode/round, RED and BLUE names and scores, score
goal, time limit/time left, local team marker and the current phase
(intermission, countdown, GO, active, results). Holding Tab (`input.key_down`)
shows the `tdm_scoreboard_*` roster with both teams, participant names, local
marker, alive/dead state and team counts; releasing Tab hides it. During the
`results` phase the `tdm_results_*` overlay shows the authoritative winner or
STALEMATE, final score and next-round countdown, then clears on the next
intermission. The map vote (`tdm_vote_*`) keeps existing pointer and digit-key
selection; clicking a candidate emits `gui.button.clicked` and
`luau.game.vote_map_sent`, and the authoritative tally is rendered from
`game.map_vote_state()`. Client UI never mutates score, teams, phase or timer.

Persistence: the TDM bootstrap stores the bundled baseline hashes in
`working/tdm-seed.json` in the `tdm-luau` project. Existing working scripts
that still match the previous bundled baseline are replaced by a newer repo
seed; creator-edited working scripts are preserved across restart. A saved
valid client or server edit persists, replicates to both clients, and is
reported by its hash after restart. Invalid edits keep the previous valid VM
and presentation.

Good events: `luau.script.event` `tdm.hud.state` on state changes (phase,
scores, goal, time-left second, round, winner, `match_over`, local team,
participant count), `tdm.scoreboard.toggled` (open/close, row count),
`tdm.results.shown` (winner, scores), widget `gui.rendered` edges, vote
`gui.button.clicked` + vote-owner events, `luau.script.reloaded` for valid live
edits, `luau.script.failed` for invalid edits and `luau.tdm.project_loaded`
with the active script hashes. Bad events: native TDM HUD/scoreboard/Tab list
drawn alongside the ready Luau HUD; HUD score/phase/timer differs from the
server commit or peer client; scoreboard/result overlay stale after phase or
roster change; Tab remains open after release or steals gameplay input; vote
click does not reach the vote owner; invalid edit replaces the last-good
screen; restart overwrites a creator-edited TDM working script; client UI
attempts authority mutation.

Falsifiable check: in a pinned two-client TDM run, both clients emit matching
`tdm.hud.state` values against server `luau.game.match_commit` records; real
Tab down/up opens and closes the scoreboard widgets; results overlay appears
at results and disappears at the next intermission; a pointer click or digit
key on a vote button reaches the vote owner; a valid client-script live save
reloads both clients with changed visible HUD text/color without a rebuild;
an invalid save is rejected while the previous HUD keeps rendering; a server
restart loads the same edited client hash from the preserved `tdm-luau`
working project. Native TDM presentation is absent while the Luau HUD is ready.

### `R-TDM-LUAU-LIVE-EDIT-01` — Safe live edits and authority

Saving a valid script activates a new revision at a safe fixed tick. The
reload preserves the declared persistent mode state and reinitialises
ownership as specified by each capability. Rejected scripts keep the last-good
VM and its gameplay effects. Server scripts cannot author client-authoritative
state, and client scripts cannot change score, health or team authority.
Every effect reports the script hash so stale effects can be excluded.

Proof: hash A -> hash B with activation tick and changed behavior; syntax or
semantic failure keeps A and emits rejection; no native rebuild occurs;
client authority attempts are denied; two clients see the same result.

## Data shapes and ordering

- Tick order: native simulation facts -> Luau server phase -> authoritative
  publish/snapshot -> native client presentation.
- Script callbacks must be bounded and use stable actor IDs. Spawn generation
  or transform epoch must be tracked when respawn resets per-life state.
- Motion policy: one active policy revision per mode scope. Claims: one owner
  revision per actor; no legacy pose contribution while claimed. NPC input:
  duration-bounded records keyed by actor and decision ID.
- `game.commit_match` accepts optional `team_capacity = {red=N, blue=N}`
  (0..32; 0 means legacy config capacity) and `team_assignments =
  {[actor_id] = 0|1}`. Native validates values and applies them to the live
  roster, `matchTeams`/`matchActors` and replicated state after roster
  reconciliation. While Luau controls the match, native roster filling uses the
  committed capacity instead of the mode JSON capacity.
- `game.assign_team(actor_id, team)` applies one validated live-actor team
  assignment and emits `luau.game.team_assignment` (or
  `luau.game.team_assignment_rejected`). It is the single-op form of the same
  team owner.
- Map vote: the server script opens `game.start_map_vote(candidates,
  duration_seconds)` (1..8 unique map ids, 0.5..300s), polls
  `game.map_vote_state()` (read-only `{active, expired, candidates, tally,
  total_votes, remaining_seconds, selected_map, selected_reason, revision}`)
  and closes with `game.finish_map_vote(selected_map, reason)`. Native owns the
  authoritative tally, one vote per connected player, expiry timer and
  reliable snapshot; the script owns when to open/close and the selection
  policy. Then the script calls `game.request_map(selected_map)`; native
  applies the pending manual map change before the Luau-controlled early
  return so the selected map actually loads.
- Client vote flow: the bundled client-context script
  (`scripts/modes/tdm/client.luau`, project doc `tdm-client`) reads
  `game.map_vote_state()` from the replicated snapshot and presents candidate
  buttons plus digit keys. `game.vote_map(map_id)` sends one bounded
  `PACKET_LUAU_CLIENT_REQUEST` (kind 1) with the local player id; the server
  verifies the connection source, active vote and candidate before recording.
- Replication: `PACKET_LUAU_SNAPSHOT` kind 5 (`map_vote`) carries canonical
  JSON `{kind, active, expired, candidates, tally, total_votes,
  remaining_seconds, selected_map, selected_reason, revision}`. Clients apply
  it read-only and emit `luau.map_vote.received`; `luau.snapshot.sent` labels
  the kind as `map_vote`.
- Proof events for the lifecycle ownership slice: `luau.game.match_commit`
  (including `team_capacity` and `team_assignment_count`),
  `luau.game.team_assignment`, `luau.game.map_vote_opened`,
  `luau.game.map_vote_cast`, `luau.game.map_vote_rejected`,
  `luau.game.map_vote_result`, `luau.game.vote_map_sent`,
  `luau.map_vote.received`, and `luau.snapshot.sent` (`kind=5`).
- Weapon definitions (slice 3): the server script calls
  `weapon.define(weapon_id, definition)` for `revolver`, `shotgun` and
  `rocket_launcher` (and may call `weapon.clear(weapon_id)`). Native validates
  the table as an overlay over the documented base definition: model path,
  viewmodel offsets/scale, fire/reload animation poses, render projectile and
  explosion effects, sound, damage, headshot multiplier, fire delay, reload
  time, magazine/reserve ammo, pellet count, spread/square spread, behavior
  type, hitscan flag, projectile fields and custom params (splash radius,
  splash damage/exponent, rocket speed/radius, knockback, explode flags).
  Rejection leaves the previous overlay and emits
  `luau.weapon.definition_rejected`. Accepted definitions are stored in a
  `WeaponRegistry` Luau overlay (checked before preset copies) and a
  `WeaponConfig` viewmodel overlay, and replicated as canonical JSON in
  `PACKET_LUAU_SNAPSHOT` kind 8 (`weapon_definitions`) with per-weapon
  `sha256(spec.dump())` hashes. Clients validate every entry and hash before
  atomically applying the full set, clear removed overlays, and emit
  `luau.weapon.definition_received`; server execution events carry the same
  weapon ids and the shared attack/projectile/damage owners execute the
  resulting values. Proof events: `luau.weapon.define`,
  `luau.weapon.definition_rejected`, `luau.weapon.clear`,
  `luau.weapon.definition_received`, `luau.snapshot.sent` (`kind=8`), plus
  native attack/projectile/damage/explosion rows for the authored weapons.
- NPC combat decisions (slice 2/3): `npc.set_combat(npc_id,
  {target_id, fire, duration_seconds})` accepts a living NPC, hostile live
  target (0 = hold no target) and duration (0, 5] seconds; native rejects dead
  actors, unknown targets, same-team targets and invalid durations with
  `luau.world.npc_combat_input.rejected` and keeps the prior decision.
  Accepted decisions emit `luau.world.npc_combat_input` and native
  `npc.combat-input.applied`, then expire/replace/clear with
  `npc.combat-input.outcome`; while active they own NPC target selection and
  fire intent, while shared native weapon legality, ammo, cooldown, physics,
  projectile and damage owners execute. `npc.set_loadout` assigns the authored
  TDM loadout (`revolver, shotgun, rocket_launcher`, starting `revolver`).
- Any new Luau capability is declared in `config/luau/capabilities.json` with
  server-only authority, failure behavior and emitted events; generated API
  docs/stubs are updated from that registry.

## Failure handling

- Bundle missing or syntax failure: log bounded event, keep native TDM playable.
- Runtime policy rejection: retain last valid policy; do not partially apply.
- Invalid actor/target/hash: reject request with reason, no state mutation.
- Script budget failure: disable that script and restore native TDM fallback.
- Hot reload: old claims and policy close cleanly; no stale callbacks survive.

## Capability inventory (2026-12-28)

| Need | Existing owner/capability | Status before slice 1 | Slice 1 action | Remaining gap |
|---|---|---|---|---|
| Mode identity for script scoping | `game.mode` | missing | add read-only server capability | none |
| Auto-load bundled TDM script | vehicle mode auto-loader in `luau-script-host.cpp` | TDM missing | add TDM bootstrap for `scripts/modes/tdm/init.luau` -> `tdm-luau` project | direct external-file live watcher of repo source; current project copy is the live-edited file |
| Shared player/NPC movement policy | `motion.set_policy` / shared movement kernel | working (separate issue proof) | TDM script owns TDM policy | policy cleanup on mode exit needs explicit lifecycle handoff |
| NPC move input | `npc.set_move_input` / shared movement kernel | working | TDM script computes target and move input | NPC equip-only/fire decision capabilities remain missing |
| Player and NPC limbs | `animation.claim` / `rig_info` / `set_pose` | server-authoritative path working | TDM script claims all living actors and moves all standard nodes | replicated client pose convergence is still missing |
| Match lifecycle, timers, phases | native managed lifecycle in `server-gamemode.cpp` | native-only | unchanged | needs Luau-owned state commit + native phase primitive handoff |
| Teams, score, respawns, results | native `ServerGamemodeState` and kill flow | native-only; `score.set`/`team.set` are vehicle-oriented and do not drive TDM fields | unchanged | needs generic match team/score API and native kill feed handoff |
| Map picker and voting | native map rotation + menu selection | native-only; no Luau map request or vote capability | unchanged | needs map candidate/vote contract and UI binding |
| Weapon definitions and execution | native weapon/system JSON owners | native-only | unchanged | needs Luau-authored model/animation/effect/gameplay definitions plus authoritative projectile/equipment primitives |
| Live edit | project script watch/reload | working for project script | bundled copy loaded through project store | prove TDM policy/decision/pose changes live at runtime |

## Decision log

- **2026-12-28 — Pose broadcast must run while Luau owns the lifecycle.**
  Run `20261228_201616` on generation 1701 proved Luau lifecycle commits and
  scoring but emitted zero `luau.pose.received` rows because
  `serverGamemodeTick` returned from the `luauMatchControlled` branch before
  the full-rig pose broadcast. Decision: keep the early branch but run the
  pose broadcast before it (and before any lifecycle early return). Rejected:
  duplicating the broadcast inside the branch (two owners, future drift).
  Falsifiable check: a two-client TDM run on the fixed build emits mode-5
  six-limb poses for player and NPC actors together with Luau match commits.
  Proven by run `20261228_203053` on generation 1702; see
  `docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md`.
- **2026-12-28 — Luau owns team capacity/assignment and map vote policy over
  native primitives.** Decision: extend `game.commit_match` with validated
  `team_capacity`/`team_assignments`, add `game.assign_team`, and add a
  server-authoritative map vote (`start_map_vote`, `map_vote_state`,
  `finish_map_vote`, client `vote_map` + replicated snapshot kind 5). The
  script chooses capacity, team balancing, vote timing and plurality selection;
  native validates, tallies, replicates and applies roster/spawn/map-load
  primitives. Rejected: a new native TDM-specific vote HUD/policy (would
  compete with the Luau owner) and client-authoritative selection (would break
  server authority). Falsifiable check: server emits `luau.game.map_vote_*`
  and `luau.game.match_commit` with team fields; both clients receive kind-5
  snapshots and emit `luau.game.map_vote_cast` when voting; the selected map
  loads in the next round.
- **2026-12-28 — Pending manual map changes apply on the Luau-controlled
  path.** Decision: extract the native pending-manual-map application into a
  shared helper called by both the native lifecycle and the Luau-controlled
  branch. Rejected: relying on the native path after the early return (the
  `game.request_map` request would be accepted but never applied while Luau
  owns TDM). Falsifiable check: a `luau.game.request_map` accepted during a
  Luau-controlled run is followed by a server map reload event and a client
  `network.mode.active` for the new map.
- **2026-12-28 — Luau weapon overlays over the documented base definitions.**
  Decision: add `weapon.define`/`weapon.clear` server capabilities that parse
  and validate an overlay into existing `WeaponRegistry`/`WeaponConfig` owners
  (checked before preset copies), execute through the existing shared
  attack/projectile/explosion/damage pipeline, and replicate a hash-addressed
  snapshot kind 8 to clients. Rejected: a parallel Luau weapon simulation
  (would duplicate authority and damage owners) and server-only overlays
  (clients would present baseline models/animations/effects). Falsifiable
  check: server `luau.weapon.define` hashes equal client
  `luau.weapon.definition_received` hashes and native attack/damage rows use
  the authored weapon ids.
- **2026-12-28 — `installApi` binds namespaces by name, not table
  adjacency.** Generation 1705 run `20261228_214209` quarantined both TDM
  scripts at `mimita.log.info` because non-contiguous `kApiFunctions` entries
  added by concurrent work caused `installApi` to create and overwrite the
  same namespace table. Decision: resolve each namespace table by name while
  installing the API table so ordering cannot drop bindings. Rejected:
  manually keeping the table sorted (fragile under concurrent edits).
  Falsifiable check: TDM server/client scripts load without `attempt to call a
  nil value` and emit `luau.script.started`, `motion.policy.activated`,
  `luau.weapon.define`, and map-vote events.
- **2026-12-28 — Avoid redundant same-map reloads in map voting.** Run
  `20261228_222450` on generation 1706 proved the vote opened, finished and
  requested a map, but a zero-vote plurality selected the current map `atdm`
  and triggered a redundant 22.9s live reload that tripped the launcher health
  gate. A follow-up in run `20261228_222702` showed `funworld` has no
  `config/maps/funworld.json`, so native live-swap validation rejected it and
  the match stayed on `atdm`. Decision: zero-vote votes rotate to the next
  configured map, tied votes prefer a non-current candidate, `game.request_map`
  is called only when the selected map differs from the current map, and the
  vote candidate list contains only maps with authored `config/maps/<id>.json`
  and `assets/maps/<id>.glb` (`dust2cyberiav4`, `mimita-verticaltdm`,
  `funworld3`; initial map `atdm` remains valid for startup). Rejected:
  removing the map-change path (would stop proving rotation), always staying
  on the current map (no rotation), or offering non-swappable map ids.
  Falsifiable check: a no-vote intermission selects the next configured map,
  `luau.game.request_map` accepts it, the map load applies once, and the next
  round reports the new map on both clients. Follow-up in run
  `20261228_223131` proved the swap to `dust2cyberiav4` applied on server and
  client-01, but it occurred during the pre-match intermission before a late
  second client joined, whose launch map still said the startup map. Decision:
  keep the startup map during the pre-match intermission (`match.round < 1`)
  and open the first vote in the intermission after round 1 so joined clients
  share the map before rotation; late clients joining after a later swap still
  need a map-aware launch argument.
- **2026-12-28 — Luau NPC combat decisions via bounded target/fire intent.**
  Decision: add `npc.set_combat` as a duration-bounded side-table override
  checked by native target selection and the fire gate; native validates
  targets/teams and retains weapon/ammo/cooldown/damage authority. Rejected:
  adding a second NPC weapon/projectile path in Luau (duplicates native
  damage owners). Falsifiable check: accepted `luau.world.npc_combat_input`
  rows correlate with `npc.combat-input.applied/outcome` and native fire/damage
  events while `npc.set_loadout` supplies the authored weapon list.
- **2026-12-28 — Re-apply the Luau NPC loadout per spawn generation.**
  Run `20261228_224057` found that native `respawnServerNpc` re-applies the
  mode default weapon set on each life, so NPCs fell back to
  `swordsword`/`chainsaw` after respawn despite the initial Luau loadout.
  Decision: the TDM script tracks `actor.spawn_generation` and calls
  `npc.set_loadout` again whenever it changes, keeping native respawn
  ownership of spawn placement while Luau owns loadout policy. Rejected:
  adding a TDM-specific native respawn loadout branch (competing policy) or
  letting the script set the loadout only once per NPC (loses it on respawn).
  Falsifiable check: the follow-up generation 1706 run `20261228_225104`
  emitted 24 `luau.npc.loadout` rows across 14 `npc.respawn` rows, and all
  three authored weapons produced native outcomes (168 revolver, 101 shotgun
  and 68 rocket-launcher shots; 34 shotgun pellet impacts; 68 rocket
  projectiles; 64 destructible explosions; 14 kills split 9/4/1). See
  `docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md`.

- **2026-12-30 — TDM beam and roster proof (`ctx-7eb1d515fcce`).**
  The user requested a playable beam and five actors per team. Reuse the
  server tool and existing team-roster filler. A separate Luau damage loop
  or NPC spawner would duplicate existing authority. Falsifiable check:
  one connected RED player, four RED NPCs and five BLUE NPCs, with a
  player-owned beam sample reducing an NPC's health.

- **2026-12-30 — Public TDM lifecycle (`ctx-b980d93a3058`).**
  The generated TDM creation lacked a working mode file, so Host Public
  selected the sandbox fallback and disabled generic NPC startup. Seed the
  existing TDM mode definition when missing and retain the creation map
  during rounds. Reuse the roster and Luau lifecycle owners. Falsify with
  a public-host launch that lacks TDM phase transitions or the 5/5 roster.

- **2026-12-30 — Public HUD limits (issue-734b62c71cd1).**
  The public-host screenshot showed a 99999 goal and clock while Luau ended
  at 30 kills. Replicate the script limits through the existing match commit
  and start the clock at active play. Static mode-file limits would drift
  after live edits. Falsify with a HUD that disagrees with the committed
  goal or time limit.
- **2026-12-31 — Authored project maps use `project:<id>` and one shared map
  pipeline (contexts `ctx-afe4c0e9fefc`, `ctx-f9d51469739a`).** Select an
  explicit prefix instead of overloading registered map IDs; the working
  project revision is pinned by the server and delivered through the existing
  map-config snapshot, with `arena1` as the only allowed base world. Rejected:
  copying project JSON into `config/maps/` (creates a second source and stale
  copy) and letting remote clients read the host filesystem (not portable).
  Falsify with a TDM vote/request that loads a project map on the server and
  produces the same `network.mode.active` map ID on two clients, plus a
  missing-project rejection that leaves the old map active.
- **2026-12-31 — TDM NPC approach uses native navigation with Luau-owned
  destinations (contexts `ctx-afe4c0e9fefc`, `ctx-f9d51469739a`).** Rejected
  driving long-range approach with `npc.set_move_input` alone: the direct
  steering produced 306 progress failures and 295/16117 sub-1.2 m spacing
  samples in generation-1764 baseline run `20261231_200430`. The chosen policy
  sends a per-target ring-sector destination through `npc.request_goal` and
  keeps `npc.set_move_input` only for close-range orbit. In equal-window
  generation-1764 run `20261231_202245`, goal cells increased 310 to 529,
  nearest-neighbor median 5.43 m to 13.79 m, p05 1.47 m to 2.47 m, spacing
  overlaps below 1.2 m fell 295/16117 to 72/14750, progress failures fell 306
  to 15, corner-stuck 43 to 5, and stuck-recovery 165 to 4, with 36 bounded
  script detours. `npc.stuck-episode` rose 59 to 158 as more actors traversed
  the map; this counter alone is not an unresolved-stuck metric. Falsify by
  repeating the same baseline/policy scenario on one pinned build with two
  clients and reverting if spacing, progress failure or detour bounds regress.
- **2027-01-01 — TDM HUD/scoreboard/results are Luau presentation over the
  replicated match owner (issue-734b62c71cd1, issue-abf78ac324d9).** The
  client script reads read-only `game.match_state()` backed by
  `CommunityMatchClient` + `MP_CONTEXT`, renders through `LuauAppUi`, and
  keeps map-vote actions on the existing vote owner. Native TDM HUD and Tab
  leaderboard are gated off only while the Luau HUD is actually drawing;
  native fallback remains when the script fails to load. The TDM bootstrap
  stores bundled baseline hashes in `working/tdm-seed.json` and preserves
  creator-edited working scripts across restart while still updating
  unmodified old seeds. Rejected: adding another native TDM HUD, a second
  score/rosters store, or overwriting the working project on every start.
  Falsify with matching two-client state/events, real Tab/pointer navigation,
  valid/invalid live edits, and restart hash persistence.
- **2027-01-01 — An expired map vote resolves in whatever phase it expires
  (issue-734b62c71cd1).** Generation 1790 run `20270101_044634` (old
  `scripts/tdm.luau` hash `9d73a254…`) opened a vote whose candidates included
  `project:creator_tdm_map_proof_v1` and recorded a real pointer vote cast, but
  emitted no `luau.game.map_vote_result`/`request_map`/swap: the 8-second vote
  outlived the 5-second intermission while `updateMapVote` only ran during
  `intermission`. Decision: remove the intermission-only gate so the script
  closes an expired vote with `finish_map_vote`, requests the selected map,
  and applies it in the current phase; rejected shortening
  `map_vote_seconds` below the human vote window or changing the documented
  five-second intermission. Falsifiable check: an expired vote emits
  `luau.game.map_vote_result`, accepted `luau.game.request_map` and
  `map.swap.applied`, and both clients reach `network.mode.active` on the
  selected map. Verified on generation 1790 run `20270101_050524` with fixed
  `scripts/tdm.luau` hash `9d05d1a4…` (no-vote vote resolved to
  `mimita-verticaltdm` at 05:09:54Z; authored-project vote resolved
  `project:creator_tdm_map_proof_v1` at 05:14:41.981Z and both clients were
  active on it at 05:14:44.865/873Z). Evidence
  `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md`.

## Slice status

1. **Slice 1 — bundled TDM Luau project, authored movement policy, NPC input,
   and player/NPC rig claims.** Published via
   `build-request-df3c6a89cdf6`; runtime on isolated run `20261228_042522`
   proved project load, movement-policy activation, live edit `5ba5… -> 748b…`
   with policy revision 2, NPC input correlation, and two-client snapshots.
   Runtime proof for generation 1696/1699 now shows virtual-canonical-6
   claims on server actors and `luau.pose.received` mode-5 six-limb poses on
   clients for player 1 and NPCs. A clean full-duration two-client run and
   human visual acceptance remain open. Evidence:
   `docs/evidence/luau-tdm/20261228-slice1-runtime.md` and
   `docs/evidence/luau-tdm/20261228-limb-map-partial.md`.
2. **Slice 2 — native lifecycle handoff and Luau lifecycle/scoring/map
   selection/voting.** Phase notifications, `game.mode`, `game.request_map`,
   `game.commit_match` (phase/score/timer/result/respawn plus team
   capacity/assignments), `game.assign_team`, the authoritative map vote
   capabilities (`game.start_map_vote`, `game.map_vote_state`,
   `game.finish_map_vote`, client `game.vote_map`, replicated
   `PACKET_LUAU_SNAPSHOT` kind 5) and the bundled client vote UI are
   implemented. Generation 1702 run `20261228_203053` proved Luau phase/score/
   timeout commits and two-client pose replication. Generation 1706 run
   `20261228_224057` proved team capacity/assignments in commits, a vote opened
   after round 1, selected `dust2cyberiav4`, `request_map` accepted, server map
   load, `network.mode.start` with `dust2cyberiav4`, and both clients reaching
   `network.mode.active` on `dust2cyberiav4` (tick 4884) with map-vote
   snapshots. Remaining native TDM roster/spawn/freeze primitives are retained
   deliberately as validated primitives. Evidence:
   `docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md`.
3. **Slice 3 — Luau-authored weapon definitions and presentation for revolver,
   shotgun and rocket launcher.** Implemented in generation 1706:
   `weapon.define`/`weapon.clear`, validated `WeaponRegistry` + `WeaponConfig`
   overlays, snapshot kind 8 hash replication, and TDM script definitions for
   all three weapons with models, viewmodel/fire/reload animations, projectile
   and explosion effects, sound and gameplay parameters. Generation 1706 runs
   `20261228_224057` and `20261228_225104` proved matching server/client
   definition hashes on both clients; run `20261228_225104` additionally proved
   native execution of all three authored weapons by NPCs with respawn-aware
   loadouts (revolver 168 shots/41 hits/9 kills, shotgun 101 shots/34 pellet
   impacts/4 kills, rocket_launcher 68 projectiles/64 destructible explosions/
   1 kill; 14 total kills, no crash or script failure). Human visual review of
   the authored models/animations/effects remains open.
4. **Slice 4 — replicated client presentation for Luau-owned poses, models,
   effects and full two-client acceptance.** Mode-5 six-limb poses and kind-8
   weapon definitions are replicated to both clients, and map-vote snapshot
   kind 5 reaches both clients in the two-client map-swap run. A full-duration
   two-client run under low host contention, live-edit proof on this slice, and
   human visual acceptance remain open; `issue-734b62c71cd1` is not complete.
5. **Slice 5 — Luau-authored TDM HUD, scoreboard and results
   (`R-TDM-LUAU-HUD-01`).** Client `scripts/modes/tdm/client.luau` renders the
   HUD/scoreboard/results/map-vote UI through `LuauAppUi` over replicated
   `game.match_state()` + `MP_CONTEXT`; native TDM HUD/Tab leaderboard are
   suppressed while ready; the `tdm-luau` working project preserves
   creator-edited scripts across restart via `working/tdm-seed.json`.
   Runtime proof is recorded in
   `docs/evidence/luau-tdm/20270101-042113-tdm-hud-proof.md` (two clients,
   live edit/reload, invalid retention, restart persistence, results/scoreboard
   screenshots) and `docs/evidence/luau-tdm/20270101-050524-tdm-acceptance-proof.md`
   (gen 1790 normal-menu TDM launch, two-client HUD/scoreboard/results, live
   edit, authored-project vote candidate and project map switch with
   synchronized clips/frames) and
   `docs/evidence/luau-tdm/20270101-073909-tdm-primitive-tool-final-match-proof.md`
   (pinned gen 1790 two-client TDM match with 8-part primitive character and
   authored Primitive Pulse Tool on both clients). Human visual acceptance
   remains open before this slice is claimed complete.

- **2027-01-01 — Late join/reconnect snapshot reliability and final
  integrated acceptance (issue-968b4a30abcf, issue-eb1310e3795e).** The
  normal-menu authored-project vote and map switch on generation 1790 proved
  the vote/swap path, but late-join/reconnect reliability was blocked by a
  single-slot Luau snapshot assembly (interleaved kind 2/7/6/8 superseded kind
  1; duplicate/overlap bytes could complete early) and long script-save
  evidence was lost to the 16 KB host-log field truncation. Decision: keep one
  bounded incomplete assembly per snapshot kind with unique byte coverage and
  hash verification, and summarize long terminal arguments at the producer
  while preserving correlation. Rejected: serializing all snapshot kinds
  server-side (would add pacing/latency coupling and not fix client
  duplicates), raising the log ABI budget, or skipping the operator evidence
  for long saves (leaves the proof gap). Falsifiable check: repeated late
  join/reconnect TDM runs emit `luau.remote_project.received` and load
  `tdm-client` on both clients with zero `luau.snapshot.rejected`/`superseded`
  cross-kind events, and an autonomous operator plan executes a 25–40 KB
  `worldproject script-save` with `requested` and `delivered` evidenced.
- **2027-01-01 — Final two-client primitive-character + authored Tool TDM
  match on pinned generation 1790 (issue-e449b56a4e8b,
  issue-1540e405a223).** Decision: keep generation 1790 as the integrated TDM
  baseline and run the final match in the sandbox `.dev/tdm-final-worldprojects`
  fixture (8-part `player_character` + authored Tool map from
  `game_authoring_actor_correctness_v1`, sandbox-only `tdm-main` beam disabled,
  single `project:tdm-luau` vote candidate), pinning all three processes to gen
  1790 via a private `game-ready.json` + inherited `MIMITA_GAME_DLL`/
  `MIMITA_GAME_READY` for client-02, and capturing paired frames one pair at a
  time. Rejected: trusting auto-hot-swapped runs `065944`/`072049` (server and
  client-01 swapped 1790→1791; client-02 swapped 1791→1792 at
  `07:23:48.068Z` and stopped `tdm-client`/`attach_tool_script_client` at
  `07:23:48.077Z` without reload), editing shared build/current manifests or
  shared default WorldProjects, and burst-queueing screenshots (causes capture
  lag). Falsifiable check: pinned run logs gen 1790 `run.started` and zero
  `game.generation.swap_begin` on all processes; both clients bind the 8-part
  character, load `tdm-client` + `attach_tool_script_client`, render TDM + Tool
  HUD, produce server `primitive_tool.use` for both players, show synchronized
  scoreboard/results, with paired capture offsets <300 ms. Verified in run
  `20270101_073909` (all true; 0–248 ms pair offsets, mean 85.8 ms); proof
  `docs/evidence/luau-tdm/20270101-073909-tdm-primitive-tool-final-match-proof.md`.
  Pinning tooling fix remains open on `issue-1540e405a223`; human visual
  acceptance remains open.
