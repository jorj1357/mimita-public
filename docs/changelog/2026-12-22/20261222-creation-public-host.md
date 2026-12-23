# Host selected creations publicly

- Owner: creation-public-host
- Issue: issue-9c242c68ef4b
- Status: runtime-proven on one machine with two clients, generation 1489
- Specification: [R-CREATION-HOST-01](../../specs/world-projects/world-projects.md#r-creation-host-01--host-a-selected-creation-publicly)

# Decision record

## Reuse the public listen server and existing map snapshots

- Problem and evidence: My Creations only launched loopback play. In run 20261222_063519, a second client could reach the server but repeatedly reported map_load_failed because the creation has no standalone GLB. The map snapshot was sent only after map-ready.
- Options considered: A new server implementation would duplicate session and authority logic. Requiring clients to install each creation would prevent ordinary public joins. Reusing the existing room registration and reliable map snapshot preserves the current server path.
- Chosen: Add Host Public for maps and games, register the existing listen server, send the creation snapshot at welcome, and load the supported shared arena base before applying authored geometry. The selected creation continues to own its Luau mode.
- Falsifiable check: A second client must discover the room, spawn over ICE, and apply the selected map snapshot.

# Evidence

- Build 1489, DLL SHA-256 3f2d33e1d3d400d9b3f7b0338c54dbf0d138f0d88aca60820d0260404efd7ff8. Published by build-request-cea1361542f2. Postmortem .dev/build-timings/game-dll-20261222T064229222653Z-7e3c55.json reports 45.125 s total, 27.375 s compile and 25.246 s for server-packets.cpp.
- Run 20261222_064346, client-01/events.jsonl records successful coordinator registration, map-editor.playtest.started with public_host=true and mode_id=aimtrainer, and host spawn.
- The same run's client-02/events.jsonl records network.ice-room-lookup with exists=true, network.client.spawn.applied over ICE, and map.geometry.snapshot.applied for PublicPlayground with 11396 bytes.
- Both journals are under logs/2026-12-22/20261222_064346/. Proof evidence-fe74e4e64115 was verified. The isolated run was stopped.
- Local regression run 20261222_064758 recorded public_host=false and room code LOCAL-ZWYG. The isolated run was stopped.
- Two clients ran on one machine. Cross-machine connectivity and human visual acceptance remain unverified. The test created PublicPlayground and host_public_probe. Both were preserved under .dev/creation-host-test-projects after testing.

# Changed files

Representative exact changes and locations follow. Other work in the shared checkout is preserved.

| File | Before | After |
|---|---|---|
| config/gui/my-creations-menu.json:234 | No host button | `"hostPublicButton"` and `"text": "HOST PUBLIC"` |
| src/gui/gui-main.cpp:1974 | No public action | `setCreatorLaunchFromProject(*selected, opened, "host_public", true, result);` |
| src/engine/engine-tick-state.cpp:349 | `MapEditor::instance().playTest()` | `MapEditor::instance().playTest( creatorLaunch.action == "host_public")` |
| src/mapeditor/map-editor.h:194 | `bool playTest();` | `bool playTest(bool publicHost = false); ` |
| src/mapeditor/map-editor.cpp:8968 | `settings.startLocalServer = true;` | `settings.startLocalServer = !publicHost;` and room-code notification |
| src/gamemode/map-config.cpp:608,1542 | `return loadFromFile(mapId, resolveUnderConfig(pathForMap(mapId))); ` | Working map retained and `document["creation_base_map"] = "arena1";` |
| src/network/server-packets.cpp:1678 | No creation snapshot on welcome | `serverSendMapConfigSnapshotToPlayer(sock, p, totalPacketsOut);` |
| src/engine/engine-tick-net.cpp:860 | `bool loadOk = loadWorldFromGLB(world, requiredPath.c_str());` | `loadWorldFromGLB(world, "assets/maps/arena1.glb", mpContext.requiredMapId)` when the snapshot identifies the base |
| config/hot-reload/packet-ledger.json | `"server_line": 2943` in the preceding generated ledger | `"server_line": 2951` after regeneration, with other current source line shifts |
| docs/specs/world-projects/world-projects.md:618 | No R-CREATION-HOST-01 | `### R-CREATION-HOST-01 — Host a selected creation publicly` |

The packet ledger was already modified in the shared checkout. Regeneration also includes line shifts from other current source edits. The first follow-up build failed its stale-ledger check, and the canonical generator and check passed before the successful retry.
