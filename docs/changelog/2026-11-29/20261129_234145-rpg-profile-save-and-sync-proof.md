# RPG profile persistence and same-server synchronization proof

## Changes

- Added the host-controlled `rpg_profile_sharing <0|1>` client terminal command in the existing RPG profile command owner. The server remains responsible for host authorization and per-world policy.
- Existing local profile editing and queued save/load commands were exercised without changes.
- The separately authored external-value currency proposal and the host-controlled per-world sharing policy remain as documented in the RPG data-saving specs.

## Evidence

- RPG Goblin on `atdm`, game-DLL generation 913, build `2026-11-29T23:30:59.272025Z:3bda0f53dc32fda4563e1e8670ebc17282e64cbfd64cecc49fffda952dd15bd3`.
- Run `20261129_233437`: `data_profile` edits set gold 10, XP 5, and wooden_sword 1. `data_save` emitted `rpg.profile.save.complete` with success true, revision 3. After changing in-memory gold to 999, `data_load` emitted `rpg.profile.load.complete` with applied true; a subsequent inspect restored gold 10, XP 5, one item type, revision 3. Profile path: `%LOCALAPPDATA%/Mimita/WorldProjects/atdm/profiles/player26576.json`.
- Run `20261129_233759`: two clients connected. Client 02 edited gold 42, XP 7, sync_sword quantity 2 and emitted `rpg.profile.sync.sent` success true, revision 3. Server rejected the upload because sharing was disabled. Attempting `rpg_profile_sharing 1` through the terminal returned `terminal.command.unknown`, exposing the missing terminal registration addressed in the source change above.
- The second test run was stopped through the root dev-loop. Both trial runs used generation 913; the newly added terminal command has not been built or runtime-proven yet.

## Open proof

- Build request `build-request-77adfd3483e3` is proposed and waiting: another agent owns the active build and coordinator resource policy measured 179 MB available RAM and 95.7% CPU at 2026-11-29T23:40:40Z. No compiler was started.
- Rebuild through the approved root dev-loop request, then prove host enablement, server profile application, and receipt by the other client using paired journals.
- The 100-player runtime/capacity requirement remains unproven. Do not infer it from the 100-player game-mode setting or `MAX_PLAYERS`.

## Continuation: accepted-world scoping and sync proof

- Traced generation-918 run `20261130_000419`: the server accepted profile revision 3 for `atdm`, but both clients recorded the applied snapshot under `offline`. `processRpgProfileChunk` was reading `serverGamemodeState().mapId`, which is server-only; client `MultiplayerContext::requiredMapId` already carries the accepted join/map-change identity.
- Updated `docs/specs/data-saving/rpg-world-profile-sync.md` to require using accepted session world identity and rejecting snapshots if it is absent. `src/network/multiplayer-tick.cpp` now scopes snapshots to `ctx.requiredMapId` and emits `rpg.profile.sync.rejected` with `reason_code=missing_session_world` rather than allowing offline fallback.
- The first approved build request failed before compilation because `packet_registry_codegen.py --check` found the existing packet ledger stale. Attempt `game-dll-20261130T000901341750Z-003777` compiled zero TUs in 4.092 seconds. Regenerated the existing ledger/header through `packet_registry_codegen.py`; the check then passed. The generated registry marks `PACKET_PROFILE` as DLL-owned in both directions and has one affected source (`src/network/server.cpp`).
- Retry request `build-request-ebc65768eb42` published generation 919. Attempt `game-dll-20261130T001025830523Z-e31aed`: 23.964 seconds total (16.138 compile, 3.011 link, 0 queue wait), 2 compiled and 656 skipped; mean/peak host CPU 32.67%/52.31%, minimum free memory 3515.8 MB. DLL SHA-256: `f5756a7ea8cbc4bc6dd263ad098c9271eb4207f122fb85aa2ee40089e6c49940`.
- Pinned run `20261130_001110`, RPG Goblin / `atdm`, used EXE build `2026-11-29T23:30:59.272025Z:3bda0f53dc32fda4563e1e8670ebc17282e64cbfd64cecc49fffda952dd15bd3` with game-DLL generation 919. The host enabled `rpg_profile_sharing 1`; client 02 sent revision 3 with gold 42, XP 7, `sync_sword` x2 (75 bytes); server accepted it for world `atdm` with roster 2. Both clients applied player 2/revision 3 under `atdm` (`local_applied=false` on client 01, true on client 02). The run was stopped through root dev-loop. Journals: `logs/2026-11-30/20261130_001110/{server-01,client-01,client-02}/events.jsonl`.
- Local profile restart save/load remains proven by prior run `20261130_000419` with explicit `data_load`; this does not prove automatic startup loading. The external-value currency proposal remains separate and research-only at `docs/specs/data-saving/real-world-value-currency-proposal.md`.
- `MAX_PLAYERS` is already 100 in `src/network/schema/packet-common.h`, but no 100-client run was performed. The 100-client tick, memory, queue/fanout, and profile/position visibility requirements remain unproven; do not infer capacity from the configured limit.

