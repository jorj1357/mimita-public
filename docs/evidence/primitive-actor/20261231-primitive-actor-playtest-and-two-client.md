# Primitive-part actor — Play Test and two-client proof

Date: 2026-12-31
Issue: `issue-e449b56a4e8b` (authored actor model), related `issue-95ed539d592d`
Rules: `R-MAP-EDITOR-AUTHORED-ACTOR-01`, `R-ANIM-LUA-03`
Pinned executable artifact: `2026-12-31T07-40-12.041170Z`
EXE SHA-256: `D0284707DD94B823377769DCF112C5EB173DE01B7491EBBFB2BC5F740DD4556C`
Final game generation: **1760** (`build/game/generation-1760/game-g1760.dll`,
SHA-256 `16e07918b87f108a6974c96b518eac5a6dbe5e158931d8bfc5d67ebf6e7a8dc8`,
attempt `game-dll-20261231T185740222300Z-839950`, request
`build-request-dfde849d9741`).

No `ServerPlayer` layout field changed in this slice, so the previously cold
rebuilt EXE artifact was reused; every proof below pins generation 1760.

## What was built

- Primitive authored parts live in the existing `MapAttachment.value` JSON
  (`primitive=true`, `shape="box"`, `size`, `offset`, `color`, `visible`,
  `collision`, `part_name`, optional `role`). Default humanoid parts are centred
  on the shared `Player` capsule origin.
- `mapeditor actor_primitive_spawn <actor_id>` creates one actor, one
  `ActorObject`, default revolver inventory and six editable `ActorPart`s.
  `actor_select` / `actor_transform` / `actor_field` edit shape, size, colour,
  offset, collision, visibility, material, name and role; undo/redo and
  save/reopen use the existing editor owners.
- Play Test spawns the authored actor as an NPC in the reserved authored ID
  namespace, builds the primitive rig through `ActorParts::buildPrimitiveRig`,
  and keeps it runtime-owned (no spawn impulse, no mode fallback profile).
- `animation.rig_info` returns the actual primitive node names and rest hash;
  `animation.claim` and `animation.set_pose` accept arbitrary named parts.
  Mode-5 `RagdollStatePacket` carries local translation / rotation / scale for
  up to six parts. The client interpolates through the shared
  `RagdollReplicationState` buffer, applies the local pose to the primitive
  skeleton, emits bounded 30 Hz `anim.primitive.pose.applied` samples, and does
  not load an avatar GLB for primitive rigs.
- Primitive parts render with solid authored colours (`uUseColor=1`) instead of
  the avatar/default texture.
- Mode-5 presentation samples one clamped packet interval behind the newest
  packet (`now - clamp(targetMs - prevMs, 60..120 ms)`) so two received frames
  interpolate continuously and a batched snapshot cannot compress a pose delta
  into a fast spike. The shared `RagdollReplicationState::sample` fallback for
  other modes is unchanged and filed as `issue-c3e55bcb26e8`.

## Final single-client Play Test

Run **`20261231_190242`**, generation 1760, scenario
`devscripts/scenarios/map_editor_actor_primitive_v1.json`, project
`game_authoring_primitive_actor_u`.

- Result: **PASS 27/27**, no failed assertions, no `process.crash`.
  Result file: `logs/2026-12-31/20261231_190242/scenario-results/map_editor_actor_primitive_v1-scenario-map_editor_actor_primitive_v1-504dc1b7.json`.
  Journal: `logs/2026-12-31/20261231_190242/client-01/events.jsonl`.
- Editor: primitive spawn 6 parts; accepted edits `size_x`, `color_r`,
  `size_z`; rejected `size_y` (`invalid_size`), `color_g` (`invalid_color`),
  `shape` (`unsupported_shape`); undo/redo; preview built/rendered primitive
  with 6 parts; `actor_pick_probe - torso` matched `prim_actor_torso` at
  distance `2.100763` with 6 pick bounds.
