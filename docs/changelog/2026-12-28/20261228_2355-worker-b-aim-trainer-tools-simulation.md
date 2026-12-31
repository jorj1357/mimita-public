# Aim Trainer tools simulation (Worker B): beam, scope, projectile and grapple

- Status: implemented; tool scenarios P17-P27 and tool portions of P28
  verified on published DLL generations with explicit proof limitations
- Date, time, timezone: 2026-12-28T23:55:00Z
- Owner: aim-mp-worker-b
- Issue: `issue-61d8a9f0c427`
- Branch: current shared checkout branch
- Session ID: worker-b-tools-simulation

## Scope and owned paths

- `src/tools/aim-tool-runtime.h`: published tool runtime API/contract for A/C
  (configure/equip/unequip/setAction/modifiers/tickServer/raycast/applyDamage/
  visual snapshot/takeEvents/cleanup, debug helpers).
- `src/tools/aim-tool-runtime.cpp`: per-actor tool state machines, camera
  region query, attributed damage bridge, beam accounting/visuals, scoped
  charge/damage/view punch, bow projectile/charge, grapple hook/pull/cleanup,
  debug `aimtool` controls and scenario presets.
- `src/network/server-damage.cpp`, `src/network/server.h`: attribution fields
  (`damageId`/`toolId`/`actionId`, body region, `damageApplied`) on the shared
  `MimitaNet::applyActorDamage` owner.
- `src/network/server-players.cpp`: minimal per-actor movement speed scale hook
  in `simulatePlayer` (identity when no modifier active).
- `src/engine/engine-tick-camera.cpp`: local client FOV scale hook.
- `devscripts/scenarios/aimtrainer_mp_beam_v1.json`,
  `_scope_v1.json`, `_scope_render_rate_v1.json`, `_bow_v1.json`,
  `_grapple_v1.json`, `_grapple_moving_anchor_v1.json`, `_npc_tools_v1.json`.

## Changes

- Beam: zero-radius camera-accurate query (world obstruction, ordered actor
  body-part hits), first eligible NPC only, one clip consumed per accepted
  held tick including misses, one attributed damage per hit tick, light-blue
  rendered line endpoints from authoritative sample, duplicate/mismatch
  diagnostics, no visual width in collision.
- Scope: per-actor scope toggle applies 0.5 FOV/sensitivity/movement scales;
  linear 60-tick charge resumes while scoped, resets on fire; unscoped minimum
  body 15/head 45, full body 75/head 225, partial linear; empty clip rejected;
  legal `view_punch` once per accepted fire; modifiers restored/cleared on
  unscope/death/tool change/cleanup; render frames never advance charge.
- Region query and damage: camera/eye/AABB-body-part queries; attributed damage
  through existing `applyActorDamage` with dedupe and existing damage events;
  no second damage path.
- Bow: hold/release charge 60 ticks linear to 10-50 m/s, 1-tick minimum 10;
  movement 0.5 while charging, FOV 1.0; swept gravity projectile with matching
  visible/collision sphere radius; first actor/world contact sticks, single
  damage, 60-tick stuck expiry, cancel on unequip/switch/death.
- Grapple: physical hook under downward gravity, first actor/world contact
  attaches, anchor tracks contacted actor, pull toward anchor capped at 50 m/s,
  authoritative pull position survives client movement reports with post-
  release settle, release/death/removal/invalid anchor/death clears pull and
  visuals; `luau.tool.grapple.*` events.
- Shared harness: `aimtool` deterministic actions/presets, `scenario` config
  writer, duplicate-damage probe, kill, and `moveanchor` offset hook.

## Source and build evidence

- Generation 1707 (attempt `game-dll-20261228T224635547784Z-9c88dd`): initial
  published tool runtime; beam/scope/render-rate/bow proofs.
- Generation 1708 (attempt `game-dll-20261228T232611365299Z-128dd6`, request
  `build-request-f21ec16958a9`): fixed projectile gravity sign (`cfg.gravity =
  gravity`, positive downward) and made grapple pull authoritative across
  client movement reports with 48-tick post-release settle. Postmortem:
  `.dev/build-timings/game-dll-20261228T232611365299Z-128dd6.json` (single-file
  compile 32.0s; only note resource-pressure suggestion at peak CPU 100%).
