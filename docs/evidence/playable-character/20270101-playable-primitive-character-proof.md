# Playable primitive-part character, Explorer scripts, authored Tool, two-client proof

Date: 2027-01-01 UTC. Issues `issue-e449b56a4e8b`, `issue-d5ea6b6b7baf`,
`issue-e69e3db5d882`. Build and runtime evidence are separated.

## Source and build

- Published generation **1779** (`build/game/generation-1779/game-g1779.dll`,
  SHA-256 `5c9f999b5ff7b0342ef38dbc6eef2d1382d52a1fa31b48c79d3d243d81db754f`,
  attempt `game-dll-20270101T000212937726Z-c85d52`, request
  `build-request-b152dd6905fe`) added:
  - `AuthoredActor.player_character` persisted in map JSON, Map Editor field
    `player_character` (rejecting a second playable actor) and tracked
    `mapeditor_actor_player_character_toggle`.
  - Play Test skips spawning the playable actor as an NPC duplicate.
  - Client local player (`engine-tick-render.cpp`) and remote ENTITY_PLAYER
    replicas (`multiplayer-tick.cpp`) bind to the authored primitive actor rig
    via `ActorParts::buildPrimitiveRig` and emit `client.player.primitive.bind`.
- Published generation **1780** (`build/game/generation-1780/game-g1780.dll`,
  SHA-256 `8952fac9207fbf54bd57f474fbfe463a3be34619b156b59f5741f62797bcf250`,
  attempt `game-dll-20270101T002437831903Z-a74725`, request
  `build-request-45618852bd24`) moved the `shotsThisTick`/`attackPktsThisTick`
  reset from `serverRuntimeSimulatePlayers` to the end of publish so Luau
  `on_attack` callbacks observe accepted AttackRequests on the same tick.
- EXE artifact unchanged: `2026-12-31T07-40-12.041170Z`.

## Project `game_authoring_playable_character_v1`

Hierarchy (saved/reopened, shown in Explorer screenshots):
- authored actor `player_character` (Player Character ON): 6 primitive
  `ActorPart`s (`torso` size_x 0.52, color_r 0.22), `ActorObject`, inventory,
  `anim_script` (server animation script), `character_tool_model` (`Model`)
  with `character_tool` (`Tool`, value `primitive_pulse`) and sibling
  `tool_script_server` / `tool_script_client` (`Script`s).
- `anim_script` edited through the real Open Script button and code editor
  (`buffer.replace`/`buffer.save`) claims the player rig (`playable_character.anim.claim`,
  6 limbs) and submits 35-degree arm/22-degree leg swing poses.
- Tool server script (`on_attack`) logs `primitive_tool.use`: full-health
  attack applies 40 wound, next attack heals 25; client script draws the
  `Primitive Pulse Tool - READY` HUD on both clients.

## Single-client operator proof

Run `20270101_003028` generation 1780: report
`docs/evidence/playable-character/20270101_003028-operator.json` — status
**complete, 38/38 steps evidenced** (55 screenshots).
- UI: Part Actor spawn/edit/reject/toggle Player Character, Explorer selections
  of `anim_script`/`tool_script_server` inspector, Save/Reopen, tracked Play
  Test button.
- Runtime: `client.player.primitive.bind` built=True parts=6;
  `playable_character.anim.claim` node_count=6 nodes
  `torso,head,leftArm,rightArm,leftLeg,rightLeg`; 98
  `playable_character.anim.pose` events; `primitive_tool.client_ui` 21 and
  `gui.rendered` 3 HUD widgets; two `primitive_tool.use` events:
  wound 100→60 (amount 40), heal 60→85 (amount 25), sequence 1→2,
  tool `primitive_pulse`; movement 14.3096 m ticks 1793→1837; return.
- Screenshot `observe_character_pose-playtest_character.png` shows the boxy
  primitive torso/arms/legs and tool HUD; Explorer screenshot shows the
  Player ActorPart rows, `anim_script`, `character_tool_model`, `character_tool`
  and selected `tool_script_server` Script inspector.
- Clips: `20270101-003028-character-pose.mp4` (8 frames) and
  `20270101-003028-tool-use.mp4` (4 frames).

## Two-client operator proof

Run `20270101_004053` generation 1780:
`docs/evidence/playable-character/20270101_004053-two-client-operator.json` —
status **complete, 11/11 steps evidenced** (46 screenshots, synchronized
`visible_clients` pairs).
- `client-01` opened the project and clicked Play Test; `client-02` joined
  `127.0.0.1:1357`; both clients show the authored Primitive Pulse Tool HUD
  (`gui.rendered` widgets `primitive_tool_panel/title/subtitle` on both).
- Both clients bound the playable primitive rig: client-01 4 bind events and
  client-02 1 bind event, `authored_actor_id=player_character`, parts=6,
  built=True. Primitive pose presentation sampled on both clients: 3932
  (`client-01`) and 3268 (`client-02`) `anim.primitive.pose.applied` events.
- Authoritative tool events in the host journal: player 1 wound 100→60 and
  heal 60→85; player 2 wound 100→60 and heal 60→85 (4 `primitive_tool.use`
  events, sequences 1–4). Screenshots show client-01 HP 60/100 and client-02
  HP 85/100 with the same authored tool HUD; both clients show the shared world.
- Clips: `20270101-004053-move-client-a.mp4` and
  `20270101-004053-move-client-b.mp4` (6 frames each, separate clients).

## Crash and collision investigation

- `issue-55883d1dde58` crash report stack is `std::string::assign` /
  `_M_replace` from server-policy thread frames ~0.65 s after
  `network.server.timeout.stale` for player 2. Source audit traces stale
  handling to `MimitaNet::handleClientTimeout` (`server-packet-chat.cpp`);
  a replay on gen 1779 (run `20270101_002626`, host Play Test + client-02
  joined on 1357 then client-02 process killed) kept the host alive through
  the 18 s observation window with no crash, so the fault remains
  timing-dependent and open. Minidump retained at
  `logs/2026-12-31/20261231_221110/crashes/crash-2026-12-31_17-13-50-25908.dmp`.
- Collision audit: `buildPrimitiveRig` still ignores authored `collision=false`
  (always builds box colliders and physical parts); server primitive part
  sampling/hitboxes iterate all parts; primitive Play Test NPCs showed x/y
  drift during limb rotation despite locked move input. Playable-character
  binding reuses the local `Player` primitive rig and remote replicas;
  server-authoritative per-part collision parity is not yet claimed.
- Observed residual cosmetic: `buildPrimitiveRig` replaces body geometry but
  an avatar hair cosmetic can remain visible on the local primitive character;
  clearing cosmetics on primitive bind is a follow-up.

## Limits

Human visual acceptance is unclaimed (sampled screenshots/clips only).
`avatar.cache.pending-or-failed` log spam/rotation, `collision=false`,
greater than 6 parts, shared Ragdoll fallback (`issue-c3e55bcb26e8`) and
intermittent second-client startup under host contention remain open.
Luau GUI screen migration and integrated TDM acceptance were not completed in
this pass; next steps are recorded in `docs/handoffs/2026-12-31-ai-game-operation-plan.md`.