- Persistence: `editor.project.saved` map hash
  `b7032b1cc7345ea0127a639e9bc72b054cc042b29dd84105c3f8edad665910de`,
  `editor.request.completed op=project.open ok=true` revision 15.
- Play Test: `map-editor.actor.playtest.spawned` primitive=true,
  primitive_part_count=6; server rig built 6 parts; script `primitive.rig_info`
  returned `head,leftArm,leftLeg,rightArm,rightLeg,torso` hash
  `0183bd70f8d31821`; `primitive.claim` claimed=1, negative_rejected=1,
  negative_rev=0; `primitive.pose_negative` negative_rejected=1;
  `anim.script.activated` and `anim.script.pose_applied` (`owner_mode=luau_full`)
  observed.
- Collision against rendered parts: `primitive.collision_raycast` at actor
  `(6, 0, 2.81)` hit `torso` at distance `1.47968`, hit `head` at distance
  `1.68119` with head flag 1, and missed empty space (`miss_hit=0`).
- Physical walk collision: player walked into the actor, was deflected around
  the shared capsule contact boundary, and never passed through the root:
  `min_planar_dist=1.4020 m`, `max_lateral=5.2161 m`, `blocked=1`
  (`primitive.collision_walk` and `primitive.collision_walk_trace`).
- Screenshots (client-01):
  `1622-primitive_actor_playtest.png`,
  `2266-primitive_actor_collision.png`,
  `2372-primitive_actor_editor_ready.png`,
  `3429-primitive_actor_reopen_ready.png`.
  They show the recoloured actor (beige head, pink torso, blue arms, dark legs)
  in editor preview and live Play Test.

## Final two-client proof

Run **`20261231_190212`**, generation 1760, profile
`devscripts/dev-profiles/primitive-actor-proof.json`, map
`authored_primitive_actor_mp_proof`, launch mode 53 sandbox, local project
`authored_primitive_actor_mp_proof`. Harness result:
`C:\Users\guita\AppData\Local\Temp\opencode\primitive_actor_mp_result.json`
(persisted copy in this directory as `20261231_190212-metrics.json`).

- Result: **PASS**, `errors=[]`. Run directory
  `logs/2026-12-31/20261231_190212/` (`server-01`, `client-01`, `client-02`
  journals and screenshots).
- Both clients bound the primitive actor (`client.npc.primitive.bind`,
  `authored_actor_id=prim_actor`, `part_count=6`, `model_loaded=true`), built the
  6-name primitive rig from the snapshot (`head,leftArm,leftLeg,rightArm,rightLeg,torso`),
  and emitted zero `client.npc.avatar.bind` events for the primitive actor
  (no avatar GLB fallback).
- Server script: `primitive.rig_info` hash `0183bd70f8d31821`;
  `primitive.claim` claimed=1 negative_rejected=1; `primitive.pose_negative`
  negative_rejected=1; `luau.animation.claim_rejected`=1 and
  `luau.animation.pose_rejected`=1; `combat.raycast` hit `torso` and `head`
  at distance `1.66 m` each and missed empty space (`miss_hit=0`).
- Server parts sampled with the animated pose (last sample): head
  `(0.06, 0.01, 3.17)`, leftArm `(0.00, 0.79, 2.17)`, leftLeg `(0.00, 0.26, 0.93)`,
  rightArm `(0.00, -1.28, 2.61)`, rightLeg `(0.00, -0.26, 0.93)`, torso
  `(0.00, 0.00, 2.21)`. Script `primitive.pose_tick` emitted 44 samples
  (first tick 30 at root `(0, 0, 1.80)`; last tick 1320 at
  `(0, 0, 1.81)`), proving the actor stayed at its authored pose while the
  Luau channels animated.
