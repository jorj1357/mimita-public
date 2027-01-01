# Luau animation ownership live proof

- Session: opencode animation ownership implementation
- Agent: anim-luau-owner
- Issue: issue-027251886c78
- Status: implementation and technical runtime proof complete; human visual acceptance remains open

## Decision record

Problem: server-side Luau claims existed, but the client local player still ran
legacy procedural animation while server mode-5 poses were applied to the same
skeleton. Root gait/death transforms, AimBody, server NPC bodies and server
contact proxies could also write outside the claim. Mode-5 pose timing used
packet arrival intervals and revision numbers instead of server ticks; canonical
pose data carried only rotations. Remaining `anim.pose.snap` rows mixed real
writer competition with diagnostic root/model-reload motion.

Options considered:
1. Raise pose refresh and keep the existing mixed writers. Rejected because
   legacy writes would still overwrite or blend into fully owned poses and the
   snap detector would still attribute root motion to limbs.
2. Add a separate Luau-only animation runtime. Rejected because it would create
   a second pose pipeline and duplicate rig/sampling/rendering owners.
3. Keep one final owner (`Player::updateProceduralAnimation`), replicate explicit
   ownership, apply full ownership at every legacy entry point, preserve the
   last valid pose across reload/respawn, use server-stamped pose interpolation,
   and measure diagnostics from rest-relative node-local pose deltas. Chosen
   because it removes competing writers while keeping C++ as the reusable rig,
   validation, sampling, application and rendering mechanism.

Falsifiable checks: a fully claimed local and remote actor emits zero legacy
animation contributor events; a live Luau edit changes presented pose values
without a native rebuild; a partial claim leaves legacy only on unowned nodes;
root/model/reload changes do not produce false `anim.pose.snap`; death/respawn
does not release ownership to legacy. These checks are evidenced below. Roll
back the ownership/replication changes if legacy contributor events return for
full claims or if a script edit requires a rebuild.

## Specification changes

- `docs/specs/animations/animations.md` — added the 2026-12-31 explicit
  ownership rule: full ownership covers skeleton channels plus animation root
  presentation, partial ownership uses node masks, replacement retains the last
  valid pose, single final composer, server-tick replication, and root-relative
  diagnostics.
- `docs/specs/networking/replicated-entity-pose.md` — added
  `R-ENTITY-POSE-08`: ownership replicated independently of a pose sample,
  server-tick pose timing shared with root presentation, quaternion/pose
  interpolation, hold on loss, and no fallback to legacy for a claimed actor.
- `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` — documented the TDM
  full/partial claim contract, Luau death hold/respawn blend, and server-tick
  mode-5 presentation.
- `config/luau/capabilities.json` — documented `animation.claim.parts` partial
  ownership, `animation.set_pose.blend_ticks`, and last-valid-pose retention.

## Exact changes

- `src/entities/luau-animation-authoring.h` and
  `src/entities/player-animation.cpp`:
  - full vs partial ownership masks, owned-node validation, last-valid final
    pose preservation on script close/replacement, optional blend over fixed
    ticks from the last final pose;
  - full ownership zeroes gait root and suppresses death root override via
    `ownsRootPresentation`;
  - replicated ownership/pose state keyed by actor and local player, including
    pre-Player local ownership from the packet handler and persistence across
    `spawnGeneration` changes;
  - canonical mode-5 channels use translation/quaternion/scale in the existing
    limb slots, with owned-mask application so partial claims leave unowned
    nodes to legacy;
  - bounded `anim.script.replicated_applied` client samples include owner mode,
    mask, server tick and local pose values.
- `src/entities/player.cpp`:
  - root/death presentation is gated by full Luau ownership;
  - pose diagnostics compare rest-relative node-local pose deltas in the
    current parent frame, sample once per advanced pose tick, classify spawn/
    respawn seed frames, and report the corrected actor class/ownership mode.
- `src/entities/player.h` — declared `updateProceduralAnimationLegacy` and
  `remotePresentationReplica` so the wrapper can keep one final composer while
  suppressing local legacy under replicated ownership.
- `src/sim/simulate-tick.cpp` — AimBody/arm ragdoll and dead animation paths
  skip full ownership and reapply partial owned overlays after contributors.
- `src/luau/luau-script-host.cpp` — parses partial `parts`, `blend_ticks`, and
  reports partial claim/application events honestly.
- `src/network/schema/packet-combat.h`, `src/network/server-gamemode.cpp`,
  `src/network/multiplayer-tick.cpp`, `src/network/multiplayer-interpolation.cpp`,
  `src/network/server-packet-handlers.cpp`, `src/ragdoll/ragdoll-replication.h`:
  - mode-5 ownership mask/revision fields and real server tick metadata;
  - 30 Hz pose broadcast through the existing packet;
  - client pose sampling from server ticks with the same render clock as the
    actor root, quaternion interpolation and hold-on-loss;
  - local ownership note and replicated applied samples;
  - partial remote gating keeps legacy for unowned nodes.