## Continuation: local capacity investigation

- The supported N-client workflow is the root dev-loop primary run with repeated `--start-client --server server-01`; the isolated test-run path supports one additional client. I first invoked `--start-server` while the saved profile was `npc-navigation`, which produced run `20261130_001754` on `funworld3` / sandbox; that was not used for RPG capacity evidence. The exact owned run was stopped through dev-loop after recovering its control daemon.
- Corrected to mode 77 with `--request launch --launch-mode 77`; RPG run `20261130_022021` reached map `atdm`, gamemode `rpg_goblin` / `goblin_test`, one connected player and nine NPCs. Direct observation at `2026-11-30T02:21:53.029Z`–`02:21:55.533Z` (2.504 s): 12 logical CPUs, 15.65 GiB total RAM, available RAM fell from 0.88 to 0.75 GiB. MiMITA server PID 31924 used 87.4% of one logical CPU (7.28% host), private 1348 MiB; client PID 2124 used 116.7% of one logical CPU (9.73% host), private 606 MiB. RobloxPlayerBeta PID 31780 used 165.4% of one logical CPU (13.78% host), private 1695 MiB; owner/workload unknown. Other process attribution and full resource evidence are appended to `issue-ed3ac775283d` and cross-linked from `issue-29115dfd03db`.
- Server journal timing at `2026-11-30T02:21:14.623Z` covered five ticks: mean 310.447 ms, p50 289.652 ms, p95/p99/max 494.767 ms; 5/5 exceeded 100 ms. NPC stage averaged 277.208 ms and peaked at 468.14 ms; snapshot max was 33.508 ms. These are measured alongside low memory headroom, but causation is unknown. Journals: `logs/2026-11-30/20261130_022021/server-01/events.jsonl` and `client-01/events.jsonl`.
- The server was stopped through the root dev-loop after the sample; both MiMITA PIDs exited. The dev-loop later showed an independently approved build request `build-request-b64be6c6a0fb` in progress; it was not started by this RPG task and was left untouched.
- No additional clients were launched because available memory was below 1 GiB during the sample. The host has 15.65 GiB total and the N-client runtime uses full MiMITA clients; a 100-client run remains unsafe and unproven here. A request for a larger-capacity test host is still awaiting the user's answer.

## Validation

- JSON profile contents and runtime save/load events were inspected directly. No build or synthetic test was run for the new terminal registration.

## Continuation: host toggle and upload identity

- The first proposed build request was superseded after generation 916's approved build compiled the exact terminal command source hash. Its postmortem is recorded in issue `issue-29115dfd03db`: 31.69 seconds total, 25.859 seconds compile, 0.946 seconds link, zero queue wait; 3 TUs compiled and 655 skipped. Resource sample: mean CPU 61.94%, peak 84.82%, minimum free memory 3699 MB. The build consumed note `963805578e90`.
- Two-client run `20261129_234512`, RPG Goblin / `atdm`, EXE build `2026-11-29T23:30:59.272025Z:3bda0f53dc32fda4563e1e8670ebc17282e64cbfd64cecc49fffda952dd15bd3`, game-DLL generation 916. Host command `rpg_profile_sharing 1` succeeded and server logged `rpg.profile.sharing.changed` with enabled=true, host_player_id=1. Client 02 edited gold=42, xp=7, sync_sword=2 and emitted `rpg.profile.sync.sent` for revision 3. The server rejected it with `rpg.profile.sync.rejected`, owner_player_id=2, player_id=0 while sharing was enabled. The live run stopped cleanly.
- Updated `rpg-world-profile-sync.md` to require transport-bound identity for profile uploads. The source fix in `src/network/server-packets.cpp` now resolves direct UDP identity by matching the claimed player to its registered join-bound UDP connection ID derived from the packet source endpoint; ICE retains its authenticated transport player. Rejection events now distinguish identity mismatch, invalid chunks, and disabled sharing.
- Build note `6d9f42c9c964` and request `build-request-7e1b9e71f788` cover the new server handler change. The request is proposed because another agent's RocketSim build was active when it was evaluated. The source fix is not built or runtime-proven yet.
- Next: resume the pending request through the coordination approval policy, publish the DLL, rerun the same two-client profile scenario, and inspect server plus both client journals for the same revision. 100-client capacity and restart-level profile equality remain open.

## Continuation: automatic complete-profile publication

- Reused the existing revisioned `PACKET_PROFILE` snapshot path rather than introducing separate gold, XP, and inventory messages. The terminal helper serializes one complete profile revision and retains the existing bounded chunk transport.
- `data_profile gold|xp|playtime|item` now publishes after each successful local test edit when a session player identity is present. A successfully applied `data_load` publishes when the result is consumed by the existing `data_status`/profile command path. Manual `data_profile sync` remains available for explicit refresh. Offline edits remain local.
- Updated `rpg-world-profile-sync.md` to require this publication and preserve host-controlled per-world acceptance.
- This source change has not yet been built or runtime-proven. Required proof: edit a connected player's full profile without calling manual sync, observe server acceptance and another client's apply event, then connect a late client and observe roster catch-up. The 100-client load proof remains open; do not launch full clients at scale on the measured low-memory host.

