# Game authoring — playable primitive-part character, Explorer scripts, authored Tool and two-client proof

## Task

Make the actual playable player character use the editable primitive-part actor
system (`issue-e449b56a4e8b`) with inspectable Parts and Scripts in Explorer,
editable Luau animation, an authored Tool used on both clients, bounded
operator/screenshots/clips, crash/collision investigation, and continuation
towards Luau GUI and integrated TDM acceptance.

## Changes

- `src/gamemode/map-config.h`, `src/gamemode/map-config.cpp`: persisted
  `AuthoredActor.player_character` boolean.
- `src/entities/actor-part-transforms.h/.cpp`: shared
  `findPlayerCharacterActor` owner.
- `src/mapeditor/map-editor.cpp`: `actor_field player_character` toggle with
  duplicate-player guard and tracked Player Character inspector button.
- `src/network/server-npcs.cpp`: skip spawning a playable primitive actor as an
  NPC duplicate.
- `src/engine/engine-tick-render.cpp`: local player binds to the authored
  primitive rig and emits `client.player.primitive.bind`.
- `src/network/multiplayer-tick.cpp`: remote ENTITY_PLAYER replicas bind to the
  same authored primitive character and emit `client.player.primitive.bind`.
- `src/editor/creative-authoring.cpp`: expose `player_character` in authored
  actor JSON inspection.
- `src/game/server-runtime-module.cpp`: reset `shotsThisTick` /
  `attackPktsThisTick` at end of publish so Luau `on_attack` callbacks observe
  accepted attacks in the same tick.
- `devscripts/dev_loop/evidence_packet.py`: map
  `mapeditor_actor_player_character_toggle` owner events and treat
  `avatar.command.dispatch`/`weapon.attack.command` as delivered events for
  `agent.shoot`.
- `devscripts/operator-plans/playable_primitive_character_v1.json` (38 steps)
  and `playable_primitive_character_two_client_v1.json` (11 steps): authoring,
  Explorer/script edit, Tool setup, save/reopen, Play Test, tool use and
  two-client synchronized screenshots/frames.
- `docs/evidence/playable-character/20270101-playable-primitive-character-proof.md`
  and evidence JSON/clips; spec decision log in
  `docs/specs/entity-editor/entity-editor.md`.

## Changed paths

| Path | Role |
| --- | --- |
| `src/gamemode/map-config.h`, `src/gamemode/map-config.cpp` | persist player_character actor flag |
| `src/entities/actor-part-transforms.h`, `src/entities/actor-part-transforms.cpp` | find playable primitive actor |
| `src/mapeditor/map-editor.cpp` | Player Character toggle |
| `src/network/server-npcs.cpp` | skip playable actor as NPC |
| `src/engine/engine-tick-render.cpp` | local player primitive rig bind |
| `src/network/multiplayer-tick.cpp` | remote player primitive rig bind |
| `src/editor/creative-authoring.cpp` | inspect flag |
| `src/game/server-runtime-module.cpp` | preserve attack counters for Luau on_attack |
| `devscripts/dev_loop/evidence_packet.py` | owner/delivery mappings |
| `devscripts/operator-plans/playable_primitive_character_v1.json` | 38-step operator plan |
| `devscripts/operator-plans/playable_primitive_character_two_client_v1.json` | 11-step two-client plan |

## Evidence

- Build: generation 1779 (`5c9f999b...d81db754f`, request
  `build-request-b152dd6905fe`) added playable binding; generation 1780
  (`8952fac9...7bcf250`, request `build-request-45618852bd24`) fixed Luau
  `on_attack` counter lifetime. EXE artifact `2026-12-31T07-40-12.041170Z`.
- Single-client run `20270101_003028` gen 1780: **38/38 steps evidenced**;
  `client.player.primitive.bind` built True parts 6; 98 animation pose events;
  tool wound 100→60 and heal 60→85 (`primitive_tool.use` sequences 1–2);
  55 screenshots; clips `20270101-003028-character-pose.mp4` and
  `20270101-003028-tool-use.mp4`.
- Two-client run `20270101_004053` gen 1780: **11/11 evidenced**; both clients
  bound `player_character` 6 parts; both rendered Tool HUD; authoritative tool
  uses for player 1 (100→60→85) and player 2 (100→60→85); 3932/3268 primitive
  pose presentation events; synchronized screenshot pairs and clips
  `20270101-004053-move-client-a/b.mp4`.
- Investigated crash `issue-55883d1dde58` (stack/source audit + replay
  `20270101_002626` on gen 1779 did not reproduce in 18s; timing-dependent,
  open) and collision gaps (primitive rig ignores `collision=false`, server
  part sampling uses all parts, Play Test NPC x/y drift; open on e449).

# Decision record

- Problem and observed evidence: the player avatar was still a GLB/cosmetics
  character, so the authored primitive actor was only an NPC. Explorer had
  Parts/Scripts but no way to make that hierarchy the playable character; the
  authored Tool's `on_attack` callback never fired because server counters were
  reset before the Luau phase, and the first proof showed dry-fire/no weapon
  until a weapon was equipped.
- Rejected alternatives: a second player/actor implementation was rejected because duplicating Player/NPC rig and network owners splits authority; synthetic-only animation or client-only tool effects were rejected because client-only evidence cannot prove authoritative gameplay on both clients.
- Chosen option: reuse the existing `AuthoredActor`/`ActorParts` primitive rig
  and bind it to local and remote `Player` instances through the existing
  client snapshot/render owners, and move the counter reset to publish end.
- Why this option: it preserves one rig/network/tool owner and proves the full
  author-edit-run-tool loop through the existing operator and dev-loop.
- Falsifiable check: both clients bind the authored primitive player with 6
  parts, Explorer shows its Parts/Scripts, edited animation poses reach both
  clients, and an equipped weapon attack triggers `primitive_tool.use` wound
  and heal events for both players with HUD/health screenshots. All observed;
  collision/cosmetic/crash limits remain explicitly open.

# Remaining

Luau GUI screen migration and integrated TDM acceptance remain; crash
(`issue-55883d1dde58`), collision=false/NPC drift, residual primitive avatar
cosmetics, second-client startup flakiness and log spam are recorded as
follow-ups/handoff.
