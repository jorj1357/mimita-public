# Server crash after join: mixed resident layout in one DLL, fixed with a layout signature

Date: 2026-12-10
Issue: `issue-91d829eed477`
Rule: `R-STATE-LAYOUT-ABI-01`
Run: `20261210_223230` (crashes `.dev/crashes/20261210_223230/`)

## Decision record

Problem and evidence: the server died with `ACCESS_VIOLATION` reading `0x0` about 0.3 s after map-ready, four times (server PID 5644 and clients 13860/19712/17104), and the client's reconnect loop followed. Symbolizing the four minidumps shows the true chain: `std::string` copy constructor (`_M_construct<true>`, basic_string.h:621) called from `nlohmann::json` value construction inside `applyEquipIntentFromInput` (the `weapon.equip.accepted` literal). The source string had `_M_data() == nullptr`. No `weapon.equip.*` event exists in the whole run, so this is the first time that log path executed - every equip intent killed the server.

The equip data was not the cause. Disassembly of the exact linked objects in `build/game/objects/7c60d17ffcf193fb` shows `serverGamemodeState().matchMode` compiled at two different offsets in one DLL: `server-packets.o` (`1937e3ed…`, built 17:55:57) uses `0xb50`, `server-npcs.o` (`ce606b87…`, built 18:45:15) uses `0xbb8`. The 0x68 delta is exactly `sizeof(std::vector) 24 + sizeof(std::deque) 80`, the members `pendingKillRewards` and `pendingConfirmedHits` added to `ServerGamemodeState` between build snapshots 17:50 and 18:38. The stale unit read the empty `std::vector<KillRewardRecord>` as a `std::string` and the json copy dereferenced its null data pointer.

Why the stale object survived: `dep_is_stale()` mapped recorded dependencies back through `relative_to(SOURCE_ROOT)`, so a depfile naming an older build snapshot never resolved to the live header and was treated as fresh. The cache-marker fast path additionally validated only the PCH and external dependencies, so a project edit could not invalidate a no-op reuse either.

Options considered: (1) patch the equip log to avoid `matchMode` - rejected, it hides the class and any other resident member read has the same defect; (2) force a full cold rebuild - rejected as a one-off that leaves the silent-stale mechanism in place and costs a full 738-TU build every time; (3) fix dependency-path normalization and the fast-path freshness check, and make a mixed-layout link impossible, chosen because it removes the cause, keeps incremental builds, and turns any recurrence into a loud, traceable failure.

Chosen change: dependency tokens with a `.dev/build-snapshots/<id>/source/` prefix now normalize to the live tree, object freshness uses `st_mtime_ns`, and the marker fast path rejects an object set older than any project `src/`/`include/` input. In the code, `ServerGamemodeState` gained a layout signature parameterized by the calling unit's own `sizeof`/`offsetof`: the single definition carries the owner's numbers in `server-gamemode.cpp`, so a mixed-layout DLL fails to link, and the accessor also verifies the numbers at runtime, emitting `game.state.layout-mismatch` and serving a bounded local instance instead of reading a foreign block. The rule and its good/bad events are recorded in `docs/specs/hotreload/hotness-matrix.md`; the cache decision is in `docs/specs/dev-loop/build-time-observability.md`.

Falsifiable check: publish the DLL and run scenario `server_equip_intent_layout_guard_v1` (join, spawn, drive the local client). The server journal must contain `weapon.equip.accepted`, and must contain no `process.crash`, no `game.state.layout-mismatch`, and no `game.state.schema-mismatch`. The fast checks `devscripts/quality/test_game_build_stale_layout_objects.py` must pass, including the case where a depfile names an older snapshot while the live header is newer.

## Files

- `src/network/server-gamemode.h`
- `src/network/server-gamemode.cpp`
- `src/luau/luau-script-host.cpp`
- `devscripts/game_build_worker.py`
- `devscripts/quality/test_game_build_stale_layout_objects.py` (new)
- `devscripts/scenarios/server_equip_intent_layout_guard_v1.json` (new)
- `devscripts/scenarios/suites/network_join_integrity_v1.json` (new)
- `docs/changelog/2026-12-10/20261210_2355-server-join-layout-mismatch.md`
- `docs/specs/hotreload/hotness-matrix.md`
- `docs/specs/dev-loop/build-time-observability.md`

## Validation and current status

