# issue-90346cebf5f2: Bind Luau trigger bounds to an authored block by stable ID

## Human report (verbatim, immutable)

> i moved it  up aand walked into it then walked into where it used tobe a and nothing spawend how to fix 
> 
> Like how to mkae it so u can do this  like  idk how even u could
> liek spawning an acotr and makign it walk into it maybe


## Attempt

### 2026-12-31T07:33:12.262Z — game-authoring

Source: build (build-request-dbfcf20bf84b:requested)
Hypothesis: Dedicated-server map config snapshot reaches first joiner so both clients apply Luau block updates
Result: unknown
Files: src/network/server-gamemode.cpp
Build: build-request-dbfcf20bf84b generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T07:39:10.543Z — game-authoring

Two-client run 20261231_072414 exposed a host/game ABI drift: generation 1747+ added MovementLadderState fields inside MovementState, which is embedded in ServerPlayer; the resident EXE from 2026-12-27 still reads ServerPlayer at the old offset in HostServerSessionEvents, so every reliable gameplay event got a mismatched eventSessionId (client-02 logged 879 network.reliable.session-mismatch) and dropped map config snapshots (client-02 stayed on rev3; client-01 host was skipped by isHost). Fix: dedicated-server sender now sends map config snapshot to first joiner too (server-gamemode.cpp), and a cold EXE rebuild is required so host and game DLL agree on ServerPlayer layout. Evidence: run 20261231_072414 server-01/client-01/client-02 events.jsonl; build 1735 had 0 mismatches, 1747 had 46.

## Attempt

### 2026-12-31T07:39:16.735Z — game-authoring

Source: build (build-request-043d06668ac3:requested)
Hypothesis: Cold EXE + game DLL rebuild to realign ServerPlayer layout (MovementLadderState) with resident HostServerSessionEvents and include dedicated-server map config snapshot recipient fix; refreshes packet ledger
Result: unknown
Files: src/network/server-gamemode.cpp, src/physics/movement/movement-types.h, src/host/generated/packet-registry-v1.h
Build: build-request-043d06668ac3 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T07:42:10.747Z — game-authoring

Play Test generation 1750: luau_runtime_block_bound_trigger_v1 run 20261231_071619 PASS 29/29 (project game_authoring_luau_blocks_e): world.get_block/read, negative rejects block_not_found/opacity_out_of_range/unknown_property:bogus_property, trigger.add bound, binding.updated after move/resize to [25,6,2], touch_new at [26.80,2.125,2.31], red highlight, actor.spawn id100, touch/leave, black restore, world.delete binding.missing active=false, script reload trigger.removed + overlay_released + reloaded_probe, client authority denial, no crash. Screenshots 1978-region_old_inactive.png, 3527-region_red_highlight.png, 4134-region_black_restored.png. Two-client proof pending cold EXE realignment because gen1750 resident EXE layout drifted from DLL (reliable session mismatches dropped map config snapshots).

## Agent suggestion

### 2026-12-31T07:43:38.157Z — game-authoring

Batch build 20261231_074016: cold EXE succeeded (artifact 2026-12-31T07:40:12.041170Z, SHA d0284707..., host_host-server-session-events.o rebuilt 02:39:45 local with current ServerPlayer layout); game DLL failed changed_source_preflight on precedence error in dedicatedServerCommandLine (bool != nullptr). Fixed with explicit strstr != nullptr operands; new build request queued.

## Attempt

### 2026-12-31T07:43:38.802Z — game-authoring

Source: build (build-request-4a5a5cf97f64:requested)
Hypothesis: Compile fix for dedicatedServerCommandLine precedence; cold EXE already published 2026-12-31T07:40:12Z with realigned ServerPlayer layout
Result: unknown
Files: src/network/server-gamemode.cpp
Build: build-request-4a5a5cf97f64 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T07:44:02.748Z — game-authoring

Source: build (build-request-043d06668ac3:superseded)
Hypothesis: build build-request-043d06668ac3 reached superseded
Result: blocked
Build: build-request-043d06668ac3 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-31T08:04:58.712Z — game-authoring

Final generation 1752: Play Test run 20261231_080230 PASS 29/29 project game_authoring_luau_blocks_h; two-client isolated run 20261231_080134 errors=[] both clients applied config revisions [3,4,5], occupancy 1->2->1->0 (red rev4 tick750, still red after first leave tick1595, black rev5 tick1746), old-location 0 touches, actor spawn id100 + remove, client-02 authority denial, reload trigger.removed+overlay_released+script.reloaded, no ghost touch, 0 reliable session mismatches, 0 deaths, 8 screenshots. Evidence doc docs/evidence/luau-blocks/20261231-071619-playtest-and-two-client.md.