- Client continuity (30 Hz `anim.primitive.pose.applied`, steady-state excludes
  samples bracketing client main-thread stalls >150 ms plus 350 ms catch-up
  grace; script analytic peak is ~336 deg/s = 38 deg * 7 rad/s + 70 deg
  smoothstep attack):
  - client-01: 517 samples, 2694 clean part-pair comparisons, max clean angular
    step **14.54 deg**, max clean angular rate **365.25 deg/s**; world
    translation step 0.0 m. Raw max across render stalls: 56.3 deg / 543.0 deg/s
    (stall gaps 368 ms and several ~200 ms); these are client frame gaps, not
    interpolation steps.
  - client-02: 287 samples, 1410 clean part-pair comparisons, max clean angular
    step **13.79 deg**, max clean angular rate **372.58 deg/s**; world
    translation step 0.0 m. Raw max 77.6 deg / 1687.4 deg/s occurred around a
    4.38 s client main-thread stall (`network.client.snapshot.applied`
    interarrival 4628 ms, `snapshots_missed=248`); after re-entry the catch-up
    grace excludes it from steady-state numbers.
- Cross-client agreement: script holds its last accepted pose during ticks
  1000–1120 (`primitive.hold_start` wall `19:02:29.145Z`,
  `primitive.hold_end` `19:02:31.144Z`). Both clients converged to
  `source_tick=499` with all 6 parts and **0.0 deg max quaternion difference /
  0.0 m max world translation difference**.
- Reliable session mismatch: 0 on both clients and the server.
- Screenshots:
  - client-01: `1243-primitive_actor_client01.png`,
    `1521-primitive_actor_walk_collision.png`,
    `1726-primitive_actor_client01_late.png`,
    `2004-primitive_actor_hold.png`.
  - client-02: `830-primitive_actor_client02.png`,
    `845-primitive_actor_client02_late.png`,
    `1107-primitive_actor_hold.png`.
  Both clients show the recoloured primitive actor in the live scene (the
  client-02 view has the local player in front of part of the actor; both
  bind, rig and pose agreement are also proven numerically above).

## Build history and postmortems

All builds were requested through the root dev-loop with queued build notes
and approved requests; no compiler/build script was invoked directly.

| Gen | Attempt | Request | Total s | Slowest TU | Note |
| --- | --- | --- | --- | --- | --- |
| 1753 | `game-dll-20261231T175047074985Z-35ab31` | `build-request-24de056bd57d` | 435.6 | `map-editor.cpp` 105.2 s | full primitive slice; queue wait 380.1 s, peak CPU 100%, min free 465 MB |
| 1754 | `game-dll-20261231T180337966236Z-0e4395` | `build-request-d9d6cabe3457` | 56.8 | `server-npcs.cpp` 37.5 s | runtime-owned NPC guard |
| 1755 | `game-dll-20261231T180635727884Z-5c08fd` | `build-request-5355e74f7a41` | 49.5 | `map-editor.cpp` 41.2 s | centred geometry + focus framing |
| 1756 | `game-dll-20261231T182108542270Z-788e9b` | `build-request-adb5b494da76` | 42.9 | `server-npcs.cpp` 28.2 s | zero spawn impulse for authored primitive actor |
| 1757 | `game-dll-20261231T182519056193Z-428854` | `build-request-c66c5f47057f` | 17.8 | `player-render.cpp` 9.5 s | solid authored colour rendering |
| 1758 | `game-dll-20261231T184646574809Z-9f2723` | `build-request-4c96f8cf5a6b` | 28.9 | `multiplayer-interpolation.cpp` 11.9 s | mode-5 interpolation continuity fix; object scan 8.3 s |
| 1759 | `game-dll-20261231T185233514970Z-c0810e` | `build-request-e0a76bf693f0` | 24.9 | `player-animation.cpp` 17.1 s | 30 Hz applied-pose samples |
| 1760 | `game-dll-20261231T185740222300Z-839950` | `build-request-dfde849d9741` | 29.5 | `multiplayer-interpolation.cpp` 17.5 s | clamp mode-5 interval 60–120 ms; peak CPU 86.4%, min free 4994 MB |