- Generation 1709 (attempt `game-dll-20261228T233559921761Z-216f19`, request
  `build-request-4882bd2a36a3`): `grapple_moving` preset update and immediate
  death cleanup in debug kill before instant respawn. Postmortem:
  `.dev/build-timings/game-dll-20261228T233559921761Z-216f19.json` (1.5s
  preflight compile, peak CPU 99.4%).
- Attempt `game-dll-20261228T234259832690Z-d15db8` (request
  `build-request-626073546b0b`): failed preflight on new `moveanchor` debug
  branch referencing `AimTools` anonymous-namespace types from the terminal
  lambda; fixed by moving the helper to the public `AimTools` namespace
  (`debugMoveAnchorOffset`), then rebuilt as request
  `build-request-795839449f07`.
- Generation 1711 (attempt `game-dll-20261228T234607665862Z-60cec2`, request
  `build-request-795839449f07`): first published generation after fixing the
  `moveanchor` debug helper preflight error; compiled single file 19.3s and
  published. Postmortem:
  `.dev/build-timings/game-dll-20261228T234607665862Z-60cec2.json` (resource
  pressure suggestion only at peak CPU 93.8%).
- Generation 1712 (attempt `game-dll-20261228T235156542305Z-32fdb8`, request
  `build-request-ee5b2ebc43f6`): beam target selection fix after
  `aimtrainer_mp_npc_tools_v1` run `235017` exposed NPC beam samples hitting
  world only (beam filtered ray.actors to NPC candidates, so NPC beam could
  not hit player). Postmortem:
  `.dev/build-timings/game-dll-20261228T235156542305Z-32fdb8.json` (single
  file compile 25.0s; peak CPU 97.9% resource suggestion only). Runtime proof
  below.

## Runtime evidence (pinned run IDs)

- `aimtrainer_mp_beam_v1` P17/P18: generation 1707 run `20261228_225738`
  PASS 17/17. 43 beam samples (33 NPC hits target 100, 10 world misses;
  ammo 999999→999969), 43 rendered, 34 server damage/combat hits including
  duplicate probe, 1 `beam.duplicate_damage`, 0 mismatch/crash; job/event
  journals under `logs/2026-12-28/20261228_225738/`.
- `aimtrainer_mp_scope_v1` P19-P22: generation 1707 run `20261228_230318`
  PASS 24/24 (22/22 at original capture, extra charge59/60/reset checks added):
  partial charge 29 body 44, full body 75, full head 225, unscoped body 15/head
  45, reset/resume/charge 59/60, empty clip rejection without punch, 5 view
  punch events, no mismatch/crash.
- `aimtrainer_mp_scope_render_rate_v1` P20: generation 1707 run
  `20261228_230436` PASS 7/7; render-rate independence.
- `aimtrainer_mp_bow_v1` P23-P25: generation 1711 run `20261228_234909`
  PASS 22/22. 3 fired shots: 1 tick 10 m/s, 60 ticks 50 m/s x2; gravity
  9.81 downward; 151 charged events; 3 created/contact/resolved/expired;
  254 rendered; cancel 1; clip 999→996, reserve 9999; 0 dup/mismatch/tunnel/
  crash. Projectile 1 (10 m/s aim torso) fell under gravity and hit world
  floor at `[0,-4.31,0.15]` tick 982, straight-line expected z≈2.99 →
  vertical drop ≈2.84m; projectile 2 (50 m/s full) hit NPC torso
  `[0,2,2.077]` body damage 80; projectile 3 (50 m/s full aimed above head
  z4.2) clipped head top at `[0,2,3.36]` for head damage 200 (max head value,
  not a world near-miss). Earlier `20261228_230844` gen 1707 PASS 20/20
  (visible/collision radius 0.15 tolerance fix, speeds 10/50, contact/
  resolved/expired/damage, cancel, modifiers, clip/reserve, no dup/mismatch/
  tunnel/crash). Preserved copy `.dev/aim-b-proof-journals/20261228_234909/`.