- `src/npc/npc.cpp` and `src/network/server-physical-contact-actors.cpp` —
  bind server NPC bodies and physical-contact proxies to authoritative actor
  ids before the shared animation update, so server poses and hit proxies use
  the Luau claim instead of legacy.
- `scripts/modes/tdm/init.luau` — writes through the existing claim/set_pose
  surface, holds a Luau death pose for claimed dead actors, blends on
  death/respawn, and exposes an optional `claim_parts` probe for partial
  ownership; refreshed through live script reload.
- `config/hot-reload/packet-ledger.json` — regenerated after packet/header
  line changes.

## Evidence

### Build identity

- Final DLL generation **1776**, attempt
  `game-dll-20261231T212012625574Z-19b1d9`, path
  `build/game/generation-1776/game-g1776.dll`, SHA-256
  `FE428E202AA68B6A6576648A2624296B5BD158D74646843C96B6A3D7813F2340`.
  Postmortem `.dev/build-timings/game-dll-20261231T212012625574Z-19b1d9.json`;
  compile 94.6 s, link 22.7 s, total 148.2 s. Earlier slices were published as
  generations 1768, 1769, 1770, 1772, 1774 and 1775; the first attempt failed
  before compilation on a stale packet ledger, then a compile error was fixed
  (const skeleton reference). Build success is compilation/link/publish only.

### Runtime proof — final visible TDM run `20261231_212341`

- Gen 1776, visible TDM server/client pair; remained online for inspection.
- Client journal `logs/2026-12-31/20261231_212341/client-01/events.jsonl`:
  - `luau.pose.received` 2,575; `anim.script.replicated_applied` 1,390 with
    `luau_full`, `owned_mask=63`, including 271 local-player and 1,119
    remote-NPC samples;
  - zero `anim.pose.snap`, zero `anim.override.applied`, zero `anim.ik.foot`,
    zero `anim.gait`, zero `anim.arm.solve.trace` on claimed actors;
  - server journal has 11 claims, 1,184 `anim.script.pose_applied` rows
    including all 11 claimed actors, and 24 NPC respawns without releasing
    ownership.
- Live edit: working script `scripts/tdm.luau` reloaded at tick 2996 in 21 ms
  from hash `d5b0c28c…` (amplitude 12°) to `7362daa0…` (amplitude 28°) and
  evaluated `leftArm` rotations changed from max 12° to max 28° with no native
  rebuild; subsequent reloads changed respawn tuning and restored it. Screenshots
  `client-01/screenshots/before-reload.png`, `after-reload.png`, and
  `final-visible.png` show the live game; final run was left visible at gen
  1776 with the live-edited working copy (amplitude 28°).
- Partial ownership proof run `20261231_210605` (gen 1774; same ownership path):
  11 claims reported `owner_mode=luau_partial`, `owned_mask=12`
  (`leftArm`,`rightArm`); client `anim.script.replicated_applied` reported
  `luau_partial` mask 12 for local and remote actors while legacy events
  appeared only for unowned nodes; zero snap rows in the partial window.
- Death/respawn: full ownership remained in force across deaths and 24 respawn
  events in the final run with zero client legacy writer events; the TDM script
  submits a Luau death hold when a dead actor is exposed and blends on return.
  The custom death-pose hold was observed in the earlier full run journal
  (`anim.script.evaluated` torso 68° death pose); the final run exercised the
  respawn ownership loop with zero snaps/client legacy.
- Earlier final generation 1774 run `20261231_210605` client had zero snaps,
  zero override/IK/gait events, and 11 full claims; server contact proxy binding
  was added in gen 1775/1776 after seeing server-only legacy proxy rows.

### Remaining gaps and unknowns

- Human visual acceptance was not performed by the agent; screenshots and
  telemetry are runtime evidence, not human acceptance. The visible TDM run is
  left online for review.
- Server-side non-contact/legacy emitter rows were reduced to one transient
  `anim.state.changed` row in the final run; it did not recur as client legacy
  contribution and is classified as a pre-ownership/edge proxy case pending a
  clean dedicated run.
- `animation.release` / explicit ownership handoff API is still absent; reload
  and invalid edits retain the last valid pose as required, while explicit
  release currently means script claim replacement or actor despawn. Partial
  ownership live proof was completed on an earlier build of the same path.
- Diagnostic `anim.pose.snap` now measures node-local rest-relative pose deltas;
  it is a technical detector, not visual acceptance. Server-side physical
  contact proxy hits were not individually validated against a moving shooter
  in this session.
