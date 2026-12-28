# Master header inventory baseline - generation 1664

- Attempt: `game-dll-20261227T192825692617Z-737298`
- Revision: `eacd9c21c27ccafa9af42ce8a933f7b71f7d49dee7bca9ea9d4928916cf95ccf`
- Canonical graph: 716 sources, 736 headers, 0 stale, 1 missing generated depfile, 0 duplicate rows.
- Affected TUs: canonical attempt depfile dependents. Direct src/hdr: lexical direct includes from `src`.
- Edits: Git appearances since 2026-06-01. Cost proxy: sum of median observed compile seconds per affected TU; not wall time.
- Complete-type necessity and removability were reviewed for all headers >=50 TUs in the master plan; lower-fanout rows are recorded as candidates until a concrete edge is proven.

| Header | Affected | Direct src | Direct hdr | Project inc | Direct project includes | Edits | Cost proxy s | Class | Stopping condition | Confidence |
|---|---:|---:|---:|---:|---|---:|---:|---|---|---|
| `src/pch.h` | 698 | 1 | 0 | 0 |  | 3 | 4442.0 | Forced PCH | Third-party/system only; never add project headers. | high |
| `src/debug/debug-log.h` | 248 | 250 | 1 | 0 |  | 7 | 2335.7 | Genuine shared contract | Thin Debug facade with real callers. | high |
| `src/debug/structured-log.h` | 245 | 256 | 2 | 0 |  | 21 | 2803.8 | Genuine logger contract / cold ABI | Real logger users and resident ABI; stop count work. | high |
| `src/entities/player.h` | 222 | 148 | 4 | 0 |  | 140 | 3115.0 | Architectural decision required | Real Player API consumers; stop unless Player interface/state grouping is specified. | high |
| `src/physics/collision-primitives.h` | 198 | 68 | 21 | 0 |  | 2 | 2986.5 | Genuine shared contract | Tiny glm POD owned by value across collision/mesh/world; stop. | high |
| `src/combat/weapon-definition.h` | 161 | 25 | 11 | 0 |  | 1 | 2274.6 | Further safe split available | Isolate reference-only consumers; remaining real definition users stop. | high |
| `src/vip/vip-appearance.h` | 157 | 5 | 8 | 0 |  | 3 | 2233.4 | Genuine shared contract | By-value VIP state; rare edits; stop. | high |
| `src/map/map-mesh-types.h` | 148 | 27 | 9 | 0 |  | 1 | 2253.9 | Genuine shared contract | By-value Mesh/Vertex owners; splitting moves the floor; stop. | high |
| `src/input/input-frame.h` | 147 | 12 | 4 | 0 |  | 11 | 1985.0 | Safe cleanup then genuine users | Remove npc.h transmission; remaining input users are real. | high |
| `src/network/schema/packet-common.h` | 141 | 15 | 15 | 0 |  | 4 | 2170.6 | Genuine wire contract | Included by packet schemas. | high |
| `src/network/schema/packet-header.h` | 140 | 12 | 13 | 0 |  | 5 | 2176.5 | Genuine wire contract | Embedded by every wire packet. | high |
| `src/network/game-transport.h` | 139 | 1 | 6 | 0 |  | 1 | 2087.8 | Safe cleanup then genuine users | Isolate unique_ptr ownership; stop at real implementers/callers. | medium |
| `src/network/net_common.h` | 137 | 19 | 3 | 0 |  | 6 | 2157.2 | Genuine shared contract | Real Winsock/socket users. | high |
| `src/network/schema/packet-combat.h` | 136 | 13 | 6 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 4 | 2142.9 | Genuine wire contract | Packet/result schema. | high |
| `src/debug/debug-visuals.h` | 134 | 70 | 1 | 0 |  | 34 | 1892.1 | Safe cleanup then genuine users | Remove npc.h transmission; remaining visualization users are real. | high |
| `src/gui/ui-system.h` | 134 | 91 | 10 | 0 |  | 25 | 1096.2 | Genuine owner interface | Direct UI consumers. | medium |
| `src/ragdoll/ragdoll-replication.h` | 134 | 1 | 3 | 0 |  | 4 | 2153.9 | Genuine shared contract | Tiny replicated value. | high |
| `src/devtools/terminal.h` | 133 | 134 | 0 | 0 |  | 20 | 1387.8 | Genuine owner interface | Direct command registration users. | medium |
| `src/game/game-state.h` | 128 | 23 | 3 | 0 |  | 1 | 1752.2 | Genuine shared contract | Tiny global state enum. | high |
| `src/camera.h` | 126 | 116 | 3 | 0 |  | 20 | 1599.1 | Genuine owner interface | Real camera consumers. | medium |
| `src/physics/spring-state.h` | 125 | 0 | 2 | 0 |  | 1 | 1972.5 | Genuine shared contract | 24-byte glm-only shared value. | high |
| `src/host/abi/effects-capability.h` | 122 | 2 | 1 | 0 |  | 1 | 1116.6 | Genuine cold ABI | Frozen resident/game ABI. | high |
| `src/host/abi/game-host-abi.h` | 122 | 16 | 37 | 1 | host/abi/effects-capability.h | 12 | 1116.6 | Genuine cold ABI | Frozen resident/game ABI. | high |
| `src/network/schema/packet-snapshot.h` | 120 | 6 | 5 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 1 | 1930.8 | Genuine wire contract | Snapshot schema. | high |
| `src/combat/area-effect.h` | 119 | 3 | 3 | 0 |  | 2 | 1875.5 | Genuine shared contract | By-value hazard state. | medium |
| `src/network/schema/packet-player.h` | 119 | 5 | 4 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 2 | 1930.8 | Genuine wire contract | Player packet schema. | high |
| `src/world/world.h` | 119 | 120 | 4 | 0 |  | 16 | 1936.8 | Genuine owner interface | 119 direct sources; no heavy transitive includes. | high |
| `src/entities/avatar-rig.h` | 117 | 7 | 4 | 0 |  | 2 | 1767.7 | Further safe split available | Split AvatarMovementCap; then stop at real rig/cap users. | medium |
| `src/physics/chunk-size.h` | 117 | 2 | 1 | 0 |  | 1 | 1853.7 | Removable dependency | Unused include from physics/config.h; two real users. | high |
| `src/physics/config.h` | 117 | 103 | 1 | 1 | physics/chunk-size.h | 21 | 1853.7 | Further safe split candidate | Audit/split tuning only if measured union decreases. | medium |
| `src/input/input-state.h` | 109 | 10 | 3 | 0 |  | 11 | 1713.2 | Genuine shared contract | By-value simulation/replay input state. | medium |
| `src/physics/movement/physics-collision.h` | 100 | 52 | 2 | 0 |  | 29 | 1658.3 | Genuine owner interface | Shared collision entry points. | medium |
| `src/npc/npc-utility.h` | 98 | 3 | 2 | 0 |  | 11 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/physics/collision-mesh-types.h` | 98 | 2 | 6 | 2 | physics/collision-owner-kind.h, physics/collision-primitives.h | 1 | 1602.2 | Genuine shared contract | By-value movement/collision vocabulary. | high |
| `src/physics/collision-owner-kind.h` | 98 | 1 | 3 | 0 |  | 1 | 1602.2 | Genuine shared contract | By-value movement/collision vocabulary. | high |
| `src/physics/movement/actor-final-pose-state.h` | 98 | 5 | 2 | 0 |  | 1 | 1585.8 | Genuine shared contract | By-value movement state/contact vocabulary. | medium |
| `src/physics/movement/movement-lifecycle.h` | 98 | 0 | 3 | 0 |  | 1 | 1609.0 | Genuine shared contract | By-value movement state/contact vocabulary. | medium |
| `src/npc/npc-behavior.h` | 97 | 10 | 1 | 1 | npc/npc-technique-tuning.h | 17 | 1575.1 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-goal.h` | 97 | 0 | 3 | 0 |  | 2 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-surface.h` | 97 | 2 | 2 | 0 |  | 1 | 1561.1 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-technique-tuning.h` | 97 | 1 | 1 | 0 |  | 2 | 1575.1 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/physics/movement/movement-contact-types.h` | 97 | 0 | 2 | 1 | physics/movement/movement-lifecycle.h | 1 | 1590.8 | Genuine shared contract | By-value movement state/contact vocabulary. | medium |
| `src/actor/actor-intent.h` | 96 | 2 | 1 | 0 |  | 1 | 1542.3 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/npc/npc-movement-context.h` | 96 | 2 | 1 | 2 | npc/npc-goal.h, npc/npc-utility.h | 2 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-brain.h` | 95 | 1 | 1 | 1 | actor/actor-intent.h | 1 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-navigator.h` | 95 | 2 | 2 | 2 | npc/npc-goal.h, npc/npc-surface.h | 13 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-perception.h` | 95 | 1 | 1 | 0 |  | 3 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-state-machine.h` | 95 | 4 | 1 | 0 |  | 7 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-traversal.h` | 95 | 1 | 1 | 1 | npc/npc-navigator.h | 3 | 1542.3 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc.h` | 95 | 97 | 1 | 14 | combat/area-effect.h, debug/debug-visuals.h, entities/player.h, input/input-frame.h, input/input-state.h, npc/npc-behavior.h, npc/npc-brain.h, npc/npc-movement-context.h ... | 71 | 1542.3 | Architectural decision required | NPC composition split required; not include work. | high |
| `src/terminal/terminal-state.h` | 95 | 97 | 0 | 1 | game/game-state.h | 9 | 1267.7 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/combat/weapon-swordsword.h` | 94 | 2 | 2 | 0 |  | 2 | 1500.7 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/gamemode/map-config.h` | 93 | 49 | 10 | 0 |  | 37 | 1512.6 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/entities/actor-body.h` | 92 | 18 | 2 | 0 |  | 2 | 1517.3 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/physics/movement/movement-types.h` | 92 | 0 | 5 | 2 | physics/movement/movement-contact-types.h, physics/movement/movement-lifecycle.h | 24 | 1528.3 | Further safe split available | Split movement observation; remaining state/command users stop. | high |
| `src/network/schema/packet-physical.h` | 91 | 5 | 3 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 2 | 1466.2 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/combat/weapon-quick-hit.h` | 90 | 1 | 2 | 1 | physics/collision-primitives.h | 4 | 1565.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/combat/weapon-spyknife.h` | 90 | 1 | 2 | 1 | physics/collision-primitives.h | 11 | 1569.7 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/connection-state.h` | 90 | 0 | 2 | 0 |  | 2 | 1441.0 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/projectile-terminal-dedupe.h` | 90 | 1 | 1 | 0 |  | 1 | 1441.0 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/local-gameplay-readiness.h` | 89 | 0 | 1 | 0 |  | 2 | 1441.0 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/multiplayer-context.h` | 89 | 88 | 2 | 17 | combat/weapon-swordsword.h, entities/player.h, network/connection-state.h, network/game-transport.h, network/local-gameplay-readiness.h, network/net_common.h, network/projectile-terminal-dedupe.h, network/remote-entity-lifecycle.h ... | 122 | 1441.0 | Architectural decision required | Cold state/player map ownership requires spec. | medium |
| `src/network/remote-entity-lifecycle.h` | 89 | 3 | 1 | 0 |  | 1 | 1441.0 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/schema/packet-input.h` | 89 | 2 | 2 | 1 | network/schema/packet-header.h | 1 | 1441.0 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/combat/pellet-pattern.h` | 86 | 4 | 1 | 0 |  | 3 | 1426.5 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/replay/replay-scene.h` | 86 | 3 | 5 | 0 |  | 17 | 990.2 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/combat/weapon-execution.h` | 83 | 18 | 1 | 3 | combat/pellet-pattern.h, combat/weapon-definition.h, entities/actor-body.h | 10 | 1399.1 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/simulation-constants.h` | 80 | 6 | 2 | 0 |  | 1 | 1378.1 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/physics/movement/actor-collision-mesh.h` | 78 | 8 | 2 | 1 | physics/collision-primitives.h | 4 | 1303.8 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/physics/movement/movement-config-types.h` | 76 | 3 | 6 | 0 |  | 1 | 1265.5 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/schema/packet-chat.h` | 75 | 5 | 2 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 1 | 1310.0 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/network/ice/ice-agent.h` | 74 | 6 | 2 | 2 | network/ice/ice-config.h, network/ice/ice-types.h | 5 | 1292.5 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/ice/ice-config.h` | 74 | 5 | 1 | 0 |  | 6 | 1292.5 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/ice/ice-types.h` | 74 | 0 | 1 | 0 |  | 1 | 1292.5 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/combat/attack-timeline.h` | 73 | 1 | 1 | 0 |  | 1 | 1277.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/movement-validation-types.h` | 73 | 7 | 2 | 1 | physics/movement/movement-lifecycle.h | 1 | 1296.2 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/schema/packet-avatar.h` | 73 | 2 | 2 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 1 | 1289.2 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/game/resident-state-module.h` | 72 | 72 | 0 | 1 | game/game-state.h | 2 | 1159.0 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/actor-lifecycle.h` | 72 | 5 | 1 | 0 |  | 1 | 1277.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/disagreement-rate-limit.h` | 72 | 0 | 1 | 0 |  | 1 | 1277.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/server.h` | 72 | 61 | 8 | 21 | combat/attack-timeline.h, combat/weapon-execution.h, combat/weapon-quick-hit.h, combat/weapon-spyknife.h, entities/actor-body.h, entities/avatar-rig.h, network/actor-lifecycle.h, network/disagreement-rate-limit.h ... | 153 | 1277.9 | Architectural decision required | High-edit owner aggregate; architecture required. | medium |
| `src/replay/replay.h` | 70 | 65 | 1 | 2 | input/input-frame.h, replay/replay-scene.h | 26 | 805.1 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/network/schema/packet-gamemode.h` | 69 | 13 | 4 | 5 | network/schema/packet-combat.h, network/schema/packet-common.h, network/schema/packet-header.h, network/schema/packet-player.h, network/schema/packet-snapshot.h | 7 | 1235.2 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/combat/weapon-runtime-types.h` | 68 | 16 | 8 | 0 |  | 1 | 1125.4 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/host/abi/render-types.h` | 68 | 0 | 3 | 0 |  | 3 | 692.8 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/render/render-types.h` | 68 | 0 | 2 | 1 | host/abi/render-types.h | 3 | 692.8 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/combat/weapon-registry.h` | 67 | 69 | 0 | 1 | combat/weapon-definition.h | 4 | 1068.3 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/config.h` | 65 | 67 | 0 | 0 |  | 53 | 875.3 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/gui/gui-layout.h` | 65 | 52 | 2 | 0 |  | 17 | 457.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/audio/audio.h` | 64 | 64 | 1 | 0 |  | 17 | 873.8 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/impact/boolean-mesh.h` | 62 | 3 | 4 | 0 |  | 6 | 1124.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/effects/effect-part.h` | 61 | 62 | 0 | 0 |  | 58 | 877.9 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/gamemode/gamemode.h` | 60 | 34 | 3 | 0 |  | 58 | 1094.0 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/video/video-mode.h` | 60 | 0 | 2 | 0 |  | 1 | 782.6 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/renderer/renderer.h` | 59 | 41 | 1 | 1 | video/video-mode.h | 10 | 763.7 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/physics/movement/collision-aabb-tree.h` | 57 | 6 | 1 | 1 | physics/collision-primitives.h | 3 | 979.8 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/entities/player-geometry.h` | 56 | 57 | 1 | 3 | map/map-mesh-types.h, physics/collision-primitives.h, physics/physics-body-types.h | 1 | 929.4 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/physics/physics-body-types.h` | 56 | 2 | 2 | 2 | physics/collision-primitives.h, physics/spring-state.h | 2 | 929.4 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/gui/gui-coord.h` | 55 | 46 | 1 | 1 | gui/ui-system.h | 2 | 274.7 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/impact/destructible-geometry.h` | 54 | 5 | 2 | 3 | impact/boolean-mesh.h, map/map-mesh-types.h, physics/collision-primitives.h | 14 | 1008.5 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/world/world-collision.h` | 54 | 55 | 1 | 4 | physics/collision-mesh-types.h, physics/collision-primitives.h, physics/movement/collision-aabb-tree.h, world/world.h | 1 | 922.6 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/render/render-command.h` | 52 | 52 | 0 | 1 | render/render-types.h | 5 | 482.7 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/physics/physical-entity.h` | 51 | 51 | 1 | 5 | impact/destructible-geometry.h, physics/collision-mesh-types.h, physics/collision-primitives.h, physics/movement/actor-collision-mesh.h, physics/movement/physics-collision.h | 34 | 976.2 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/config/player-settings.h` | 50 | 51 | 0 | 0 |  | 12 | 628.4 | Review candidate | No safe removable edge identified; measure before split. | medium |
| `src/render/shader-program.h` | 48 | 5 | 4 | 1 | render/render-types.h | 1 | 570.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/effects/hit-effects.h` | 46 | 47 | 1 | 1 | combat/weapon-definition.h | 34 | 550.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/module-abi.h` | 46 | 2 | 12 | 0 |  | 11 | 629.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map_common.h` | 45 | 14 | 4 | 0 |  | 12 | 647.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/perf/perf-spike.h` | 45 | 46 | 0 | 0 |  | 7 | 543.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/perf/perf.h` | 44 | 46 | 1 | 0 |  | 15 | 605.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/mode-pack.h` | 42 | 0 | 5 | 0 |  | 3 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-cosmetic-types.h` | 41 | 1 | 1 | 0 |  | 1 | 496.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-autosave.h` | 40 | 2 | 1 | 0 |  | 2 | 483.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar.h` | 40 | 41 | 0 | 3 | avatar/avatar-autosave.h, avatar/avatar-cosmetic-types.h, entities/avatar-rig.h | 32 | 483.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/collision-config.h` | 40 | 20 | 1 | 0 |  | 13 | 571.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/objective-state.h` | 40 | 3 | 1 | 0 |  | 2 | 782.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-element-render.h` | 40 | 41 | 0 | 2 | gui/gui-layout.h, gui/ui-system.h | 3 | 260.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-text-input.h` | 40 | 12 | 3 | 0 |  | 7 | 538.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/procedural/procedural-world.h` | 40 | 9 | 1 | 0 |  | 5 | 787.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/disaster-package.h` | 39 | 2 | 1 | 1 | gamemode/mode-pack.h | 1 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/action-graph.h` | 38 | 2 | 1 | 1 | gamemode/mode-pack.h | 1 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/disaster-runtime.h` | 38 | 2 | 1 | 1 | gamemode/mode-pack.h | 2 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/payload-runtime.h` | 38 | 2 | 1 | 2 | gamemode/gamemode.h, gamemode/map-config.h | 7 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/actor-match.h` | 38 | 1 | 1 | 0 |  | 2 | 773.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/schema/packet-ids.h` | 38 | 40 | 1 | 0 |  | 1 | 650.8 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/npc/team-brain.h` | 38 | 1 | 1 | 0 |  | 9 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/disaster-primitives.h` | 37 | 1 | 1 | 2 | gamemode/disaster-package.h, network/server.h | 2 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/ui-tick-clock.h` | 37 | 3 | 2 | 0 |  | 1 | 638.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/input-router.h` | 37 | 37 | 0 | 0 |  | 4 | 513.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-gamemode.h` | 37 | 40 | 0 | 12 | combat/area-effect.h, game/objective-state.h, gamemode/action-graph.h, gamemode/disaster-primitives.h, gamemode/disaster-runtime.h, gamemode/gamemode.h, gamemode/payload-runtime.h, network/actor-match.h ... | 52 | 747.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-clip-types.h` | 36 | 0 | 2 | 0 |  | 1 | 603.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/world/texture-store.h` | 35 | 35 | 0 | 0 |  | 2 | 472.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/player-animation-types.h` | 34 | 3 | 2 | 1 | entities/animation-clip-types.h | 1 | 603.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/navigation-policy-api.h` | 34 | 2 | 1 | 1 | modules/api/module-abi.h | 1 | 629.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/network-policy-api.h` | 34 | 8 | 1 | 1 | modules/api/module-abi.h | 6 | 629.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/npc-behavior-api.h` | 34 | 3 | 1 | 1 | modules/api/module-abi.h | 4 | 629.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/npc-perception-api.h` | 34 | 2 | 1 | 1 | modules/api/module-abi.h | 1 | 629.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-export.h` | 34 | 36 | 1 | 1 | debug/debug-log.h | 21 | 398.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-types.h` | 34 | 5 | 3 | 0 |  | 24 | 480.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/hot-reload/module-host.h` | 33 | 37 | 0 | 5 | modules/api/module-abi.h, modules/api/navigation-policy-api.h, modules/api/network-policy-api.h, modules/api/npc-behavior-api.h, modules/api/npc-perception-api.h | 12 | 629.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/gl-resource-bridge-module.h` | 32 | 32 | 0 | 1 | host/abi/game-host-abi.h | 2 | 251.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/window-bridge-module.h` | 32 | 34 | 0 | 1 | host/abi/game-host-abi.h | 2 | 396.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-viewmodel.h` | 31 | 10 | 1 | 1 | map/map-mesh-types.h | 16 | 497.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/match-leaderboard.h` | 31 | 3 | 1 | 1 | vip/vip-appearance.h | 6 | 485.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/networking-config.h` | 30 | 29 | 1 | 0 |  | 26 | 443.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/collision-contact.h` | 30 | 2 | 2 | 0 |  | 1 | 442.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-collision-shared.h` | 30 | 29 | 1 | 8 | config/collision-config.h, entities/player.h, physics/collision-contact.h, physics/collision-mesh-types.h, physics/collision-primitives.h, physics/config.h, physics/movement/actor-collision-mesh.h, physics/movement/physics-collision.h | 40 | 442.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/path_utils.h` | 30 | 31 | 0 | 0 |  | 0 | 218.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-control-arbiter.h` | 30 | 1 | 1 | 0 |  | 2 | 480.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-profile.h` | 30 | 5 | 1 | 0 |  | 15 | 480.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/website/api-client.h` | 30 | 12 | 1 | 1 | vip/vip-appearance.h | 13 | 306.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/death-system.h` | 29 | 30 | 0 | 1 | replay/replay-scene.h | 14 | 423.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-godball.h` | 29 | 5 | 1 | 0 |  | 8 | 471.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-system-internal.h` | 29 | 18 | 1 | 1 | gui/ui-system.h | 7 | 199.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-system.h` | 29 | 30 | 0 | 3 | vehicles/vehicle-control-arbiter.h, vehicles/vehicle-profile.h, vehicles/vehicle-types.h | 17 | 480.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/player-avatar-animations.h` | 28 | 28 | 0 | 2 | entities/avatar-rig.h, entities/player-animation-types.h | 13 | 535.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/community-match-client.h` | 28 | 28 | 0 | 6 | gui/hud/match-leaderboard.h, network/schema/packet-combat.h, network/schema/packet-gamemode.h, network/schema/packet-player.h, network/schema/packet-snapshot.h, physics/movement/movement-config-types.h | 33 | 457.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-grenade-launcher.h` | 27 | 3 | 1 | 0 |  | 1 | 441.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/duel.h` | 27 | 29 | 0 | 0 |  | 15 | 380.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/json-comments.h` | 27 | 27 | 0 | 0 |  | 1 | 187.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/auth/auth-system.h` | 26 | 28 | 1 | 1 | website/api-client.h | 9 | 262.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-hafs.h` | 26 | 1 | 1 | 0 |  | 1 | 420.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-rocket-launcher.h` | 26 | 5 | 1 | 0 |  | 8 | 424.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-system.h` | 25 | 26 | 1 | 10 | combat/weapon-definition.h, combat/weapon-godball.h, combat/weapon-grenade-launcher.h, combat/weapon-hafs.h, combat/weapon-quick-hit.h, combat/weapon-rocket-launcher.h, combat/weapon-runtime-types.h, combat/weapon-spyknife.h ... | 31 | 411.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/chat-state.h` | 25 | 3 | 1 | 0 |  | 1 | 381.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/network-weapons.h` | 25 | 26 | 0 | 0 |  | 6 | 455.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/player-weapon-runtime.h` | 23 | 24 | 0 | 1 | combat/weapon-runtime-types.h | 1 | 416.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/chat-bubble.h` | 23 | 25 | 0 | 1 | gui/hud/chat-state.h | 4 | 358.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/input-commands.h` | 23 | 24 | 0 | 0 |  | 12 | 357.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-movement-policy.h` | 23 | 4 | 1 | 0 |  | 2 | 491.5 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/combat/attack-definition.h` | 22 | 1 | 1 | 0 |  | 1 | 367.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/job-bridge-module.h` | 22 | 22 | 0 | 1 | host/abi/game-host-abi.h | 1 | 267.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/notifications/notifications.h` | 22 | 22 | 0 | 2 | gui/hud/ui-tick-clock.h, gui/ui-system.h | 13 | 385.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/post-fx.h` | 22 | 23 | 0 | 1 | render/shader-program.h | 13 | 303.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/world-shader.h` | 22 | 22 | 0 | 1 | render/shader-program.h | 1 | 279.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-factory.h` | 22 | 24 | 0 | 1 | replay/replay.h | 4 | 268.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine.h` | 21 | 23 | 0 | 2 | camera.h, renderer/renderer.h | 1 | 322.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/map-editor.h` | 21 | 21 | 0 | 4 | combat/attack-definition.h, gamemode/map-config.h, gui/ui-system.h, gui/ui-text-input.h | 28 | 367.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-navigation-settings.h` | 21 | 4 | 1 | 0 |  | 3 | 472.7 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/physics/physical-body.h` | 21 | 1 | 1 | 0 |  | 7 | 358.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/world/world-render.h` | 21 | 22 | 0 | 2 | map/map-mesh-types.h, map/map_common.h | 1 | 370.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-types.h` | 20 | 0 | 4 | 0 |  | 1 | 259.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ragdoll/ragdoll-mode.h` | 20 | 20 | 0 | 4 | combat/weapon-definition.h, entities/player.h, physics/physical-body.h, ragdoll/ragdoll-replication.h | 30 | 349.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/video/frame-pacer.h` | 20 | 21 | 0 | 0 |  | 3 | 225.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/worldproject/world-project-sha256.h` | 20 | 20 | 0 | 0 |  | 2 | 234.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/player-weapon-collision-state.h` | 19 | 20 | 0 | 1 | physics/collision-primitives.h | 1 | 274.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-runtime.h` | 19 | 20 | 0 | 1 | combat/weapon-runtime-types.h | 4 | 322.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/match-roles.h` | 19 | 21 | 0 | 3 | npc/npc-movement-policy.h, npc/npc-navigation-settings.h, physics/movement/movement-config-types.h | 12 | 453.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map_loader.h` | 19 | 19 | 0 | 1 | map/map_common.h | 7 | 239.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ui/hitmarker.h` | 19 | 20 | 0 | 0 |  | 4 | 267.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/chat-window.h` | 18 | 18 | 0 | 3 | gui/hud/ui-tick-clock.h, gui/ui-system.h, gui/ui-text-input.h | 4 | 347.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/movement-step.h` | 18 | 18 | 0 | 2 | physics/movement/movement-config-types.h, physics/movement/movement-types.h | 10 | 229.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/lighting-config.h` | 18 | 19 | 0 | 0 |  | 3 | 240.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-capture.h` | 18 | 18 | 0 | 1 | replay/replay-scene.h | 1 | 180.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-audio.h` | 17 | 17 | 0 | 1 | combat/weapon-runtime-types.h | 8 | 218.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/camera-config.h` | 17 | 17 | 0 | 0 |  | 13 | 251.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-overlay.h` | 17 | 18 | 0 | 0 |  | 2 | 251.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-editor.h` | 17 | 18 | 0 | 0 |  | 12 | 181.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/impact/impact-event.h` | 17 | 1 | 2 | 0 |  | 6 | 331.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-difficulty-config.h` | 17 | 19 | 0 | 1 | physics/movement/movement-config-types.h | 16 | 283.1 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/rpg/rpg-profile-store.h` | 17 | 16 | 1 | 0 |  | 9 | 381.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/actor-preset-weapons.h` | 16 | 17 | 0 | 0 |  | 4 | 177.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-fire.h` | 16 | 16 | 0 | 2 | combat/weapon-definition.h, combat/weapon-runtime-types.h | 29 | 244.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/size-scaling-config.h` | 16 | 16 | 0 | 0 |  | 1 | 173.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/bomb-tag-config.h` | 16 | 2 | 1 | 0 |  | 1 | 291.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-loader-collision.h` | 16 | 17 | 0 | 2 | physics/collision-mesh-types.h, physics/collision-primitives.h | 10 | 322.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/community-server-config.h` | 16 | 17 | 0 | 0 |  | 6 | 310.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/ray-utils.h` | 16 | 17 | 0 | 0 |  | 2 | 327.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-melee-config.h` | 15 | 15 | 0 | 0 |  | 14 | 272.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/movement-config.h` | 15 | 16 | 0 | 1 | physics/movement/movement-config-types.h | 5 | 219.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/debug-diag.h` | 15 | 16 | 0 | 0 |  | 3 | 198.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-main.h` | 15 | 16 | 0 | 3 | game/bomb-tag-config.h, game/game-state.h, network/server.h | 30 | 291.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-scale.h` | 15 | 15 | 0 | 0 |  | 2 | 118.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/collision-constants.h` | 15 | 16 | 1 | 0 |  | 1 | 289.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-editor.h` | 15 | 15 | 0 | 0 |  | 6 | 156.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/shadow/shadow-config.h` | 15 | 16 | 0 | 0 |  | 2 | 195.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/music-manager.h` | 14 | 15 | 0 | 0 |  | 11 | 176.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/crash-handler.h` | 14 | 19 | 0 | 0 |  | 6 | 197.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-npc-selection.h` | 14 | 15 | 0 | 1 | devtools/dev-types.h | 1 | 228.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/gamemode-manager.h` | 14 | 15 | 0 | 0 |  | 2 | 216.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/player-nameplates.h` | 14 | 15 | 0 | 0 |  | 6 | 174.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/mouse-lock.h` | 14 | 14 | 0 | 0 |  | 1 | 225.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/player-movement-state.h` | 14 | 15 | 0 | 1 | physics/movement/movement-types.h | 1 | 234.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/dynamic-light.h` | 14 | 14 | 0 | 0 |  | 4 | 134.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/render-world.h` | 14 | 15 | 0 | 0 |  | 9 | 181.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/world/world-gltf-loader.h` | 14 | 15 | 0 | 0 |  | 6 | 256.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/analytics/analytics-config.h` | 13 | 1 | 1 | 0 |  | 1 | 180.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/analytics/analytics-uploader.h` | 13 | 1 | 1 | 0 |  | 1 | 171.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-helpers.h` | 13 | 13 | 0 | 4 | gui/gui-coord.h, gui/gui-layout.h, gui/ui-system-internal.h, gui/ui-system.h | 3 | 96.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-scroll.h` | 13 | 10 | 1 | 1 | gui/ui-system.h | 2 | 35.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor.h` | 13 | 13 | 0 | 0 |  | 3 | 82.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-property.h` | 13 | 7 | 3 | 0 |  | 1 | 180.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/crosshair/crosshair-config.h` | 13 | 14 | 0 | 0 |  | 4 | 161.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/pause-menu.h` | 13 | 13 | 0 | 0 |  | 1 | 262.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/impact/impact-system.h` | 13 | 14 | 0 | 2 | impact/boolean-mesh.h, impact/impact-event.h | 6 | 240.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/luau/luau-script-host.h` | 13 | 13 | 0 | 0 |  | 8 | 283.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/motion/motion-policy.h` | 13 | 13 | 0 | 0 |  | 3 | 303.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/badconn/badconn.h` | 13 | 10 | 2 | 1 | network/game-transport.h | 2 | 80.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-combat.h` | 13 | 14 | 0 | 0 |  | 15 | 235.5 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/render/render-player.h` | 13 | 14 | 0 | 0 |  | 6 | 261.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/video/video-settings.h` | 13 | 6 | 1 | 1 | video/video-mode.h | 4 | 204.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vip/vip-name-render.h` | 13 | 13 | 0 | 1 | vip/vip-appearance.h | 2 | 116.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/analytics/analytics-manager.h` | 12 | 13 | 0 | 2 | analytics/analytics-config.h, analytics/analytics-uploader.h | 2 | 171.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-bounce-mode.h` | 12 | 0 | 2 | 0 |  | 1 | 169.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-kernel.h` | 12 | 12 | 0 | 0 |  | 1 | 131.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/entity-visibility.h` | 12 | 12 | 0 | 0 |  | 3 | 175.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-config.h` | 12 | 13 | 0 | 1 | devtools/dev-types.h | 1 | 142.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/duel/duel-queue.h` | 12 | 12 | 0 | 1 | network/schema/packet-gamemode.h | 13 | 223.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/aimbody-config.h` | 12 | 12 | 0 | 0 |  | 15 | 188.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/font-stuff/font-glyph.h` | 12 | 1 | 1 | 0 |  | 1 | 81.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/font-stuff/font-loader.h` | 12 | 13 | 0 | 1 | gui/font-stuff/font-glyph.h | 2 | 81.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-typography.h` | 12 | 12 | 0 | 0 |  | 1 | 95.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/killfeed/killfeed.h` | 12 | 12 | 0 | 1 | vip/vip-appearance.h | 8 | 158.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/disagreement-visuals.h` | 12 | 12 | 0 | 1 | network/multiplayer-context.h | 7 | 205.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-internal.h` | 12 | 12 | 0 | 1 | npc/npc.h | 14 | 261.1 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/shadow/shadow-render.h` | 12 | 13 | 0 | 0 |  | 3 | 178.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/void-death/void-death.h` | 12 | 14 | 0 | 0 |  | 1 | 257.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/impact-decals-config.h` | 11 | 11 | 0 | 0 |  | 13 | 108.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/material-config.h` | 11 | 11 | 0 | 1 | impact/impact-event.h | 1 | 230.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/scenario-tracks.h` | 11 | 3 | 2 | 1 | input/input-state.h | 3 | 203.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-bindings.h` | 11 | 11 | 0 | 0 |  | 3 | 87.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-input-ownership.h` | 11 | 11 | 0 | 1 | gui/ui-system.h | 2 | 119.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-authored-geometry.h` | 11 | 13 | 0 | 1 | gamemode/map-config.h | 8 | 260.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-loader-mesh.h` | 11 | 11 | 0 | 0 |  | 7 | 77.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/schema/packet-session.h` | 11 | 12 | 1 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 2 | 231.1 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/worldgen/worldgen-types.h` | 11 | 0 | 2 | 0 |  | 1 | 211.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/worldproject/world-project-store.h` | 11 | 12 | 0 | 1 | worldproject/world-project-types.h | 2 | 231.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/worldproject/world-project-types.h` | 11 | 0 | 1 | 0 |  | 2 | 231.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/hitmarker-audio.h` | 10 | 11 | 0 | 0 |  | 2 | 133.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/melee-client.h` | 10 | 10 | 0 | 0 |  | 9 | 187.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/gameplay-config.h` | 10 | 10 | 0 | 0 |  | 7 | 130.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/runtime-paths.h` | 10 | 10 | 0 | 0 |  | 1 | 39.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/crosshair/crosshair-render.h` | 10 | 11 | 0 | 0 |  | 2 | 146.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/gl-debug.h` | 10 | 10 | 0 | 0 |  | 2 | 83.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/chat-history.h` | 10 | 10 | 0 | 1 | vip/vip-appearance.h | 4 | 147.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/transport-capability.h` | 10 | 5 | 5 | 0 |  | 4 | 153.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/network/coordinator-client.h` | 10 | 14 | 0 | 0 |  | 14 | 169.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/video/outro.h` | 10 | 11 | 0 | 0 |  | 5 | 74.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-collision-debug.h` | 9 | 10 | 0 | 1 | combat/weapon-bounce-mode.h | 1 | 117.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-config.h` | 9 | 9 | 0 | 0 |  | 7 | 127.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-data.h` | 9 | 10 | 0 | 1 | combat/weapon-definition.h | 15 | 130.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/spawn-velocity-config.h` | 9 | 10 | 0 | 0 |  | 1 | 183.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/weapon-hitfx-config.h` | 9 | 9 | 0 | 0 |  | 4 | 98.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/spawn-utils.h` | 9 | 9 | 0 | 0 |  | 3 | 153.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/arena-ball.h` | 9 | 10 | 0 | 0 |  | 5 | 192.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/online-menu.h` | 9 | 11 | 0 | 0 |  | 11 | 151.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/state-capability.h` | 9 | 5 | 2 | 1 | host/abi/game-host-abi.h | 5 | 206.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/input/input-poll.h` | 9 | 10 | 0 | 0 |  | 11 | 160.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/map-editor-projects.h` | 9 | 9 | 0 | 0 |  | 5 | 253.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-navigation.h` | 9 | 10 | 0 | 0 |  | 10 | 201.6 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/persistence/persistence-emit.h` | 9 | 9 | 0 | 0 |  | 1 | 196.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/movement-conversion.h` | 9 | 9 | 0 | 4 | input/input-frame.h, input/input-state.h, physics/movement/movement-config-types.h, physics/movement/movement-types.h | 4 | 119.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_physics/rl_simulation.h` | 9 | 4 | 5 | 0 |  | 4 | 128.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/update/update-client.h` | 9 | 9 | 0 | 0 |  | 2 | 185.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/character-manifest.h` | 8 | 3 | 2 | 0 |  | 1 | 84.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/collision-lod-config.h` | 8 | 8 | 0 | 0 |  | 3 | 105.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/ragdoll-death-config.h` | 8 | 8 | 0 | 0 |  | 2 | 99.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-time.h` | 8 | 6 | 1 | 0 |  | 1 | 44.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/jitter-probe.h` | 8 | 8 | 0 | 0 |  | 2 | 131.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-rotation.h` | 8 | 8 | 0 | 0 |  | 1 | 122.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/state-bridge-module.h` | 8 | 10 | 0 | 2 | host/abi/game-host-abi.h, host/abi/state-capability.h | 2 | 192.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/impact/destructible-world-config.h` | 8 | 8 | 0 | 1 | impact/destructible-geometry.h | 6 | 157.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/gamepad-input.h` | 8 | 8 | 0 | 0 |  | 8 | 133.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/scenario-input.h` | 8 | 8 | 0 | 0 |  | 1 | 129.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/interaction/interaction-system.h` | 8 | 8 | 0 | 0 |  | 2 | 140.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/luau/capability-registry.h` | 8 | 8 | 0 | 0 |  | 1 | 125.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/pobjects/persistent-physics.h` | 8 | 8 | 0 | 0 |  | 7 | 117.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/profile/local-profile-system.h` | 8 | 9 | 0 | 0 |  | 1 | 101.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-export-ui.h` | 8 | 9 | 0 | 1 | replay/replay-export.h | 4 | 138.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-io.h` | 8 | 8 | 0 | 1 | replay/replay-scene.h | 3 | 41.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-config.h` | 8 | 9 | 0 | 1 | vehicles/vehicle-types.h | 2 | 186.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/video/video-presentation.h` | 8 | 8 | 0 | 1 | video/video-settings.h | 1 | 151.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/worldgen/worldgen-library.h` | 8 | 9 | 0 | 2 | gamemode/map-config.h, worldgen/worldgen-types.h | 2 | 158.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/character-registry.h` | 7 | 7 | 0 | 1 | avatar/character-manifest.h | 2 | 84.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/projectile-render.h` | 7 | 7 | 0 | 0 |  | 5 | 114.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-model-cache.h` | 7 | 7 | 0 | 1 | map/map-mesh-types.h | 3 | 149.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/actor-collision-config.h` | 7 | 6 | 1 | 0 |  | 2 | 118.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-audio.h` | 7 | 7 | 0 | 0 |  | 1 | 92.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/spawn-override.h` | 7 | 7 | 0 | 0 |  | 1 | 90.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/healthbar-config.h` | 7 | 7 | 0 | 0 |  | 7 | 79.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/reward-popup.h` | 7 | 7 | 0 | 0 |  | 4 | 106.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/menu-avatar-preview.h` | 7 | 7 | 0 | 1 | camera.h | 5 | 130.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/password-popup.h` | 7 | 7 | 0 | 0 |  | 2 | 122.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/game-server-abi.h` | 7 | 4 | 5 | 0 |  | 7 | 67.9 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/luau/luau-code-editor.h` | 7 | 7 | 0 | 0 |  | 3 | 163.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-static-union.h` | 7 | 8 | 0 | 0 |  | 5 | 107.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/actor-contact-policy-api.h` | 7 | 8 | 0 | 1 | modules/api/module-abi.h | 4 | 78.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/badconn/badconn-internal.h` | 7 | 7 | 0 | 2 | network/badconn/badconn-rng.h, network/badconn/badconn.h | 2 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/badconn/badconn-rng.h` | 7 | 0 | 1 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/net_mode.h` | 7 | 10 | 1 | 0 |  | 22 | 116.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-template-runtime.h` | 7 | 7 | 0 | 1 | gamemode/map-config.h | 1 | 166.2 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/recast-navigation.h` | 7 | 4 | 1 | 0 |  | 8 | 175.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/perf/perf-frame.h` | 7 | 8 | 0 | 0 |  | 5 | 84.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/collision-sweep-hit.h` | 7 | 5 | 2 | 0 |  | 1 | 77.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/constraints/constraint-system.h` | 7 | 7 | 0 | 1 | physics/constraints/constraint.h | 1 | 142.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/constraints/constraint.h` | 7 | 0 | 1 | 1 | physics/physical-entity.h | 3 | 142.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/actor-final-pose.h` | 7 | 8 | 0 | 2 | physics/collision-owner-kind.h, physics/movement/actor-final-pose-state.h | 7 | 132.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/collision-movement-contact.h` | 7 | 7 | 0 | 1 | physics/movement/movement-contact-types.h | 0 | 86.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-collision-glb-sweep.h` | 7 | 7 | 0 | 0 |  | 1 | 70.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/dynamic-light-config.h` | 7 | 7 | 0 | 0 |  | 2 | 35.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-frame-provider.h` | 7 | 7 | 0 | 0 |  | 1 | 146.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-world.h` | 7 | 7 | 0 | 1 | replay/replay-scene.h | 2 | 117.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_lab/rl_lab.h` | 7 | 4 | 2 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/thread-name.h` | 7 | 12 | 1 | 1 | debug/structured-log.h | 2 | 78.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/world/streamed-world-layer.h` | 7 | 7 | 0 | 3 | map/map-mesh-types.h, map/map_common.h, physics/collision-primitives.h | 8 | 146.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/auth/auth-controller.h` | 6 | 6 | 0 | 1 | auth/auth-system.h | 1 | 41.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/auth/auth-popup.h` | 6 | 6 | 0 | 0 |  | 3 | 71.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/cosmetic-system.h` | 6 | 6 | 0 | 1 | map/map-mesh-types.h | 4 | 95.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-collision-config.h` | 6 | 6 | 0 | 1 | combat/weapon-bounce-mode.h | 7 | 90.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/competitive/competitive.h` | 6 | 6 | 0 | 0 |  | 1 | 34.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/player-visuals-config.h` | 6 | 6 | 0 | 0 |  | 9 | 64.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/weapon-tracers-config.h` | 6 | 6 | 0 | 0 |  | 3 | 71.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/config-npc.h` | 6 | 6 | 0 | 0 |  | 1 | 101.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/transform-debug.h` | 6 | 7 | 0 | 0 |  | 1 | 68.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/editor/creative-authoring.h` | 6 | 6 | 0 | 0 |  | 2 | 154.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-ui.h` | 6 | 6 | 0 | 0 |  | 5 | 104.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick.h` | 6 | 7 | 0 | 0 |  | 4 | 108.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-procedural.h` | 6 | 5 | 1 | 0 |  | 3 | 126.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/transport-bridge-module.h` | 6 | 6 | 0 | 2 | host/abi/game-host-abi.h, host/abi/transport-capability.h | 5 | 96.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/gamemode-map-pool.h` | 6 | 7 | 0 | 0 |  | 1 | 89.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-window.h` | 6 | 6 | 0 | 0 |  | 1 | 61.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/server-info-menu.h` | 6 | 7 | 0 | 0 |  | 3 | 81.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/sign-in-menu.h` | 6 | 7 | 0 | 0 |  | 1 | 81.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/entity-capability.h` | 6 | 0 | 4 | 1 | host/abi/game-host-abi.h | 3 | 54.1 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/lifetime-capability.h` | 6 | 4 | 1 | 1 | host/abi/game-host-abi.h | 3 | 33.4 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/impact/destructible-mesh-loader.h` | 6 | 6 | 0 | 1 | impact/boolean-mesh.h | 3 | 68.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/luau/luau-app-ui.h` | 6 | 6 | 0 | 0 |  | 4 | 160.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-catalog.h` | 6 | 7 | 0 | 0 |  | 1 | 72.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-glb-authored.h` | 6 | 6 | 0 | 0 |  | 1 | 74.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-loader-gltf-accessors.h` | 6 | 6 | 0 | 0 |  | 1 | 25.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/world-rendering-api.h` | 6 | 4 | 1 | 1 | modules/api/module-abi.h | 2 | 48.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/network-events.h` | 6 | 6 | 0 | 2 | config/networking-config.h, debug/structured-log.h | 2 | 129.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/perf/npc-cpu-probe.h` | 6 | 6 | 0 | 0 |  | 1 | 100.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/perf/perf-gpu.h` | 6 | 6 | 0 | 0 |  | 1 | 61.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/physics-mini.h` | 6 | 7 | 0 | 0 |  | 9 | 104.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/runtime-objects.h` | 6 | 8 | 0 | 0 |  | 1 | 68.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/procedural/infinite-world-runtime.h` | 6 | 6 | 0 | 4 | gamemode/gamemode.h, gamemode/map-config.h, physics/collision-primitives.h, worldgen/worldgen-types.h | 9 | 146.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/procedural/procedural-world-client.h` | 6 | 6 | 0 | 0 |  | 4 | 84.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ragdoll/physical-aim.h` | 6 | 0 | 1 | 0 |  | 6 | 83.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ragdoll/ragdoll-mode-config.h` | 6 | 6 | 0 | 1 | ragdoll/physical-aim.h | 12 | 83.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-camera.h` | 6 | 7 | 0 | 0 |  | 1 | 66.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_physics/rl_physics_core.h` | 6 | 2 | 1 | 1 | rl_physics/rl_simulation.h | 2 | 128.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/replay-commands.h` | 6 | 7 | 0 | 0 |  | 3 | 50.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/rocketsim-backend.h` | 6 | 6 | 0 | 2 | rl_physics/rl_physics_core.h, rl_physics/rl_simulation.h | 5 | 128.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-render.h` | 6 | 6 | 0 | 0 |  | 4 | 97.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/actor/player-ai.h` | 5 | 5 | 0 | 0 |  | 3 | 86.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ai/model-manifest.h` | 5 | 2 | 1 | 0 |  | 1 | 13.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/auth/auth-token.h` | 5 | 5 | 0 | 1 | vip/vip-appearance.h | 6 | 16.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-dropdown.h` | 5 | 5 | 0 | 1 | avatar/avatar-editor-scroll.h | 4 | 15.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/projectile-simulation.h` | 5 | 4 | 1 | 1 | physics/collision-primitives.h | 13 | 63.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/shot-profiler.h` | 5 | 5 | 0 | 0 |  | 1 | 25.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-attachment.h` | 5 | 5 | 0 | 0 |  | 2 | 95.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-hit.h` | 5 | 6 | 0 | 0 |  | 1 | 85.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/competitive/competitive-ui.h` | 5 | 5 | 0 | 0 |  | 1 | 53.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/killfeed-config.h` | 5 | 5 | 0 | 0 |  | 2 | 55.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/entity-types.h` | 5 | 0 | 6 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-clip-sampling.h` | 5 | 3 | 1 | 1 | entities/animation-clip-types.h | 2 | 93.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/file-bridge-module.h` | 5 | 5 | 0 | 1 | host/abi/game-host-abi.h | 1 | 42.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/socket-bridge-module.h` | 5 | 7 | 1 | 1 | host/abi/game-host-abi.h | 1 | 76.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/disaster-environment.h` | 5 | 5 | 0 | 0 |  | 1 | 77.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-text-focus.h` | 5 | 5 | 0 | 1 | gui/ui-text-input.h | 1 | 111.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/world-labels.h` | 5 | 5 | 0 | 0 |  | 1 | 116.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/duel-config-menu.h` | 5 | 6 | 0 | 0 |  | 1 | 79.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/session-events-capability.h` | 5 | 1 | 3 | 1 | host/abi/game-host-abi.h | 1 | 53.2 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/modules/api/map-editor-api.h` | 5 | 6 | 0 | 1 | modules/api/module-abi.h | 4 | 87.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/map-geometry-api.h` | 5 | 6 | 0 | 1 | modules/api/module-abi.h | 2 | 45.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/avatar-transfer.h` | 5 | 5 | 0 | 0 |  | 1 | 79.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-browser.h` | 5 | 5 | 0 | 0 |  | 4 | 100.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-contact.h` | 5 | 5 | 0 | 1 | network/server.h | 3 | 89.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-presets.h` | 5 | 5 | 0 | 0 |  | 2 | 65.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-avatar.h` | 5 | 5 | 0 | 0 |  | 3 | 102.9 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/perf/vehicle-ai-tick-profiler.h` | 5 | 7 | 0 | 0 |  | 1 | 135.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/persistence/persistence-events.h` | 5 | 2 | 1 | 0 |  | 2 | 94.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/persistence/persistence-queue.h` | 5 | 8 | 0 | 1 | persistence/persistence-events.h | 3 | 94.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/actor-pair-collision.h` | 5 | 6 | 0 | 1 | config/actor-collision-config.h | 8 | 99.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/physics-debug-movement.h` | 5 | 6 | 0 | 1 | camera.h | 0 | 80.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-export-target.h` | 5 | 6 | 0 | 0 |  | 1 | 42.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rpg/rpg-shop.h` | 5 | 5 | 0 | 1 | rpg/rpg-profile-store.h | 2 | 91.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/simulation/vehicle-ai-types.h` | 5 | 0 | 1 | 0 |  | 1 | 161.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-script-capabilities.h` | 5 | 5 | 0 | 1 | simulation/vehicle-ai-types.h | 4 | 161.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-test-driver.h` | 5 | 5 | 0 | 0 |  | 2 | 105.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/audio-map.h` | 4 | 4 | 0 | 0 |  | 1 | 42.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/camera-projection.h` | 4 | 4 | 0 | 0 |  | 2 | 123.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/explosion-fx.h` | 4 | 4 | 0 | 0 |  | 4 | 43.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/grenade-registry.h` | 4 | 5 | 0 | 1 | combat/area-effect.h | 4 | 75.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/melee-rules-config.h` | 4 | 4 | 0 | 0 |  | 1 | 59.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-json-config.h` | 4 | 4 | 0 | 1 | combat/weapon-definition.h | 7 | 24.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-pose.h` | 4 | 4 | 0 | 0 |  | 4 | 97.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-audio-core.h` | 4 | 4 | 0 | 2 | creative/creative-property.h, creative/creative-time.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-service.h` | 4 | 4 | 0 | 1 | creative/creative-property.h | 1 | 47.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-timeline.h` | 4 | 4 | 0 | 1 | creative/creative-property.h | 1 | 44.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-video.h` | 4 | 4 | 0 | 0 |  | 3 | 139.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/account-config.h` | 4 | 5 | 0 | 0 |  | 2 | 55.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/command-search.h` | 4 | 4 | 0 | 0 |  | 1 | 10.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-commands.h` | 4 | 5 | 0 | 1 | devtools/dev-types.h | 1 | 45.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/npc-spawn-commands.h` | 4 | 5 | 0 | 0 |  | 3 | 65.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/scenario-player.h` | 4 | 4 | 0 | 2 | devtools/scenario-tracks.h, input/input-frame.h | 4 | 76.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/scenario-recorder.h` | 4 | 4 | 0 | 0 |  | 5 | 79.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/scenario-server-playback.h` | 4 | 5 | 0 | 1 | devtools/scenario-tracks.h | 2 | 75.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/duel/duel-history.h` | 4 | 4 | 0 | 0 |  | 2 | 37.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/editor/authored-physics-preview.h` | 4 | 4 | 0 | 0 |  | 1 | 150.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/effects/zombie-tower-effects.h` | 4 | 4 | 0 | 0 |  | 1 | 44.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-net.h` | 4 | 4 | 0 | 0 |  | 3 | 83.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/actor-part-transforms.h` | 4 | 4 | 0 | 0 |  | 1 | 129.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-gait.h` | 4 | 4 | 0 | 0 |  | 3 | 58.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-overrides.h` | 4 | 4 | 0 | 1 | entities/animation-clip-sampling.h | 2 | 93.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-tick-rate.h` | 4 | 4 | 0 | 1 | network/simulation-constants.h | 1 | 41.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/player-animation-config.h` | 4 | 4 | 0 | 1 | entities/player-animation-types.h | 3 | 29.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/fister/sim/FisterMath.h` | 4 | 0 | 3 | 0 |  | 1 | 11.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/render-device-bridge-module.h` | 4 | 5 | 0 | 1 | host/abi/game-host-abi.h | 1 | 9.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/vr-bridge-module.h` | 4 | 4 | 0 | 1 | host/abi/vr-capability.h | 1 | 19.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/deterministic-rng.h` | 4 | 4 | 0 | 0 |  | 1 | 57.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/monster-pools.h` | 4 | 5 | 0 | 0 |  | 1 | 92.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-media.h` | 4 | 4 | 0 | 0 |  | 2 | 5.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/vr-capability.h` | 4 | 3 | 1 | 0 |  | 1 | 19.9 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/world-capability.h` | 4 | 1 | 3 | 1 | host/abi/game-host-abi.h | 1 | 42.4 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/hot-reload/game-api.h` | 4 | 3 | 1 | 0 |  | 3 | 43.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-boolean-geometry.h` | 4 | 4 | 0 | 1 | gamemode/map-config.h | 2 | 129.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/worldgen-api.h` | 4 | 5 | 0 | 1 | modules/api/module-abi.h | 1 | 55.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/pending-victim-damage.h` | 4 | 4 | 0 | 0 |  | 2 | 55.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-infinite-collision.h` | 4 | 5 | 0 | 0 |  | 2 | 113.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/weapon-runtime-reconciliation.h` | 4 | 4 | 0 | 0 |  | 5 | 61.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-targeting.h` | 4 | 6 | 0 | 0 |  | 1 | 61.1 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/project/project-catalog.h` | 4 | 4 | 0 | 0 |  | 2 | 44.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/environment-runtime.h` | 4 | 4 | 0 | 0 |  | 2 | 103.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-factory-worker.h` | 4 | 5 | 0 | 0 |  | 4 | 35.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/video-project-store.h` | 4 | 4 | 0 | 0 |  | 2 | 63.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_lab/rl_lab_runtime_ui.h` | 4 | 4 | 0 | 0 |  | 2 | 31.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_physics/rl_rocketgpu_simulation.h` | 4 | 6 | 0 | 1 | rl_physics/rl_simulation.h | 1 | 60.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/sim/sim-context.h` | 4 | 5 | 0 | 0 |  | 2 | 65.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/rpg-profile-commands.h` | 4 | 4 | 0 | 0 |  | 3 | 85.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/json-file-watch.h` | 4 | 6 | 0 | 0 |  | 1 | 21.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/rl-physics-owner.h` | 4 | 4 | 0 | 0 |  | 2 | 97.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-boost-pads.h` | 4 | 4 | 0 | 1 | gamemode/map-config.h | 2 | 86.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/worldproject/world-edit-session.h` | 4 | 4 | 1 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ai/model-runtime.h` | 3 | 2 | 1 | 1 | ai/model-manifest.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/analytics/analytics-events.h` | 3 | 3 | 0 | 0 |  | 1 | 30.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/audio-codec.h` | 3 | 3 | 0 | 0 |  | 1 | 10.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-commands.h` | 3 | 4 | 0 | 0 |  | 1 | 45.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-drop-target.h` | 3 | 3 | 0 | 0 |  | 1 | 13.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/spyknife-damage.h` | 3 | 3 | 0 | 1 | combat/weapon-definition.h | 2 | 34.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/competitive/competitive-match.h` | 3 | 3 | 0 | 0 |  | 1 | 52.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/spatial-audio-config.h` | 3 | 2 | 1 | 1 | audio/audio.h | 1 | 24.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/crosshair/crosshair-commands.h` | 3 | 4 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-teleport.h` | 3 | 4 | 0 | 1 | devtools/dev-types.h | 1 | 45.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/scenario-server-recorder.h` | 3 | 4 | 0 | 0 |  | 4 | 56.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/components.h` | 3 | 0 | 2 | 1 | ecs/entity-types.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/entity-registry.h` | 3 | 3 | 0 | 2 | ecs/components.h, ecs/entity-types.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/effects/cosmetic-effect-presets.h` | 3 | 3 | 0 | 0 |  | 1 | 73.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/effects/hitfx-commands.h` | 3 | 4 | 0 | 0 |  | 1 | 46.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/effects/muzzle-flash-config.h` | 3 | 3 | 0 | 0 |  | 1 | 14.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-camera.h` | 3 | 3 | 0 | 0 |  | 2 | 72.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-movement-state.h` | 3 | 3 | 0 | 0 |  | 2 | 67.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/animation-procedural-solver.h` | 3 | 3 | 0 | 1 | entities/animation-procedural.h | 5 | 54.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/luau-animation-authoring.h` | 3 | 3 | 0 | 0 |  | 1 | 92.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/rig-skin-binding.h` | 3 | 3 | 0 | 0 |  | 1 | 47.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/fister/sim/FisterConstants.h` | 3 | 0 | 1 | 1 | fister/sim/FisterMath.h | 1 | 11.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/fister/sim/FisterSim.h` | 3 | 2 | 1 | 2 | fister/sim/FisterConstants.h, fister/sim/FisterMath.h | 1 | 11.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/game-cli.h` | 3 | 5 | 0 | 0 |  | 1 | 60.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/game-input-module.h` | 3 | 3 | 0 | 1 | host/abi/game-host-abi.h | 3 | 38.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/hot-status-tips.h` | 3 | 3 | 0 | 0 |  | 2 | 53.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/session-events-bridge-module.h` | 3 | 3 | 0 | 2 | host/abi/game-host-abi.h, host/abi/session-events-capability.h | 1 | 19.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/session-identity-bridge-module.h` | 3 | 3 | 0 | 2 | host/abi/game-host-abi.h, host/abi/session-identity-capability.h | 1 | 37.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/vr-input-adapter.h` | 3 | 3 | 0 | 0 |  | 1 | 15.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/capability-registry.h` | 3 | 4 | 0 | 0 |  | 2 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/disaster-script-registry.h` | 3 | 3 | 0 | 1 | gamemode/mode-pack.h | 1 | 47.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/gamemode-runtime-resolver.h` | 3 | 3 | 0 | 0 |  | 1 | 27.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/mode-pack-registry.h` | 3 | 5 | 0 | 1 | gamemode/mode-pack.h | 2 | 72.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/hud/match-timer.h` | 3 | 3 | 0 | 0 |  | 1 | 29.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/help-menu.h` | 3 | 3 | 0 | 0 |  | 1 | 36.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/settings-menu.h` | 3 | 3 | 0 | 0 |  | 1 | 55.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-scroll-navigation.h` | 3 | 3 | 0 | 0 |  | 1 | 31.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-tooltip.h` | 3 | 3 | 0 | 0 |  | 1 | 24.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/render-capability.h` | 3 | 1 | 2 | 2 | host/abi/game-host-abi.h, host/abi/render-types.h | 5 | 33.4 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/session-identity-capability.h` | 3 | 1 | 1 | 1 | host/abi/game-host-abi.h | 1 | 37.3 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/generated/resident-state-v1.h` | 3 | 1 | 2 | 0 |  | 2 | 11.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/hot-reload/hot-reload-system.h` | 3 | 5 | 0 | 1 | hot-reload/game-api.h | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/impact/destructible-async-cut.h` | 3 | 3 | 0 | 1 | impact/boolean-mesh.h | 1 | 51.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/controller-curve.h` | 3 | 3 | 0 | 0 |  | 1 | 13.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/interaction/world-interaction-runtime.h` | 3 | 3 | 0 | 1 | gamemode/map-config.h | 1 | 43.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/luau/luau-runtime.h` | 3 | 3 | 0 | 0 |  | 2 | 17.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/main-init.h` | 3 | 4 | 0 | 0 |  | 1 | 28.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/authored-block-rebuild.h` | 3 | 3 | 0 | 1 | gamemode/map-config.h | 2 | 89.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/texture.h` | 3 | 3 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/map-editor-config.h` | 3 | 3 | 0 | 0 |  | 6 | 79.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/actor-rendering-api.h` | 3 | 3 | 0 | 1 | modules/api/module-abi.h | 1 | 31.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/packet-route.h` | 3 | 3 | 0 | 0 |  | 1 | 54.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/reconnect-visuals.h` | 3 | 3 | 0 | 1 | network/multiplayer-context.h | 1 | 52.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/schema/packet-rpg-profile.h` | 3 | 3 | 0 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 1 | 66.5 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/network/server-attack-clock.h` | 3 | 3 | 0 | 0 |  | 1 | 36.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-authored-rebuild.h` | 3 | 3 | 0 | 4 | network/server.h, npc/recast-navigation.h, physics/collision-primitives.h, world/world.h | 2 | 89.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-npc-admission.h` | 3 | 3 | 0 | 0 |  | 1 | 99.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/snapshot-chunks.h` | 3 | 5 | 0 | 1 | network/schema/packet-snapshot.h | 8 | 54.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/vehicle-seat-policy.h` | 3 | 3 | 0 | 0 |  | 2 | 62.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-nav-graph.h` | 3 | 4 | 0 | 1 | npc/npc-surface.h | 4 | 55.5 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/npc/npc-world-query.h` | 3 | 4 | 0 | 0 |  | 1 | 39.9 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/perf/perf-report-state.h` | 3 | 3 | 0 | 0 |  | 1 | 14.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/persistence/persistence-rewards.h` | 3 | 5 | 0 | 0 |  | 1 | 57.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/actor-triangle-solver.h` | 3 | 4 | 0 | 0 |  | 10 | 62.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/crouch-capsule.h` | 3 | 3 | 0 | 1 | physics/collision-primitives.h | 2 | 49.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-scratch.h` | 3 | 3 | 0 | 2 | physics/collision-sweep-hit.h, physics/movement/physics-collision-shared.h | 4 | 35.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/camera-world-occlusion.h` | 3 | 3 | 0 | 0 |  | 1 | 38.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/skybox.h` | 3 | 3 | 0 | 1 | render/shader-program.h | 6 | 26.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/world-box-mesh.h` | 3 | 3 | 0 | 1 | modules/api/world-rendering-api.h | 1 | 34.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_lab/rl_lab_production.h` | 3 | 3 | 0 | 1 | rl_lab/rl_lab.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/shadow/shadow-commands.h` | 3 | 4 | 0 | 0 |  | 1 | 41.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/weapon-commands.h` | 3 | 4 | 0 | 0 |  | 6 | 48.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/tips.h` | 3 | 3 | 0 | 0 |  | 2 | 24.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/rl-input-controls.h` | 3 | 3 | 0 | 1 | rl_physics/rl_simulation.h | 1 | 18.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-input-trace.h` | 3 | 3 | 0 | 0 |  | 1 | 64.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ai/model-service.h` | 2 | 2 | 0 | 0 |  | 1 | 47.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ai/whiskers-actions.h` | 2 | 1 | 1 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ai/whiskers-observation.h` | 2 | 1 | 1 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/analytics/analytics-consent.h` | 2 | 2 | 0 | 0 |  | 2 | 18.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/audio-acoustics.h` | 2 | 2 | 0 | 1 | config/spatial-audio-config.h | 1 | 24.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/audio-buffer-analysis.h` | 2 | 3 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/audio-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/audio/music-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-animation.h` | 2 | 2 | 0 | 0 |  | 1 | 10.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-cosmetics.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-image.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-parts.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/camera-collision-probe.h` | 2 | 2 | 0 | 0 |  | 2 | 41.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/camera/camera-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/client-collision-world-view.h` | 2 | 2 | 0 | 3 | combat/projectile-simulation.h, physics/collision-mesh-types.h, world/world.h | 3 | 27.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/revolver-system.h` | 2 | 1 | 1 | 2 | combat/weapon-runtime-types.h, map/map-mesh-types.h | 5 | 25.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-contact-local.h` | 2 | 2 | 0 | 0 |  | 1 | 30.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/config/settings-backup.h` | 2 | 2 | 0 | 0 |  | 1 | 12.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/creative/creative-lua.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/log-manager.h` | 2 | 5 | 0 | 0 |  | 6 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/transform-debug-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/validate-assets.h` | 2 | 2 | 0 | 0 |  | 1 | 12.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-log-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/dev-overlay-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/devtools/scenario-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 33.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/duel/duel-ui.h` | 2 | 2 | 0 | 0 |  | 1 | 28.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/dynamic-components.h` | 2 | 2 | 0 | 1 | ecs/entity-types.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/relationship-store.h` | 2 | 2 | 0 | 1 | ecs/entity-types.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/effects/rain-system.h` | 2 | 2 | 0 | 0 |  | 2 | 19.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-audio.h` | 2 | 2 | 0 | 0 |  | 1 | 27.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-combat.h` | 2 | 2 | 0 | 0 |  | 1 | 44.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-render.h` | 2 | 2 | 0 | 0 |  | 2 | 47.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-replay.h` | 2 | 2 | 0 | 0 |  | 1 | 44.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-setup.h` | 2 | 2 | 0 | 0 |  | 1 | 42.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/engine-tick-state.h` | 2 | 2 | 0 | 0 |  | 1 | 49.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/fixed-tick-clock.h` | 2 | 2 | 0 | 0 |  | 1 | 17.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/screenshot-at-tick.h` | 2 | 2 | 0 | 0 |  | 2 | 47.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/engine/whole-game-entry.h` | 2 | 2 | 0 | 0 |  | 2 | 23.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/aim-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 34.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/aim-fov.h` | 2 | 3 | 0 | 0 |  | 1 | 25.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/fister/fister-port.h` | 2 | 2 | 0 | 0 |  | 1 | 25.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/fister/sim/Ragdoll.h` | 2 | 1 | 1 | 1 | fister/sim/FisterMath.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/entity-bridge-module.h` | 2 | 3 | 0 | 2 | host/abi/entity-capability.h, host/abi/game-host-abi.h | 3 | 8.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/entity-domain-bridge-module.h` | 2 | 2 | 0 | 1 | host/abi/entity-domain-capability.h | 1 | 11.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/player-core-migration.h` | 2 | 2 | 0 | 0 |  | 2 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/server-command-dispatch.h` | 2 | 3 | 0 | 2 | host/abi/game-host-abi.h, host/abi/transport-capability.h | 3 | 16.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/server-runtime.h` | 2 | 2 | 0 | 1 | host/abi/game-server-abi.h | 1 | 19.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/transport-session-bridge-module.h` | 2 | 2 | 0 | 1 | host/abi/game-host-abi.h | 1 | 39.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/version.h` | 2 | 2 | 0 | 0 |  | 11 | 24.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/world-bridge-module.h` | 2 | 2 | 0 | 2 | host/abi/game-host-abi.h, host/abi/world-capability.h | 1 | 8.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/map-edit-applier.h` | 2 | 2 | 0 | 1 | worldproject/world-edit-session.h | 2 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/mode-points.h` | 2 | 2 | 0 | 0 |  | 1 | 57.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gamemode/survive-counter.h` | 2 | 2 | 0 | 0 |  | 1 | 57.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/gui-editor-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/account-panel.h` | 2 | 2 | 0 | 0 |  | 3 | 10.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/debug-menu.h` | 2 | 2 | 0 | 0 |  | 0 | 24.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/login-menu.h` | 2 | 2 | 0 | 0 |  | 1 | 24.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/main-menu.h` | 2 | 2 | 0 | 0 |  | 10 | 34.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/play-menu.h` | 2 | 2 | 0 | 0 |  | 8 | 24.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/practice-menu.h` | 2 | 2 | 0 | 0 |  | 1 | 24.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/menus/sandbox-map-menu.h` | 2 | 2 | 0 | 0 |  | 1 | 24.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/overlay-placement.h` | 2 | 2 | 0 | 1 | gui/ui-system.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-animation.h` | 2 | 2 | 0 | 0 |  | 1 | 10.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/gui/ui-layout-primitives.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/entity-domain-capability.h` | 2 | 1 | 2 | 2 | host/abi/entity-capability.h, host/generated/resident-state-v1.h | 1 | 11.7 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/npc-target-probe-abi.h` | 2 | 1 | 1 | 0 |  | 1 | 33.4 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/host-barrier.h` | 2 | 0 | 1 | 2 | host/abi/game-host-abi.h, utils/thread-name.h | 3 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/host-loader.h` | 2 | 0 | 1 | 2 | host/abi/game-host-abi.h, host/abi/game-server-abi.h | 5 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/host-runtime.h` | 2 | 8 | 0 | 12 | host/abi/entity-capability.h, host/abi/game-host-abi.h, host/abi/game-server-abi.h, host/abi/lifetime-capability.h, host/abi/npc-target-probe-abi.h, host/abi/render-capability.h, host/abi/session-events-capability.h, host/abi/state-capability.h ... | 18 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/impact/destructible-render.h` | 2 | 2 | 0 | 0 |  | 2 | 41.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/input/host-input-fallback.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/interaction/interaction-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/leaderboard/leaderboard-ui.h` | 2 | 2 | 0 | 0 |  | 1 | 31.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/main-systems.h` | 2 | 2 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/map-loader-material.h` | 2 | 2 | 0 | 0 |  | 2 | 18.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/animation-curve.h` | 2 | 2 | 0 | 0 |  | 1 | 78.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/map-editor-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 43.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/property-animation-overlay.h` | 2 | 2 | 0 | 0 |  | 1 | 71.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/mapeditor/world-edit-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/modules/api/chunk-collision-api.h` | 2 | 3 | 0 | 1 | modules/api/module-abi.h | 1 | 13.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/badconn/badconn-registry.h` | 2 | 2 | 0 | 1 | network/badconn/badconn.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/chat-rate-limiter.h` | 2 | 2 | 0 | 0 |  | 1 | 20.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/confirmed-damage-presentation.h` | 2 | 2 | 0 | 2 | effects/hit-effects.h, network/schema/packet-combat.h | 2 | 27.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/connection-health.h` | 2 | 2 | 0 | 1 | network/connection-state.h | 4 | 14.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/movement-validation.h` | 2 | 2 | 0 | 2 | network/movement-validation-types.h, physics/movement/movement-types.h | 11 | 40.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/schema/packet-luau.h` | 2 | 2 | 1 | 2 | network/schema/packet-common.h, network/schema/packet-header.h | 1 | 83.0 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/network/schema/packet-vehicle.h` | 2 | 2 | 1 | 3 | network/schema/packet-common.h, network/schema/packet-header.h, network/schema/packet-physical.h | 6 | 47.7 | Genuine wire contract | Packet schema/wire layout contract. | high |
| `src/network/script-sound-codes.h` | 2 | 2 | 0 | 0 |  | 1 | 73.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-ice-policy.h` | 2 | 2 | 0 | 1 | host/abi/game-server-abi.h | 1 | 15.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/server-session-policy.h` | 2 | 3 | 0 | 1 | host/abi/game-server-abi.h | 1 | 15.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/npc/npc-nav-request.h` | 2 | 3 | 0 | 1 | npc/npc-goal.h | 1 | 18.9 | Architectural decision required (NPC aggregate) | Most consumers reach through npc.h composition; split only with NPC ownership design. | medium |
| `src/perf/perf-accounting.h` | 2 | 2 | 0 | 1 | perf/perf.h | 3 | 14.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/persistence/persistence-level.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/constraints/constraint-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 29.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/constraints/constraint-debug.h` | 2 | 2 | 0 | 0 |  | 1 | 21.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/mesh-mass-properties.h` | 2 | 2 | 0 | 0 |  | 2 | 12.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-collision-glb-body.h` | 2 | 2 | 0 | 0 |  | 3 | 19.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-collision-glb-safety.h` | 2 | 2 | 0 | 0 |  | 5 | 18.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-collision-glb-sweep-slide.h` | 2 | 2 | 0 | 0 |  | 2 | 27.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-collision-subgrid.h` | 2 | 2 | 0 | 3 | physics/collision-primitives.h, world/world-collision.h, world/world.h | 3 | 39.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-dash.h` | 2 | 2 | 0 | 0 |  | 7 | 20.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-down-dash.h` | 2 | 2 | 0 | 0 |  | 1 | 20.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-freeze.h` | 2 | 2 | 0 | 0 |  | 0 | 21.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-raycast.h` | 2 | 2 | 0 | 0 |  | 1 | 12.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/runtime-objects-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/lighting-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/postfx-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/procedural-cylinder.h` | 2 | 2 | 0 | 0 |  | 1 | 11.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/replay/replay-export-subprocess.h` | 2 | 3 | 0 | 0 |  | 1 | 13.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_lab/rl_lab_package.h` | 2 | 2 | 0 | 1 | rl_lab/rl_lab.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/rl_lab/rl_lab_selftest.h` | 2 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/shadow/shadow-shader.h` | 2 | 2 | 0 | 1 | render/shader-program.h | 1 | 12.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/actor-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 30.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/admin-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 26.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/auth-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 27.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/badconn-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/crate-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 28.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/debug-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/duel-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/editor-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/map-entity-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 35.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/movement-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 27.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/network-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/npc-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/object-commands.h` | 2 | 2 | 0 | 0 |  | 2 | 28.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/player-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/procedural-world-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 27.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/rl-lab-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/vip-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 28.8 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/pak-file.h` | 2 | 2 | 0 | 0 |  | 1 | 13.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/rl-input-probe.h` | 2 | 2 | 0 | 0 |  | 1 | 20.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-audio.h` | 2 | 2 | 0 | 1 | vehicles/vehicle-types.h | 1 | 42.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 40.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/vehicle-hud.h` | 2 | 2 | 0 | 0 |  | 2 | 29.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/video/video-commands.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/world/world-loader.h` | 2 | 3 | 0 | 0 |  | 1 | 33.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/worldgen/worldgen-commands.h` | 2 | 2 | 0 | 0 |  | 1 | 26.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ai/whiskers-policy.h` | 1 | 1 | 0 | 3 | ai/model-runtime.h, ai/whiskers-actions.h, ai/whiskers-observation.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-library.h` | 1 | 1 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-editor-popups.h` | 1 | 1 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/avatar/avatar-picker.h` | 1 | 1 | 0 | 1 | avatar/character-manifest.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/combat/weapon-manager.h` | 1 | 1 | 0 | 4 | combat/revolver-system.h, combat/weapon-definition.h, combat/weapon-runtime-types.h, combat/weapon-system.h | 6 | 11.5 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/journal-telemetry.h` | 1 | 2 | 0 | 0 |  | 1 | 32.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/debug/npckillfeed-log.h` | 1 | 1 | 0 | 0 |  | 2 | 7.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/actor-entities.h` | 1 | 1 | 0 | 2 | ecs/components.h, ecs/entity-types.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ecs/prediction-registry.h` | 1 | 1 | 0 | 1 | ecs/entity-types.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/editor/gizmo-math.h` | 1 | 1 | 0 | 0 |  | 2 | 64.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/player-model-load.h` | 1 | 1 | 0 | 1 | entities/player-geometry.h | 2 | 24.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/entities/rig-joint-authoring.h` | 1 | 1 | 0 | 0 |  | 1 | 14.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/fister/sim/Pose.h` | 1 | 1 | 0 | 2 | fister/sim/FisterSim.h, fister/sim/Ragdoll.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/game/render-bridge-module.h` | 1 | 1 | 0 | 2 | host/abi/game-host-abi.h, host/abi/render-capability.h | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/abi/diagnostics-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 1 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/files-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 1 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/gl-resource-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 2 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/global-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 1 | 11.4 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/ice-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 2 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/log-capability.h` | 1 | 3 | 0 | 0 |  | 2 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/module-capability.h` | 1 | 2 | 0 | 0 |  | 2 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/persistence-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 1 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/render-device-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 2 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/socket-capability.h` | 1 | 2 | 0 | 1 | host/abi/game-host-abi.h | 1 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/transport-session-capability.h` | 1 | 2 | 0 | 2 | host/abi/game-host-abi.h, host/abi/transport-capability.h | 2 | 14.8 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/abi/window-capability.h` | 1 | 2 | 0 | 0 |  | 2 | 0.0 | Genuine cold ABI | Frozen ABI contract; requires EXE/ABI review. | high |
| `src/host/generated/packet-registry-v1.h` | 1 | 2 | 0 | 0 |  | 11 | 28.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/host-transport-adapter.h` | 1 | 3 | 0 | 1 | host/transport-adapter.h | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/host/transport-adapter.h` | 1 | 1 | 2 | 1 | host/abi/transport-capability.h | 3 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/luau/luau-object-events.h` | 1 | 1 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/luau/updater-ui-script.generated.h` | 1 | 1 | 0 | 0 |  | 0 | 47.9 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/map/texture_manager.h` | 1 | 1 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/ice-transport.h` | 1 | 3 | 0 | 2 | network/game-transport.h, network/ice/ice-agent.h | 7 | 14.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/network/udp-transport.h` | 1 | 1 | 0 | 4 | game/socket-bridge-module.h, network/game-transport.h, network/net_common.h, network/schema/packet-common.h | 5 | 14.6 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/notifications/notification-commands.h` | 1 | 1 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/perf/precise-wait.h` | 1 | 2 | 0 | 0 |  | 1 | 0.0 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/actor-triangle-spike.h` | 1 | 2 | 0 | 0 |  | 1 | 5.4 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-friction.h` | 1 | 1 | 0 | 0 |  | 0 | 14.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-gravity.h` | 1 | 1 | 0 | 0 |  | 0 | 14.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-ground-return.h` | 1 | 1 | 0 | 0 |  | 0 | 14.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-jump.h` | 1 | 1 | 0 | 0 |  | 2 | 14.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/physics-walk.h` | 1 | 1 | 0 | 0 |  | 3 | 14.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/physics/movement/roll-movement.h` | 1 | 1 | 0 | 1 | entities/avatar-rig.h | 1 | 14.1 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/ragdoll/ragdoll-commands.h` | 1 | 1 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/render/dynamic-light-commands.h` | 1 | 1 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/terminal/weapon-bench-commands.h` | 1 | 1 | 0 | 0 |  | 1 | 20.3 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/utils/sort-by.h` | 1 | 1 | 0 | 0 |  | 1 | 64.2 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
| `src/vehicles/rl-constants.h` | 1 | 1 | 0 | 0 |  | 4 | 42.7 | Below priority threshold | Recorded for completeness; address only with proven removable edge. | medium |