## Generation 922 runtime proof and late-join diagnosis

- Build request `build-request-ac133697ed07` published generation 922, DLL SHA-256 `9659bd1f0452a97353aea376e2b06c076559d53f1cb8eef12945860df8028ded`. Postmortem: 21.423 s total, 15.535 s compile, 1.117 s link, 0.001 s mean queue, 2 compiled / 656 skipped; mean/peak host CPU 63.77%/78.33%, minimum available memory 2333.8 MiB. No dominant phase; continue watching compile and resource samples. Note `4f8028fd21f5` was consumed.
- Pinned run `20261130_023903`, RPG Goblin / `atdm`, EXE build `2026-11-29T23:30:59.272025Z:3bda0f53dc32fda4563e1e8670ebc17282e64cbfd64cecc49fffda952dd15bd3`, game-DLL generation 922. Host enabled per-world sharing. Client 02 edited gold=42, XP=7, sync_sword=2 without `data_profile sync`; auto-upload events sent complete revisions 1, 2, and 3. Server accepted all three for world `atdm`; client 01 applied all three. Journals: `logs/2026-11-30/20261130_023903/{server-01,client-01,client-02}/events.jsonl`.
- Late-join attempt: client 03 joined as player 3 and received regular authoritative snapshots, but emitted no profile apply event; `data_profile` still showed its own local revision 0. Server source audit found roster seeding only inside the map-ready `!spawned` branch. The same run's duplicate join acceptance changed a newly registered player from `spawned=false` to `spawned=true` before map-ready, skipping profile seeding. Evidence was added to `issue-29115dfd03db`.
- Follow-up source change in `src/network/server-packets.cpp` removes the unconditional spawned=true on an existing-player join. A first join still waiting for map-ready remains unspawned; an already-spawned reconnect preserves true. Build note `4b82d6c70543` is queued. This follow-up is not built or proven yet.
- All four agent-owned processes from run `20261130_023903` were stopped through root dev-loop and confirmed exited. The late-join behavior remains unproven until the follow-up build/runtime check.

## Generation 924: load revisions, late join, and restart reload

- Generation 924 published DLL `build/game/generation-924/game-g924.dll`, SHA-256 `d5ff9b57ec58814bba9b55b0e9375d182d04b438ee78aea9b82486e89c7af5af`. Approved request `build-request-be95a77c7776`, attempt `game-dll-20261130T025934870479Z-8c5f29`; 22.371 seconds total, 2 TUs compiled / 656 skipped, link 2.248 seconds, peak host CPU 91.67%, minimum available memory 3409.4 MB. Build note `7ca88ef602c9`.
- Pinned RPG Goblin / `atdm` run `20261130_030053`: host enabled sharing. Client 02's automatic full snapshots updated gold 42, XP 7, and `sync_sword` x2; after saving revision 3 and changing gold to 999 at revision 4, `data_load` restored the saved values at revision 5. The server accepted revision 5; client 01 applied it, and late client 03 applied player 2/revision 5 after joining. Journals: `logs/2026-11-30/20261130_030053/{server-01,client-01,client-02,client-03}/events.jsonl`.
- Fresh-process reload run `20261130_030312`, same EXE identity and generation 924: after the previous server and clients were stopped, a new RPG Goblin process ran `data_load`. `rpg.profile.load.complete` reported success/applied=true at revision 4; inspect reported gold 42, XP 7, one item type. The persisted file remained revision 3 with gold 42, XP 7, and `sync_sword` x2. This verifies explicit load after process restart; startup auto-load is not claimed. Journals: `logs/2026-11-30/20261130_030312/{server-01,client-01}/events.jsonl`.
- Both runs were stopped through root dev-loop. Final discovery showed no active MiMITA processes. The 100-client runtime, server tick/memory/fanout capacity, position-sync proof, and queued-save behavior under load remain open; no 100-client claim is made.
- The architecture decision is one complete revisioned event for gold, XP, playtime, and items, with bounded packet chunks when necessary. A host must explicitly enable cross-mode sharing for a world.

## 100-client capacity preflight

- At 2026-11-30 03:13:37 UTC, Windows reported 15.65 GiB total memory and 3.07 GiB free. `evidence-watch list --json` reported no MiMITA processes; RobloxPlayerBeta PID 31780 was running. This is a host snapshot, not a gameplay or load sample.
- `docs/workflows/multi-client-dev-testing.md` launches each additional client as a real MiMITA process through the root dev-loop. `--headless` hides the window while the process and journal continue; it is not a lightweight network client. Repository search found no supported lightweight load generator.
- No 100-client attempt was made on this host. It cannot currently provide a credible full-scale capacity measurement; request/obtain a larger-capacity host before the 100-client join, snapshot fanout, position, tick, memory, and queued-save measurements. Evidence and rationale were appended to `issue-29115dfd03db`.
