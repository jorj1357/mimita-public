# Playable primitive actor correctness — collision=false, shared rig order, server part hitboxes, 16-part replication

Date: 2027-01-01 UTC. Issues `issue-e449b56a4e8b`, `issue-95ed539d592d`. Build and
runtime evidence are separate; human visual acceptance is unclaimed.

## What changed

- `collision=false` authored parts stay visible (render mesh, colour, bounds for
  editor picking) but their collision triangles are cleared, so movement
  containment, server body-part samples, hit validation, weapon/melee traces and
  actor damage volumes exclude them (`src/entities/actor-part-transforms.cpp`
  plus triangle-empty guards in combat/server sample owners).
- Server-authoritative hitboxes for the playable primitive character are derived
  from the authored part definitions + the owned Luau pose + the rewound root
  position/yaw (`ActorParts::buildPlayerCharacterPoseBoxes`, consumed by
  `server-attack.cpp` and `server-contact.cpp`) instead of the static humanoid
  template. Bounded evidence event:
  `map-editor.actor.primitive.server_boxes`.
- Dedicated-server/player Luau claims and `animation.rig_info` now use the
  authored primitive rig node order and hash (`ActorParts::primitiveRigLayout`,
  matching `buildPrimitiveRig` and `computeRigHash`) rather than the virtual
  canonical order. This fixes the slot/part mismatch where a torso rotation
  landed on `head` because the client rig sorts by attachment id
  (`antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso`).
- Mode-5 Luau full-rig replication now supports up to 16 parts through chunked
  `RagdollStatePacket` frames selected by `PacketHeader::reserved` (0..2;
  `count` = total parts), with client chunk assembly and server-tick
  interpolation in `src/entities/luau-rig-replication.*`. Six-part packets are
  byte-identical to the previous single-chunk stream.
- `buildPrimitiveRig` clears legacy avatar cosmetics (`Player::clearCosmetics`)
  on primitive bind.

## Builds

- Generation **1783**, DLL
  `build/game/generation-1783/game-g1783.dll`, SHA-256
  `d224a040159e942e285520c9eaeab779889d9fe435efd55304ab420e54273196`,
  attempt `game-dll-20270101T011857641495Z-83ba16`, request
  `build-request-da494288a22a`. Contains this slice.
- Generation **1784**, DLL
  `build/game/generation-1784/game-g1784.dll`, SHA-256
  `94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164`,
  attempt `game-dll-20270101T012909419917Z-dbd295`. Built from the same shared
  tree after 1783 and includes this slice plus concurrent
  editor/multiplayer/settings changes; used for the two-client run because
  `--start-test-client` loads the current generation.
- Generation **1785**, DLL
  `build/game/generation-1785/game-g1785.dll`, SHA-256
  `fdf3577a9588cb8c0f53fde3c7bd755bff114f68084d8b823ec75430c3f74140`,
  attempt `game-dll-20270101T014944672524Z-1d5867`, request
  `build-request-8ba68a6788e2`: converts server `ServerPlayer.yaw` degrees to
  radians for `buildPlayerCharacterPoseBoxes` root rotation.
- EXE artifact unchanged: `2026-12-31T07-40-12.041170Z`.

## Single-client run `20270101_013103` (generation 1783)

Project `game_authoring_actor_correctness_v1`: `player_character` spawned by
`mapeditor actor_primitive_spawn`, then fixture commands added `antenna`
(collision=true) and `ghost_hat` (size 0.8×0.8×0.25, collision=false, above the
head); Luau animation was edited through the real Open Script / code editor UI
and saved. Operator report:
`docs/evidence/playable-character/20270101_013103-operator.json` — **42/42
steps evidenced**.

- Bind: `client.player.primitive.bind` 11 times, last `built=true parts=8
  names=[antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso]`.
- Claim: `playable_character.anim.claim player=1 rev=1 node_count=8
  nodes=antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso
  rig_hash=8aac5c082f0f5687`.
- Pose: 55 `anim.primitive.rig.pose.applied` events, each `part_count=8
  owned_mask=255`; 650 first-six `anim.primitive.pose.applied`; 41
  `luau.pose.received`. Named mapping is correct: on the same sampled tick,
  `torso` carries the z-axis torsion channel (`quat ~ [0.9911,0,0,-0.133]`),
  `head` carries the small x/y nod, `antenna` the y-axis rotation, `ghost_hat`
  the z-axis rotation, left/right arms/legs carry opposite x swings.
- Collision=false: `ghost_hat` remains in bind/pose/names; server and client
  collision consumers skip empty collision triangles. Server box proof is in
  the two-client run below.
- Cosmetics: 10 `cosmetic.render` events (default `abusiveboy` spike hair) end
  at `01:32:07.237Z`; first primitive bind is `01:32:07.745Z`; no
  `cosmetic.render` occurs after any primitive bind.
- Tool: `primitive_tool.use` sequence 1 wound 100→60 at tick 1028 and sequence 2
  heal 60→85 at tick 1261; client HUD `primitive_tool.client_ui` rendered.
- Limb-rotation drift: playable position is stable at `(12.161,-12,2.31)` for
  ticks 120–1020 (~15 s) while all 8 limbs rotate. The only pre-move shifts are
  0.16 m in y at ticks 1050 and 1290, coinciding with the two `agent.shoot`
  attack commands (weapon recoil), not with limb animation; then the deliberate
  `agent.move` travels to y≈−26.99. NPC drift was not reproduced in this run.
