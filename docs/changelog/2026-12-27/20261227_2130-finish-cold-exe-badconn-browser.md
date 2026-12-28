# Finish cold EXE, server-ready proof, browser timing, badconn diagnostics, visible run

- Agent: impl-5d4d90ca
- Issue: issue-5d4d90ca6366
- Status: cold EXE and game generation published; server-ready gating proven with rebuilt EXE; browser vs K measured; badconn preset activation proven with actual event, but blackout/reconnect health transition remains unproven; visible isolated watcher+target left online for human acceptance.

# Decision record

## Change: resident World lifetime fallback + client badconn launch preset + JSONC parser

- Problem and observed evidence: cold EXE link failed on `World::World`, `WorldCollisionHandle::~WorldCollisionHandle`, and `WorldRenderHandle::~WorldRenderHandle` referenced by resident `server.cpp` after world implementation moved to game-owned `world.cpp`. Isolated `--badconn-preset` was not parsed by `net_mode.cpp`; once parsed, game badconn activation reported `loaded=false, preset_count=0` because `badconn-config.cpp` used strict JSON on the JSONC `config/networkingconfig.json`.
- Options considered: (A) add game `world.cpp` to cold link — rejected because it is game-owned and depends on game subsystems; (B) remove `World` from resident server — rejected because the game world-load policy ABI takes the object pointer; (C) parse JSONC with a second parser — rejected because the networking config owner already parses the same file with `ignore_comments=true`.
- Chosen option: add weak resident `World` lifetime/handle definitions in `src/host/host-world-fallback.cpp` (game `world.cpp` stays strong runtime owner), parse `--badconn-preset` in `net_mode.cpp`, export it as `MIMITA_BADCONN_PRESET`, activate once in game `mpTick` and emit `network.badconn.preset-applied`, and parse the shared config with `ignore_comments=true`. Also restored missing header includes/forward declarations needed by the shared header fanout (`movement-validation-types.h`, global `WeaponDefinition`, `weapon-execution.h`).
- Falsifiable check: root batch build publishes cold EXE and game DLL with no errors; rebuilt EXE server emits `network.server.joinable` before coordinator list; client `network.badconn.preset-applied` has `loaded=true, applied=true, active=true`; browser UI JOIN reaches the same queue and playable.
- Why this option: minimal authority-preserving fixes; no second world implementation at runtime, no second config parser, no second join path.

# Evidence

- Cold EXE: artifact `2026-12-27T19:28:18.986367Z`, build id `2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec`, executable `.dev/builds/2026-12-27T19-28-18.986367Z/mimita.exe`.
- Game DLL: generation 1670, `build/game/generation-1670/game-g1670.dll`, sha256 `16efd51a70815f1b88ec6b7d57493d4617c594abe11307f639c792ad16df53fd`; build postmortem `.dev/build-timings/game-dll-20261227T205013919682Z-2d03f8.json`. Also published gen1664/1666 earlier for the same path.
- Server-ready gating with rebuilt EXE: run `20261227_193619`, target room `7PL68J6`, `network.server.joinable` present with `ready=true`, `coordinator_room_listed=true`, K join playable. Evidence `docs/evidence/server-notice-join/ready_gating_rebuilt_exe.json` and copied journals under `journals/ready_gating_rebuilt_exe/`.
- Browser JOIN vs K JOIN (same rebuilt EXE, gen1670):
  - Browser UI path run `20261227_212004`: pause -> leave -> confirm -> `serverbrowser_join_4QLUPH7` click -> `network.client.join.queued source=browser`; selection-to-connect 22 ms, selection-to-playable 2111 ms (pre-connect map load 113 ms).
  - K JOIN run `20261227_212052`: selection (`ui.server-notice.activated`) to connect 5 ms, to playable 2254 ms (pre-connect map load 196 ms). Both enter the same shared queue and reach correct server player id 2.
- Badconn: `network.badconn.preset-applied` now records `preset=10/21`, `loaded=true`, `applied=true`, `active=true`, `preset_count=15`. Runs `20261227_211251`, `20261227_211729` show active badconn and effects (playable delayed to ~6.2–6.6 s), but no `network.session.health`/reconnect transition occurred in the 40 s/22 s observation windows. Reconnect/blackout health transition is therefore NOT claimed; this remains the open proof gap.
- Visible run left online: watcher run `20261227_212133`, target run `20261227_212143`, target room `VEXTW2G`, coordinator `http://127.0.0.1:60277`; notice displayed, processes online and left open per `visible_open.json`. Notice lifetime is 30 s; rerun the same helper command for a fresh visible notice.

# Remaining

- Human visual acceptance of K/click notice and timing remains open by request.
- Blackout/reconnect health transition with active badconn is still unproven; actual badconn activation event is proven.
- Discord production delivery remains untested by design (local mock only).
