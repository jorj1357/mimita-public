# Actionable public-server notice, K/click join, ready gating, and proof

- Agent: impl-5d4d90ca
- Issue: issue-5d4d90ca6366
- Branch/checkout: `C:\mimita-v9` shared checkout; preserved unrelated working-tree edits and processes.
- Status: source implemented; game generations 1653, 1654, 1655, 1661, and 1663 published; real isolated K/click joins proven on generations 1655 and 1663. Cold EXE rebuild remains blocked by unrelated `World` symbols; the new `network.server.joinable` event therefore is source-only until a cold EXE publishes.

# Decision record

## Change: One shared notice/browser join queue over the existing coordinator/ICE path

- Problem and observed evidence: the public-server notice built a JOIN callback and then called `pushImportant` without the action, so neither click nor K could join. K was checked outside the chat/terminal/editor guards and conflicted with update-prompt K dismiss. The host/agent key-dispatch path in `game-input-module.cpp` had a second keyboard owner that skipped the notice action. Coordinator `/ice/host` advertised rooms before listener readiness, did not check full/version before SDP exchange, and announced Discord before readiness. The 150 ms/duplicate-accept isolated test showed repeated `JoinAccept` packets resetting mapped/spawned state, and snapshot-first spawn ordering left `client.actor.spawn_packet_applied` unobserved even though the client was playable.
- Options considered: (A) add a second direct/notice join transport — rejected because remote servers still require coordinator/ICE and it duplicates authority; (B) only pass the existing callback to `pushImportant` — rejected because K scope, dedupe, own-server direct routing, stale/full/version feedback, and events remain wrong; (C) reserve K globally before text owners — rejected because chat/terminal/editor typing must keep K; (D) reject on build_id/run_id mismatch — rejected by networking.md because those are non-blocking diagnostics; (E) require a cold EXE for all proof — rejected for this slice because the unrelated cold link is broken; existing EXE registration plus observed coordinator `/list` readiness was used while the new ready event stays source-only pending a cold build.
- Chosen option: keep one pending-connect and coordinator/ICE join path. Add `notice_id`/`join_request_id` correlation, semantic JOIN action IDs and hotkeys, a single `queueServerJoin` used by browser/notice/password resume, scoped K priority on both keyboard dispatch paths, ready-gated coordinator listing, early full/protocol checks, specific rejection feedback, duplicate-accept/spawn-state guards, snapshot-first playable emission, and local coordinator/webhook contract tests. Discord posts only on ready with opt-in dedupe and optional role allowed_mentions.
- Why this option: it reuses the existing authoritative server and client packet path, avoids a second connection owner, preserves text input, gives immediate K dispatch, and makes notice joins structurally identical to browser joins after selection.
- Falsifiable check: paired client/server journals show display, activation, connect, server registration, map readiness, spawn/playable and fingerprint correlation; K/click-to-connect <=50 ms; impaired runs pass; mutations fail at named assertions. Checked in `docs/evidence/server-notice-join/` and pinned runs below.
- Specification decision: `docs/specs/networking/networking.md` R-NET-JOIN-NOTICE-01 and Decision 2026-12-27 (`ctx-ccad8e0d014d`, issue-5d4d90ca6366).

# Files changed

- `coordinator-server/server.js`: ready-gated ICE rooms, auto-ready on authorized host poll, `/api/coordinator/ice/ready`, full/protocol checks in begin-join, ready-only deduped Discord announcement, optional validated role mention with explicit allowed_mentions, local test fault hooks.
- `src/network/server-browser.h/.cpp`: protocol/content metadata, `notice_id`, current-code intersection, withdrawal collection, own-room suppression, browser snapshot event, richer announcement timing fields.
- `src/network/coordinator-client.h/.cpp`: protocol/content registration fields, `coordinatorIceReady`, readiness/protocol parsing, protocol version in begin-join.
- `src/network/server-ice.cpp`, `src/network/server.cpp`: send protocol metadata, publish ready only after listener publication, emit `network.server.joinable`, weak fallback symbol for resident coordinator copy.
- `src/network/server-packets.cpp`: actual `network.server.player.registered` event with player/room/map/token fingerprint; test mutation suppression hook.
- `src/notifications/notifications.h/.cpp`: action id/hotkey/notice_id, instant important action API, visible-action activation, display/activation/withdrawal events, notice removal.
- `src/input/input-commands.cpp`, `src/game/game-input-module.cpp`: scoped K join priority on both key dispatch paths before update prompt, after terminal/chat/text/editor guards.
- `src/engine/engine-tick.cpp`: concise instant notice with attached JOIN callback, full/incompatible notices, withdrawal handling, dedupe/mutation hooks.
- `src/engine/engine-tick-state.cpp`: join request/notice/source propagation, dispatch delay, progress notice with Cancel, map timing fields, shared pending dispatch.
- `src/gui/gui-main.h/.cpp`, `src/gui/menus/online-menu.h/.cpp`: shared `queueServerJoin`, own-server direct route, browser map metadata, password-request resume, cancellation.
- `src/network/multiplayer-context.h`, `src/network/multiplayer-tick.cpp`, `src/network/multiplayer-packets.cpp`, `src/engine/engine-tick-net.cpp`: join correlation fields, token fingerprint, skip redundant lookup for listing joins, immediate terminal begin-join errors, duplicate accept guards, snapshot-first spawn playable event, disconnect cleanup, map fetch/load split fields.
- `src/host/host-coordinator-fallback.cpp`: weak declaration for the resident fallback copy of `coordinatorIceReady`.
- `config/networkingconfig.json`: test presets 17 (50 ms), 18 (150 ms), 19 (jitter).
- `devscripts/dev_loop/parallel_test_runs.py`, `devscripts/dev-profiles/server-notice-watch*.json`, `devscripts/server-notice-join-test.py`, `devscripts/quality/test_coordinator_server_announce.py`: isolated real-client fixture, badconn profile field, local coordinator/Discord mock tests.
- `docs/specs/networking/networking.md`, `docs/evidence/server-notice-join/*`.