Postmortems are in `.dev/build-timings/<attempt>.json` (`postmortem` object).
Earlier pre-compile failure `build-request-8d8e65c2ee82` was caused by a stale
packet ledger/header and was fixed by canonical
`python devscripts/packet_registry_codegen.py` (`--check` ok, `packets=92`).
The largest measured build cause in the initial slice was compile pressure
plus queue contention on `map-editor.cpp` (435.6 s total, 380.1 s max queue
wait, peak CPU 100%, 465 MB free); subsequent single-TU builds stayed 17.8–56.8 s
with 2 compiled / 803 skipped objects. Suggestions recorded from the
postmortems: reduce include/PCH fanout in `map-editor.cpp`, keep concurrent
runs off the critical path, watch object-cache scan freshness/stat prewarm
(`object_scan` 8.3 s on gen 1758), and watch slowest TUs/CPU/memory.

## Failures found and resolved during the slice

- `20261231_180001` (gen 1753): project ID already existed in LocalAppData,
  actor spawned under player spawn, and the sandbox fallback overwrote idle
  behavior with `nervousbad`. Fixed with fresh project IDs, actor placement,
  and the runtime-owned guard (gen 1754).
- `20261231_181014` (gen 1755): duplicate project ID; reran with a fresh ID.
- `20261231_181431`: Luau compile failed because a literal `;` in the encoded
  inline script comment truncated the `script-save` payload; comments/strings
  were made semicolon-free.
- `20261231_181615` (gen 1755): actor drifted +12.16 m from its authored pose
  because `finalizeActorSpawn` applied a 20 m/s spawn impulse; raycast/collision
  failed as a result. Fixed in gen 1756 by zeroing primitive actor velocity
  after spawn.
- `20261231_182250/182744`: primitive parts rendered dark/default texture;
  fixed in gen 1757 with solid authored colour rendering (`uUseColor=1`).
- `20261231_183013`/`183128`: walk direction was camera-relative and missed the
  actor; harness/scenario aims the camera straight along the actor axis and
  verifies deflection/capsule contact.
- `20261231_183752`: two-client fixture inherited RPG managed lifecycle, which
  killed/respawned the authored actor with a roster avatar and default spawn;
  the proof fixture was moved to sandbox mode and its default arena ball moved
  away from the actor so its body contact no longer damaged the actor.
- `20261231_184038`/`184259`: 15 Hz `anim.primitive.pose.applied` samples
  aliased the 15 Hz packet arrival, and `RagdollReplicationState::sample`
  returned `target` whenever `t <= prevMs`, causing 780–977 deg/s steps.
  Mode-5 sampling now interpolates one clamped packet interval behind (gen
  1758/gen 1760) and logs at 30 Hz (gen 1759). The shared header fallback is
  unchanged and filed as `issue-c3e55bcb26e8`.
- `20261231_185532`/`190022`: batched/late packet delivery collapsed
  `targetMs - prevMs` and compressed angular changes; clamped to 60–120 ms in
  gen 1760. The remaining raw spikes in the final run occur only across
  measured client main-thread stalls and are reported separately.

## Limits

- Human visual acceptance is still separate and is **not claimed**; only
  framebuffer screenshots and numeric journal evidence are recorded here.
- Client-02 visible-window runs on this host showed occasional 0.2–4.4 s
  main-thread stalls (snapshot interarrival spikes); steady-state continuity
  excludes those gaps, while raw stats and stall evidence are preserved.
- The ramp/attack proof uses the existing mode-5 six-slot packet; more than six
  primitive parts rejects claim (`primitive rig exceeds 6 replicated parts`).
- Primitive `collision=false` consumption is explicitly deferred in
  `docs/specs/entity-editor/entity-editor.md`; MVP primitive parts are solid.
- Local test projects `game_authoring_primitive_actor_h..u` and the two-client
  fixture project remain in LocalAppData as preserved test artifacts; no
  unrelated local/studio data was touched.