Source and worker checks: `python -m unittest devscripts.quality.test_game_build_stale_layout_objects devscripts.quality.test_game_build_cache_marker_fast_path` passes (11 tests), and `python -m unittest devscripts.quality.test_dev_loop_scenario_contract` passes (14 tests) with the new scenario present. `devscripts/dependency_graph.py --affected src/network/server-gamemode.h` reports 38 affected sources. Build note `02359998337b` was queued and build request `build-request-83fe1836d7db` was filed while another agent's build was already running.

Two build attempts observed after that: `game-dll-20261210T235245456240Z-872f4b` failed in `pre_worker` on a stale packet-ledger codegen gate (peer resealed it six minutes later), and `game-dll-20261210T235952075602Z-101147` reached the compiler and produced **only two warnings from this guard** (`offsetof within non-standard-layout type ... conditionally-supported`), no error, confirming the guard is syntactically sound; that attempt aborted at `src/luau/luau-script-host.cpp:2761` (unrelated `const std::string` to `const char*` in another agent's in-flight edit) and was followed by a second attempt whose cancelled TUs included `server-gamemode.cpp` and `server-packets.cpp`, so neither my TU nor the link has been proven yet.

Shared-tree repair, recorded as required: attempt 101147 could not build the whole game because of `emitEffect(*script, eventName, ...)` in `src/luau/luau-script-host.cpp:2761`, where `emitEffect` takes `const char*` and `finishActorRelease` passes a `const std::string&`. I applied only `eventName.c_str()` at that one call and signalled the owning agent (`luau-sandbox-capabilities`) to adopt the current content; no other Luau code was touched. The two `-Winvalid-offsetof` warnings were also folded into one pragma-guarded `kServerGamemodeStateMatchModeOffset` constant so 38 dependents stay quiet.

**PROVEN on generation 1195.** Build attempt `game-dll-20261211T002421502537Z-5436f8` published generation 1195 (`status=ok`, `compiled=131`, `skipped=608`, `total_seconds=1429.6`). The link ran (`link_seconds=4.083`) and the DLL contains exactly one `kServerGamemodeStateLayoutSignature` instantiation (`_ZN9MimitaNet35kServerGamemodeStateLayoutSignatureE`, section `R`), with no unresolved reference. Both `src/network/server-gamemode.cpp` and `src/network/server-packets.cpp` were compiled in that attempt (translation-unit started/completed events at 00:35:49Z and 00:37:28Z).

The dependency fix is directly visible in the same attempt: eight header dependents were invalidated with the verbatim reason `dependency newer than object: C:\mimita-v9\src\network\server-gamemode.h` — the live-tree path, which the old code could never produce because it stat'ed the frozen snapshot copy instead.

Live proof, scenario `server_equip_intent_layout_guard_v1`, run `20261211_005120`, `pinned_game_generation=1195`, DLL sha256 `44378dbf378e…`:
`verdict=PASS`, `assertions=5`, `execution_complete=True`.
Server journal `logs/2026-12-11/20261211_005120/server-01/events.jsonl` (2587 lines) contains exactly one equip event, and it is the JSON object that used to crash:

```
{"category":"WEAPONS","event":"weapon.equip.accepted","correlation_id":"1",
 "fields":{"equip_serial":1,"mode":"tdm","requested_slot":1,
           "resolved_native_slot":1,"weapon_id":"revolver","weapon_set":29}}
```

`mode=tdm` read correctly through `serverGamemodeState().matchMode` is the offset being right. Counts in that journal: `weapon.equip.accepted=1`, `weapon.equip.rejected=0`, `process.crash=0`, `game.state.layout-mismatch=0`, `game.state.schema-mismatch=0`, `server.actor.spawn_activated=3`. Client journal: `network.client.join.accepted=3`, `network.ice-reconnect.start=0`, `process.crash=0`. Proof task `task-proof-9c216c27e6bf` is recorded as `proven`.

The published generation is now 1195, so the reported crash is fixed for players. Honest residual: only 8 of the 38 `server-gamemode.h` dependents were invalidated by citing that header directly (others were invalidated through `packets.h` or a missing depfile), and `changed_header_fanout` is empty in the manifest; the per-TU reason attribution is therefore partially masked and worth a follow-up, but recompilation of the two network TUs and the correct runtime `mode` value are directly observed.