# Build and proof identity

- Pinned EXE: `2026-12-27T06:05:07.267768Z:cb0d3a91af7273127daf7adcb7d7e1b53e8d716b874e1aa90945eb2d65c0e37e` (existing cold EXE; cold rebuild blocked by unrelated World symbols in `build\obj-debug\network_server.o`).
- Game generations: 1653 (initial notice/join implementation), 1654 (rejection feedback), 1655 (K on host/agent dispatch), 1661 (duplicate JoinAccept guard via shared snapshot), 1663 (snapshot-first playable event; final proof generation, DLL `build\game\generation-1663\game-g1663.dll`, sha256 `05aafc90880a76b44ffb047c1aa83208800d7789359bb74499ec2b0cc6c8484b`).
- Build postmortems inspected: `.dev/build-timings/game-dll-20261227T171957309775Z-df5f8d.json`, `...173415235054Z-742858.json`, `...173953506543Z-60eea5.json`, `...182449400674Z-3017d7.json`, `...185006631824Z-3319cc.json`; repeated failures were unrelated shared-tree codegen/include/link changes and are recorded in issue/coordination, not hidden.
- Final pinned runs (generation 1663): healthy key `20261227_185929`, healthy click `20261227_190105`, 50 ms `20261227_185642`, 150 ms `20261227_185544`, jitter `20261227_185734`, loss `20261227_185820`, reorder `20261227_185853`; coordinator outage `20261227_182730`. Exact client/server journals are copied under `docs/evidence/server-notice-join/journals/<label>/` and full results in `docs/evidence/server-notice-join/summary.json`.

# Measurements (n=7 final-generation profile runs)

- Discovery to displayed notice ms: min 356, median 1732, max 2734 (under 3000 ms poll + frame bound).
- Notice display delay ms: min 9, median 15, max 51.
- K/click to `network.client.connect.requested` ms: min 2, median 5, max 9 (<=50 ms gate).
- K/click to `network.client.join.playable` ms: min 1938, median 2888, max 4165; all include map preload and ICE/join.
- Pre-connect map load ms: min 173, median 223, max 332; map fetch 0 (local assets). Connection handshake excluding pre-connect map ms: min 1395, median 1511, max 3049.
- Healthy generation-1655 baseline timings: K-to-playable 1059, 1388, 1860 ms; click 1490, 1567 ms. Browser joins call the same `queueServerJoin` after selection; a separate browser-UI timing run was not completed, so parity is structural + K-to-connect measured rather than a separately timed browser click.

# Tests and mutations

- Healthy K (3x gen1655 + 1x gen1663) and click (2x gen1655 + 1x gen1663): all passed; same notice/room/join_request_id, server player id 2, matching token fingerprint, map ready, spawn/playable.
- Impaired profile runs on gen1663: 50 ms, 150 ms, jitter, 10-15% loss, reorder all passed; 150 ms initially failed before the duplicate-accept/snapshot-first fixes and passed after.
- Coordinator outage: join after display failed with `network.client.join.failed` reason `coordinator_unreachable`, actionable message `Coordinator unreachable` (run `20261227_182730`).
- Coordinator contract local test: ready-not-listed, unready begin-join reject, ready listed, Discord once/role/allowed_mentions, dedupe, full reject, incompatible-version reject, disabled opt-in no post. Mutations `premature_advertise`, `duplicate_discord`, `skip_full_check`, `skip_version_check` each failed as intended: `docs/evidence/server-notice-join/coordinator_{normal,mut_*}.json`.
- Game mutations: `drop_callback` failed at displayed action, `swap_room` failed `activation selected wrong room`, `duplicate_notice` failed duplicate displayed count=2, `omit_player_registered` failed waiting for server acceptance proof, `omit_playable_event` failed waiting for playable. Results: `docs/evidence/server-notice-join/mutation_*.json`.
- Blackout/reconnect: profile/hot `badconn 10` runs did not show observable `badconn` counters or health transitions in the captured window; no reconnect proof is claimed. This remains a test-capability gap separate from the notice join.

# Remaining blockers / human acceptance

- Cold EXE rebuild is blocked by unrelated `World` constructor/destructor link symbols; therefore server.cpp/server-ice.cpp new `network.server.joinable` event and `/ice/ready` call are not runtime-exercised in the old EXE. Runtime proof used existing `network.room.registered` + observed coordinator `/list` readiness + `network.server.player.registered` in the new game DLL.
- Discord was tested only with a local mock; no production webhook or role message was sent.
- Browser UI timing baseline and blackout/reconnect counters need one follow-up isolated run/harness check.
- Human acceptance of visual notice/click feel and production deployment remains open; do not close the issue from build success alone.
