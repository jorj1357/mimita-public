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

### `R-TDM-LUAU-MOVEMENT-01` — Authored shared movement policy

The TDM Luau project owns the movement tuning applied to players and NPCs
through `motion.set_policy`. Values are mode-scoped, server-authored and
replicated by the existing motion policy owner. Defaults outside TDM are
unchanged. Removing the policy restores prior movement behavior.

Proof: `motion.policy.activated` carries the revision, source hash and
movement fields; sampled player/NPC displacement changes after a script edit
and returns on policy clear. Invalid policy values emit
`motion.policy.rejected` and keep the last valid revision.

### `R-TDM-LUAU-NPC-01` — Authored NPC targeting and movement decisions

For living TDM NPCs the script selects a hostile target, computes a movement
intent and submits it through `npc.set_move_input`. Native shared movement,
collision and ability legality still execute. Each accepted request is bounded
by duration and linked by `decision_id` to native application and outcome
events. Dead actors receive no submit. When the script stops owning an NPC,
its prior scripted input expires or is cleared rather than persisting.

Proof: `luau.world.npc_move_input` contains actor, decision, source hash,
input components and tick; native `npc.move-input.applied` and bounded
`npc.move-input.outcome` or `npc.goal.outcome` correlate. Editing the target
selection or movement policy in the script changes decisions after reload
without a C++ rebuild.

### `R-TDM-LUAU-RIG-01` — Shared limb ownership for all actors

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
   selection.** Phase notifications (`luau.round.phase`) and the read-only
   `game.mode` plus `game.request_map` capability are implemented and phase
   dispatch is observed. The Luau script now requests the next map on each
   intermission; full lifecycle/scoring ownership and map voting remain open.
3. **Slice 3 — Luau-authored weapon definitions and presentation for revolver,
   shotgun and rocket launcher.** Not yet implemented.
4. **Slice 4 — replicated client presentation for Luau-owned poses, models,
   effects and full two-client acceptance.** Not yet implemented.