- `aimtrainer_mp_grapple_v1` P26/P27: generation 1708 run `20261228_233233`
  PASS 12/12. Attach tick 1011 world first contact anchor
  `[6.622,5.494,0.15]`; 21 pull events ticks 1012-1032 monotonic owner position
  `[0,-12,1.96]`→`[5.94,3.74,1.90]`, distance 17.96→2.57m, speed min 41.30 max
  49.89 <= 50 cap; release tick 1033 reason `released`, `visual_cleaned=true`;
  0 pulls after release; 53 `grapple.rendered`; 0 speed_exceeded/orphan/crash.
  Preserved copy `.dev/aim-b-proof-journals/20261228_233233/`.
- `aimtrainer_mp_grapple_moving_anchor_v1` P26/P27: generation 1711 run
  `20261228_234815` PASS 12/12. Actor attach tick 909 at contact
  `[0,2,2.684]` (NPC anchor); 18 pull events ticks 910-927; anchor offset moved
  from `[0,2,2.684]` to `[0.4,2,2.684]` at tick 919 and subsequent owner step
  redirected toward moved anchor; speed 49.99997-50.00002 ≤ scenario 50.01
  tolerance/cap 50; death release tick 927 reason `death`,
  `visual_cleaned=true`; 56 rendered; 0 arrived/speed_exceeded/orphan/crash.
  Preserved copy `.dev/aim-b-proof-journals/20261228_234815/`. Earlier failures
  and causes: `233333`/`233753`/`233920`/`234127` NPC actor attach failed
  because C/NPC policy+native movement carried the NPC away from the authored
  aim point (speed_scale small still moves natively); fixed deterministically
  with frozen preset + `moveanchor` anchor offset step after first contact.
- `aimtrainer_mp_npc_tools_v1` P28 tool portion: generation 1712 run
  `20261228_235342` PASS 7/7. 48 NPC beam samples hit player target id 1
  (torso, point `[0,-11.4,2.612]`, `damage_applied=1`, ammo 999999→999951),
  48 NPC tool damage events, 48 native `server.damage.applied` with
  `attacker_type=npc`, `target_actor_id=1`, `target_actor_type=player`,
  `tool_id=beam`, `attacker_id=100`, health 100→52; 48 beam rendered; 16 NPC
  tool actions; 0 crash. Earlier generation 1711 run `20261228_235017` FAILED
  only `A-NPC-DAMAGE-OWNER`: NPC equipped/action 14/beam sample 42 all hit
  world/rendered 42 passed (A-NPC-HIT passed because it did not filter
  hit_kind). Root cause: beam code selected first `candidate.isNpc` only, so
  an NPC beam could never damage a player. Fix in generation 1712 selects first
  eligible actor (player or NPC) from the shared raycast. Earlier C-owned
  `aimtrainer_mp_npc_parity_*` scenarios PASS on gen 1707/1708 (`232433` beam,
  `232523` bow, `232618` grapple, `232702` rifle, `233004` scoped); they verify
  NPC action acceptance/absence of rejects while the native runtime shares the
  same state machine and damage owner. Known minor field limitation: beam
  sample `target_kind` uses the `npc` actor-contact label for both victims;
  authoritative victim identity is in `server.damage.applied.target_actor_id=1`
  / `target_actor_type=player`.
- Screenshots: each B run captures client screenshot via `screenshot_at_tick`
  under `logs/2026-12-28/<run>/client-01/screenshots/` (copied for preserved
  runs under `.dev/aim-b-proof-journals/<run>/`).

## Proof limitations (honest)

- P17 crouch/obstruction/visual-width-no-collision is only partially asserted
  by the beam scenario (world misses/obstruction and duplicate probe covered;
  crouch pose query exercised by shared eye height hook but no dedicated
  crouch assertion).
