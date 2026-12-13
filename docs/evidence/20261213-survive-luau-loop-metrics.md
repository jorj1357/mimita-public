## measurement identity

- run: `20261213_011859`
- game generation: `1202` (dll `2e14ef54af34`)
- mode/map/profile: `Survive the Disasters - core loop` / `funworld3` / `survive-core`
- run dir: `C:\mimita-v9\logs\2026-12-13\20261213_011859`
- journals:
  - `C:\mimita-v9\logs\2026-12-13\20261213_011859\client-01\events.jsonl`
  - `C:\mimita-v9\logs\2026-12-13\20261213_011859\dev-loop\events.jsonl`
  - `C:\mimita-v9\logs\2026-12-13\20261213_011859\server-01\events.jsonl`

## event counts

| event | rows |
|---|---:|
| `luau.round.phase` | 34 |
| `luau.round.phase.dispatch` | 32 |
| `server.damage.applied` | 10 |
| `kill.reward` | 8 |
| `survive.round.end` | 8 |
| `server.npc.admitted` | 6 |
| `disaster.cleanup.done` | 4 |
| `survive.points.awarded` | 4 |
| `luau.actor.spawn` | 3 |
| `code_editor.live_reload.applied` | 2 |
| `luau.actor.remove` | 2 |
| `luau.script.reloaded` | 1 |

## numeric fields