- Screenshots: `logs/2027-01-01/20270101_013103/client-01/screenshots/`
  (`dump_eight_part_character`, `open_anim_script`, `replace_anim_buffer`,
  `start_playtest_ui`, `observe_character_pose-frame_00..07`,
  `use_tool_wound`, `use_tool_heal`, `move_character`).
- Clip: `docs/evidence/playable-character/20270101-013103-8part-pose.mp4`
  (+ `.json` manifest).

## Two-client run `20270101_020804` (generation 1785)

Operator report:
`docs/evidence/playable-character/20270101_020804-two-client-operator.json` —
**11/11 steps evidenced**. Client-01 opened the project and clicked Play Test;
because another agent's run held UDP port 1357, the host started Play Test on
fallback port **24567** (`map-editor.playtest.started playtest_port=24567
room=LOCAL-RH6P`); client-02 joined `127.0.0.1:24567` (join accepted,
`assigned_player_id=2`, `required_map_id=game_authoring_actor_correctness_v1`,
`server_run_id=20270101_020804`). Both clients rendered the tool HUD.

- Both clients bound the 8-part playable character:
  `client.player.primitive.bind` with `parts=8` and the same 8 names on
  client-01 (local + remote) and client-02 (local).
- Server claims for players 1 and 2 both report `node_count=8` and identical
  `rig_hash=8aac5c082f0f5687` with the authored order.
- Full-rig pose presentation: client-01 391 and client-02 336 unique
  `server_tick` samples of `anim.primitive.rig.pose.applied` (8 parts,
  `owned_mask=255`). On 51 matched server ticks the max local translation
  difference is 0.0 m and the max local quaternion difference is 0.036°
  (`leftLeg`).
- Server-authoritative part boxes: 4
  `map-editor.actor.primitive.server_boxes` events (ticks 2498, 3309, 3734,
  4646; player ids 2,2,1,1) with `box_count=7` and names
  `[antenna,head,leftArm,leftLeg,rightArm,rightLeg,torso]`. `ghost_hat`
  (`collision=false`) is absent; `antenna` (`collision=true`) is present.
  Example tick 2498 player 2: antenna centre `(-12.048,0,4.06)`, torso centre
  `(-12.048,0,2.71)`, arms at x −11.58 / −12.52, legs at x −11.93 / −12.16,
  all with the root at the posed player location.
- Tool: 4 `primitive_tool.use` events on the host journal — player 1 wound
  100→60, heal 60→85; player 2 wound 100→60, heal 60→85; HUD events 31/24 on
  the two clients.
- Cosmetics: last `cosmetic.render` before primitive binds on client-01
  (`02:08:51.091Z`) and client-02 (`02:09:21.170Z` vs client-02 bind
  `02:09:22.256Z`).
- Screenshots (both clients where relevant):
  `logs/2027-01-01/20270101_020804/client-01/screenshots/` and
  `client-02/screenshots/` (`capture_two_clients_character`,
  `client_a_tool_wound`, `client_b_move`, etc.).
- Clips: `docs/evidence/playable-character/20270101-020804-two-client-tool-a.mp4`
  and `20270101-020804-two-client-move-b.mp4` (+ manifests).

## Earlier two-client run `20270101_014154` (generation 1784)

Operator **11/11** on generation 1784 (`94777eeb...`): both clients bound 8
parts; 8 matched server ticks max 0.033° / 0.0 m; server boxes `box_count=7`
excluding `ghost_hat`; 4 tool wound/heal events and HUD on both clients. That
run preceded the yaw-unit fix; the 020804 run on 1785 supersedes it for current
evidence. Evidence JSON: `20270101_014154-two-client-operator.json`.

## Metrics file

`docs/evidence/playable-character/20270101-actor-correctness-metrics.json`
contains the extracted counts, pose agreement, tool events, server box samples,
cosmetic timestamps and stability window used above.

## Limits / open items

- Human visual acceptance of the 8-part character, `collision=false` hat visual
  state and cleared hair remains separate and unclaimed.
- Client-side raycast exclusion of a `collision=false` part is proven by the
  shared triangle-empty guards and the server-authoritative 7-box output; a
  dedicated client aim/raycast event against `ghost_hat` was not separately
  automated.
- NPC drift during limb rotation was not reproduced in this playable-character
  run; a dedicated primitive-NPC run is still needed to close that item.
- Client-02 startup under `--start-test-client` follows the current published
  generation, so two-client runs must pin matching current generations (the two
  earlier attempts with pinned 1783 while 1784 published failed at join because
  client-02 loaded 1784 and exited before processing the queue).
- Play Test listen host falls back to port 24567/24568 when another active run
  owns 1357; the client-02 join must use the actual `playtest_port` from
  `map-editor.playtest.started`. An intermediate run (`20270101_020323`) had
  client-02 join another run's 1357 and failed map load; it is excluded from
  proof data. `20270101_020804` joined the correct 24567 host and is the cited
  two-client proof.
- Host crash `issue-55883d1dde58`, Luau GUI migration and integrated TDM
  acceptance remain open.