- P22 client-visible camera punch and damage-received punch are emitted as
  `luau.tool.view_punch` with cause/client and metrics exclusion; a human
  visual check of the local camera punch is not claimed.
- P24 gravity/downward trajectory, world contact and fast swept travel are
  covered by bow run `20261228_234909` (10 m/s shot fell ~2.84m below straight
  line to floor; 50 m/s shots hit torso/head; no tunnel/mismatch); a true
  near-miss above the NPC was not achieved (the aimed-above shot clipped the
  head top due gravity, proving head damage 200 instead). Numeric client-server
  reconciliation error is not separately measured; edge-contact matrix limited
  to torso/head/world contact.
- P28 `aimtrainer_mp_npc_tools_v1` B scenario exercises NPC beam parity;
  scoped/bow/rifle/grapple NPC parity is covered by C-owned parity scenarios
  (NPC action acceptance) plus shared runtime source path, not separate full
  B scenario assertions for each tool's native sample/damage chain.
- Human visual/multiplayer acceptance is not claimed by any automated PASS.

# Decision record

## Change: one generic fixed-tick tool runtime and shared owner reuse

- Problem and observed evidence: P17-P28 require beam/scope/bow/grapple plus
  camera region query and attributed damage; duplicating damage or projectile
  physics would create competing owners and split proof events. Initial
  implementation already emitted tool events but needed single ownership.
- Options considered: (1) per-tool C++ handlers with independent damage and
  projectile code — rejected because duplicate truth and divergent fixes;
  (2) one `AimTools` runtime state keyed by actor, routing damage through
  `MimitaNet::applyActorDamage` and projectile motion through shared
  `simulateProjectileTick`, plus minimal identity hooks in existing FOV/
  movement owners — chosen.
- Why this option: one state machine serves player and NPC inputs, one damage
  owner carries attribution, and non-trainer behavior stays unchanged when no
  tool/modifier is active.
- Falsifiable check: beam/scope/bow scenarios on gen 1707 and grapple on gen
  1708 emit the required `luau.tool.*` chain and native damage owner events
  with no duplicate damage path; `aimtrainer_mp_beam_v1` PASS 17/17, scope
  24/24, grapple 12/12.
- Rollback: revert `src/tools/**` and the minimal hook lines in
  `server-damage.cpp`, `server.h`, `server-players.cpp`,
  `engine-tick-camera.cpp`.

## Change: downward projectile gravity and authoritative grapple pull

- Problem and observed evidence: generation 1707 grapple run `231253` fired
  but never attached to the floor because `advanceToolProjectile` passed
  `-gravity` to `simulateProjectileTick`, whose kernel already applies positive
  downward gravity (`velocity.z -= config.gravity * dt`); hooks curved upward
  and outlived the 39-tick hold. Run `230954` showed pull `owner_before`/
  `owner_after` alternating between two positions because client movement
  reports overwrote the server pull each tick.
- Options considered: (1) aim scenarios lower/release timing only — rejected
  because upward gravity and client overwrite are real behavior defects;
  (2) add a second server-side position correction packet path — rejected
  because it duplicates existing authoritative transform/pull owners;
  (3) pass positive gravity and hold pulled player pose via existing
  `ServerPlayer` authoritative-transform acknowledgement plus position-
  correction snapshot flag during attachment and a bounded settle window —
  chosen.
- Why this option: fixes the physics sign at the single shared kernel boundary
  and preserves server authority over pull without editing A-owned snapshot
  files; client reconciles through existing snapshot correction path.
- Falsifiable check: gen 1708 grapple world run `20261228_233233` attached tick
  1011 at floor anchor `[6.622,5.494,0.15]`, 21 monotonic pull events with speed
  ≤49.89 (cap 50), final owner `[5.94,3.74,1.90]`, and no pull after release.
- Rollback: restore `cfg.gravity = -gravity` and drop the `pullHolds` map/
  helper calls in `aim-tool-runtime.cpp`.

## Change: beam targets first eligible actor for NPC/player parity