| event | field | unit | n | min | mean | p50 | p95 | max | sum |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| `code_editor.live_reload.applied` | `reload_latency_ms` | ms | 2 | 6.000 | 9.000 | 9.000 | 11.700 | 12.000 | 18.000 |
| `code_editor.live_reload.applied` | `script_count` | - | 2 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 2.000 |
| `code_editor.live_reload.applied` | `tick` | - | 2 | 2021.000 | 9665.500 | 9665.500 | 16545.550 | 17310.000 | 19331.000 |
| `disaster.cleanup.done` | `ms` | - | 4 | 0.029 | 0.380 | 0.338 | 0.787 | 0.815 | 1.520 |
| `disaster.cleanup.done` | `orphans` | - | 4 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| `disaster.cleanup.done` | `removed` | - | 4 | 1.000 | 15.500 | 15.500 | 30.000 | 30.000 | 62.000 |
| `disaster.cleanup.done` | `removed_bodies` | - | 4 | 0.000 | 15.000 | 15.000 | 30.000 | 30.000 | 60.000 |
| `disaster.cleanup.done` | `removed_npcs` | - | 4 | 0.000 | 0.500 | 0.500 | 1.000 | 1.000 | 2.000 |
| `kill.reward` | `killer` | - | 8 | 101.000 | 50076.250 | 101.000 | 200001.650 | 200002.000 | 400610.000 |
| `kill.reward` | `reward_gold` | - | 8 | 0.000 | 6.250 | 0.000 | 32.500 | 50.000 | 50.000 |
| `kill.reward` | `reward_xp` | - | 8 | 10.000 | 21.250 | 10.000 | 68.500 | 100.000 | 170.000 |
| `kill.reward` | `total_damage` | - | 8 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| `kill.reward` | `victim` | - | 8 | 1.000 | 125027.875 | 200000.500 | 200006.950 | 200008.000 | 1000223.000 |
| `luau.actor.remove` | `actor` | - | 2 | 101.000 | 102.500 | 102.500 | 103.850 | 104.000 | 205.000 |
| `luau.actor.spawn` | `actor` | - | 3 | 101.000 | 102.333 | 102.000 | 103.800 | 104.000 | 307.000 |
| `luau.actor.spawn` | `hp` | - | 3 | 6666.000 | 6666.000 | 6666.000 | 6666.000 | 6666.000 | 19998.000 |
| `luau.actor.spawn` | `max_hp` | - | 3 | 6666.000 | 6666.000 | 6666.000 | 6666.000 | 6666.000 | 19998.000 |
| `luau.actor.spawn` | `since_reload_ms` | ms | 2 | 183422.000 | 184273.500 | 184273.500 | 185039.850 | 185125.000 | 368547.000 |
| `luau.actor.spawn` | `team` | - | 3 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 3.000 |
| `luau.actor.spawn` | `x` | - | 3 | 121.000 | 121.000 | 121.000 | 121.000 | 121.000 | 363.000 |
| `luau.actor.spawn` | `y` | - | 3 | 90.980 | 90.980 | 90.980 | 90.980 | 90.980 | 272.940 |
| `luau.actor.spawn` | `z` | - | 3 | 325.000 | 325.000 | 325.000 | 325.000 | 325.000 | 975.000 |
| `luau.round.phase` | `duration_ticks` | - | 34 | 2700.000 | 2700.000 | 2700.000 | 2700.000 | 2700.000 | 91800.000 |
| `luau.round.phase` | `round` | - | 34 | 89.000 | 93.000 | 93.000 | 97.000 | 97.000 | 3162.000 |
| `luau.round.phase` | `scripts` | - | 34 | 0.000 | 0.941 | 1.000 | 1.000 | 1.000 | 32.000 |
| `luau.round.phase` | `seed` | - | 34 | 401234510.000 | 1929727972.706 | 1110818900.000 | 4153896249.000 | 4153896249.000 | 65610751072.000 |
| `luau.round.phase` | `tick` | - | 34 | 1199.000 | 16874.000 | 16380.000 | 30948.000 | 31557.000 | 573716.000 |
| `luau.round.phase.dispatch` | `callbacks` | - | 32 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 32.000 |
| `luau.round.phase.dispatch` | `duration_ticks` | - | 32 | 2700.000 | 2700.000 | 2700.000 | 2700.000 | 2700.000 | 86400.000 |
| `luau.round.phase.dispatch` | `round` | - | 32 | 89.000 | 93.250 | 93.000 | 97.000 | 97.000 | 2984.000 |
| `luau.round.phase.dispatch` | `tick` | - | 32 | 4122.000 | 17846.719 | 17843.000 | 31008.000 | 31557.000 | 571095.000 |
| `luau.script.reloaded` | `api_version` | - | 1 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 |
| `luau.script.reloaded` | `reload_latency_ms` | ms | 1 | 12.000 | 12.000 | 12.000 | 12.000 | 12.000 | 12.000 |
| `luau.script.reloaded` | `tick` | - | 1 | 17310.000 | 17310.000 | 17310.000 | 17310.000 | 17310.000 | 17310.000 |
| `server.damage.applied` | `attacker_id` | - | 10 | 102.000 | 160025.600 | 200007.000 | 200007.000 | 200007.000 | 1600256.000 |
| `server.damage.applied` | `attacker_team` | - | 10 | 0.000 | 0.200 | 0.000 | 1.000 | 1.000 | 2.000 |
| `server.damage.applied` | `damage_applied` | - | 10 | 1.000 | 246.300 | 1.000 | 1286.500 | 2236.000 | 2463.000 |
| `server.damage.applied` | `damage_requested` | - | 10 | 1.000 | 246.300 | 1.000 | 1286.500 | 2236.000 | 2463.000 |
| `server.damage.applied` | `gore_mode` | - | 10 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 10.000 |
| `server.damage.applied` | `health_after` | - | 10 | 0.000 | 4308.900 | 5992.500 | 6548.550 | 6549.000 | 43089.000 |
| `server.damage.applied` | `health_before` | - | 10 | 6.000 | 4329.600 | 5993.500 | 6549.550 | 6550.000 | 43296.000 |
| `server.damage.applied` | `layer_after` | - | 10 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| `server.damage.applied` | `part_gore_damage` | - | 10 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| `server.damage.applied` | `part_health_after` | - | 10 | 100.000 | 100.000 | 100.000 | 100.000 | 100.000 | 1000.000 |
| `server.damage.applied` | `part_health_before` | - | 10 | 100.000 | 100.000 | 100.000 | 100.000 | 100.000 | 1000.000 |
| `server.damage.applied` | `request_id` | - | 2 | 9.000 | 10.500 | 10.500 | 11.850 | 12.000 | 21.000 |
| `server.damage.applied` | `spawn_generation` | - | 2 | 21.000 | 21.000 | 21.000 | 21.000 | 21.000 | 42.000 |
| `server.damage.applied` | `target_actor_id` | - | 10 | 1.000 | 20071.200 | 101.000 | 110047.100 | 200003.000 | 200712.000 |
| `server.damage.applied` | `target_team` | - | 10 | 0.000 | 0.700 | 1.000 | 1.000 | 1.000 | 7.000 |
| `server.npc.admitted` | `actor_id` | - | 6 | 100.000 | 102.500 | 102.500 | 104.750 | 105.000 | 615.000 |
| `server.npc.admitted` | `health` | - | 6 | 6666.000 | 6666.000 | 6666.000 | 6666.000 | 6666.000 | 39996.000 |
| `server.npc.admitted` | `team` | - | 6 | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 6.000 |
| `survive.points.awarded` | `amount` | - | 4 | 100.000 | 100.000 | 100.000 | 100.000 | 100.000 | 400.000 |
| `survive.points.awarded` | `round` | - | 4 | 90.000 | 93.750 | 94.500 | 95.850 | 96.000 | 375.000 |
| `survive.points.awarded` | `total` | - | 4 | 3200.000 | 3350.000 | 3350.000 | 3485.000 | 3500.000 | 13400.000 |
| `survive.round.end` | `bot_survivors` | - | 8 | 4.000 | 7.750 | 9.000 | 9.000 | 9.000 | 62.000 |
| `survive.round.end` | `duration_ticks` | - | 8 | 2700.000 | 2700.000 | 2700.000 | 2700.000 | 2700.000 | 21600.000 |
| `survive.round.end` | `human_survivors` | - | 8 | 0.000 | 0.500 | 0.500 | 1.000 | 1.000 | 4.000 |
| `survive.round.end` | `number` | - | 8 | 89.000 | 92.500 | 92.500 | 95.650 | 96.000 | 740.000 |
| `survive.round.end` | `survivors` | - | 8 | 4.000 | 8.250 | 9.000 | 10.000 | 10.000 | 66.000 |