- Problem and observed evidence: generation 1711 run `20261228_235017`
  (`aimtrainer_mp_npc_tools_v1`) showed 42 NPC beam samples all
  `hit_kind=world` with `damage_applied=0`, and `A-NPC-DAMAGE-OWNER` count 0,
  because the beam tick filtered `ray.actors` to `candidate.isNpc`; an NPC's
  own raycast could therefore never select the player even when the ray
  crossed the player torso.
- Options considered: (1) special-case NPC beam to search players separately —
  rejected because it creates a second targeting path and could break
  player-side first-actor ordering; (2) use the existing camera-accurate
  `raycastInternal` ordered actor list and take the first eligible actor
  (player or NPC; self already excluded) before world/part distance compare —
  chosen.
- Why this option: one ordered raycast owner serves both attacker kinds and
  routes to the single `applyActorDamage` owner, which still enforces
  friendly-fire/validity policy.
- Falsifiable check: gen 1712 `aimtrainer_mp_npc_tools_v1` run
  `20261228_235342` PASS 7/7: 48 NPC beam samples target player id 1 torso
  with `damage_applied=1`, 48 native `server.damage.applied` with
  `tool_id=beam, attacker_type=npc, target_actor_id=1, target_actor_type=player`,
  health 100→52; no crash. (Sample `target_kind` field still uses the `npc`
  actor-contact label; authoritative victim kind is in the damage event.)
- Rollback: restore the NPC-only candidate filter in the beam branch of
  `src/tools/aim-tool-runtime.cpp`.

## Change: deterministic moving-anchor and death-cleanup harness

- Problem and observed evidence: moving-anchor runs `233333`/`233753`/
  `233920`/`234127` failed `A-ATTACHED-ACTOR` because C's NPC policy/native
  movement carried the NPC away from the fixed scenario aim point (~20 m/s;
  small `speed_scale` did not slow native movement), and `kill host` emitted
  release reason `respawn` because aimtrainer instant respawn advanced spawn
  generation before runtime observed death.
- Options considered: (1) time static aim against uncontrollable native NPC
  drift — rejected as nondeterministic; (2) modify C/NPC files — out of B
  ownership; (3) freeze `grapple_moving` NPC at authored aim point and add
  B-owned `aimtool moveanchor <actor> <dx> <dy> <dz>` to shift the attached
  actor anchor offset deterministically; cancel active tool effects with
  reason `death` immediately in debug kill before instant respawn — chosen.
- Why this option: keeps proof inside B-owned runtime/scenario, deterministically
  exercises anchor offset tracking and death cleanup, and does not disturb C
  creation or A host files.
- Falsifiable check: gen 1711 `aimtrainer_mp_grapple_moving_anchor_v1` run
  `20261228_234815` PASS 12/12 with actor attach, 2 distinct pull anchors
  (`[0,2,2.684]`→`[0.4,2,2.684]`), 18 pulls before death, release tick 927
  reason `death` visual_cleaned true, no arrived/speed_exceeded/orphan/crash.
- Rollback: remove `moveanchor` handler/debug function and restore prior
  `grapple_moving` preset/kill behavior; scenario-only changes are isolated to
  `aimtrainer_mp_grapple_moving_anchor_v1.json`.

## Change: proof scenario timing/assertions

- Problem and observed evidence: world grapple run `231253` released before
  hook reached world target because old delay assumed closer target; bow radius
  assertions failed float32 exact equality (6e-9 difference); scope head aim
  z=2.15 hit torso/body; bow lacked a gravity world-shot edge near miss.
- Options considered: (1) loosen production events — rejected; (2) correct
  scenario aim geometry/timing and use approximate tolerance for float32
  radius assertions, add world near-miss assertions and explicit pull count/
  anchor movement assertions; keep production payload precision — chosen.
- Why this option: keeps runtime values full precision while making scenario
  expectations physically accurate and stronger.
- Falsifiable check: bow PASS 20/20 gen 1707 (`230844`) after radius fix;
  scope 24/24; grapple world 12/12 gen 1708; final bow run on gen 1710 must
  pass world-contact/near-miss assertions.
- Rollback: revert scenario JSON edits only.
