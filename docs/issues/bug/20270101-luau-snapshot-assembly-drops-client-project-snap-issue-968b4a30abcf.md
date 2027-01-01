# issue-968b4a30abcf: Luau snapshot assembly drops client-project snapshot on interleaved or duplicate chunks

## Human report (verbatim, immutable)

> client-02 in run 20270101_041502 logged luau.snapshot.rejected reason 'luau snapshot content hash mismatch' kind=1 bytes=20860 and luau.snapshot.superseded reason 'newer luau snapshot replaced an incomplete one' kind=2; it never emitted luau.remote_project.received or loaded tdm-client.


## User context

### 2027-01-01T06:30:20.495Z — opencode

<!-- user-context:ctx-df29361481a8 -->
Context: `ctx-df29361481a8`
Source reference: `ses_d3167a75dffebNv4Y5VC1jUm7a:msg_2cff130b20014bnV4Z8z9MHp5j`

```text
Continue the final integrated TDM acceptance. Fix the snapshot delivery defect under issue-968b4a30abcf and evidence truncation under issue-eb1310e3795e. Complete normal UI selection of an authored project map. Run the complete two-client match with default timings, live Luau edits, map switching and reconnects. Capture clips and correlated evidence through the autonomous operator. Keep the unresolved host crash tracked separately.
```

## Assignment

### 2027-01-01T06:33:47.747Z — creator-authoring

Owner: creator-authoring

## Attempt

### 2027-01-01T06:37:08.727Z — creator-authoring

Source: build (build-request-fa91076e6f03:requested)
Hypothesis: Fix issue-968b4a30abcf Luau snapshot per-kind reassembly and issue-eb1310e3795e bounded terminal command evidence for final integrated TDM acceptance
Result: unknown
Files: src/network/multiplayer-tick.cpp, src/devtools/terminal.cpp
Build: build-request-fa91076e6f03 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2027-01-01T06:37:29.129Z — opencode

<!-- user-context:ctx-f79065c965b9 -->
Context: `ctx-f79065c965b9`
Source reference: `ses_d300845a0ffeHODh3Y45zNQO44:msg_2cff7bb09002EVCDf6ld76XaVe`

```text
You are a subagent spawned by another session.
You are the build observer for repository C:\mimita-v9 (Windows PowerShell). Do NOT edit files, do NOT start a build, do NOT run compilers/build.py, do NOT stop processes. Only observe and report.

A root dev-loop whole-game DLL build was queued for approved request `build-request-fa91076e6f03` (requester creator-authoring; build note db8f4f9a2bfe; issue-968b4a30abcf/eb1310e3795e). Wait until that request reaches a terminal state (published/passed or failed/rejected/superseded/expired) or until a new `build/game/current.json` generation is published for it. Poll every ~20-30 seconds using read-only commands such as:
- `python devscripts/dev-loop.py --status`
- reading `build/game/current.json` and the latest `.dev/build-timings/game-dll-*.json` summary
- `python devscripts/agent-coord.py --agent creator-authoring build list --json` or `build show` if available (read-only)
You may use Start-Sleep -Seconds 20 between checks. Keep it bounded (max ~45 minutes). Do not use `--stop-*` or build commands.

When terminal, report concisely:
1. build request ID and build/attempt ID,
2. published game generation and DLL path + SHA-256 if published,
3. status and first compile/link error if failed,
4. postmortem summary path and total_seconds / main cause/suggestion if available,
5. whether `game-generation.ready.postmortem` updated.

Do not claim runtime proof.
```

## Attempt

### 2027-01-01T06:44:16.106Z — creator-authoring

Source: build (build-request-3710527ee571:requested)
Hypothesis: Fix issue-968b4a30abcf Luau snapshot per-kind reassembly and issue-eb1310e3795e bounded terminal command evidence for final integrated TDM acceptance (packet ledger refreshed)
Result: unknown
Files: src/network/multiplayer-tick.cpp, src/devtools/terminal.cpp
Build: build-request-3710527ee571 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2027-01-01T06:44:41.158Z — opencode

<!-- user-context:ctx-a6f927e62105 -->
Context: `ctx-a6f927e62105`
Source reference: `ses_d3001aec4ffeexJXWA6z7J8KxP:msg_2cffe52730013QtUBCbS8AZ33Y`

```text
You are a subagent spawned by another session.
You are the build observer for repository C:\mimita-v9 (Windows PowerShell). Do NOT edit files, do NOT start a build, do NOT run compilers/build.py, do NOT stop processes. Only observe and report.

A root dev-loop whole-game DLL build was queued for approved request `build-request-3710527ee571` (requester creator-authoring; build note c4d937dc936c; issue-968b4a30abcf/eb1310e3795e). The packet ledger was refreshed before this request; another request `build-request-32ad60e39d37` (mimita-continuation) also failed on the same stale codegen gate just before. Wait until `build-request-3710527ee571` reaches a terminal state (published/passed or failed/rejected/superseded/expired), or until its new generation is published. Poll every ~20-30 seconds read-only using `python devscripts/dev-loop.py --status`, `build/game/current.json`, `.dev/build-timings/game-dll-*.json`, and read-only agent-coord build list/show. Keep bounded (max ~55 minutes). Do not use build or stop commands.

When terminal, report concisely:
1. build request ID and build/attempt ID,
2. published generation, DLL path, SHA-256 if published,
3. status and first compile/link error if failed,
4. postmortem summary path and total_seconds / main cause/suggestion,
5. whether game-generation.ready.postmortem updated.
Do not claim runtime proof.
```

## Agent suggestion

### 2027-01-01T07:02:09.757Z — creator-authoring

Build evidence for issue-968b4a30abcf + issue-eb1310e3795e fixes: first request build-request-fa91076e6f03 failed before compile because config/hot-reload/packet-ledger.json was stale (packet_registry_codegen.py check); refreshed ledger check ok. Re-requested build-request-3710527ee571, attempt game-dll-20270101T064429900417Z-2c6589, published generation 1791 (build/game/generation-1791/game-g1791.dll SHA-256 4ec8c0f60c9f1f95d23235c3612ae609777888a28bd394534e2a79ae3be59f95, 6 TUs, exit 0). Postmortem embedded in .dev/build-timings/game-dll-20270101T064429900417Z-2c6589.json: total 99.309 s, compile 63.906 s, link 14.387 s, publish 0.825 s; largest cause compile, slowest TU src/network/multiplayer-tick.cpp 63.416 s (suggestion: inspect top TUs/reduce includes or split TU). Resource sidecar mean host CPU 67.74%, min available memory ~1008 MB; capacity throttled during compile. Runtime proof run in progress.

## Agent suggestion

### 2027-01-01T07:28:18.706Z — creator-authoring

Build evidence: approved request build-request-660fdd872d67, attempt game-dll-20270101T072243256054Z-9ae226 published generation 1792 (build/game/generation-1792/game-g1792.dll SHA-256 897ece2e130652be75c24383ab3ee2f0ba0319343e315eedde33c44238bd04b4), 2 TUs compiled, exit 0. Postmortem .dev/build-timings/game-dll-20270101T072243256054Z-9ae226.json: total 64.133 s, compile 31.649 s, link 11.621 s, publish 2.441 s; main observation resource pressure mean host CPU 85.35% peak 98.4%, min available memory 2374 MB; worker capacity reduced 7->2; suggestion move concurrent builds/tests off critical path or schedule off-peak. Runtime proof in progress.

## Agent suggestion

### 2027-01-01T07:54:23.326Z — plan-parts-live

Gen 1790 late-join snapshot check run 20270101_064043: client-02 received luau.remote_project.received {bytes=21001, script_count=2} at 06:41:32.315Z and loaded attach_tool_script_client + tdm-client at 06:41:32.355/356Z with no luau.snapshot.rejected/superseded or script failures in that single attempt (docs/evidence/luau-tdm/20270101-064043-network-latejoin-verification.json). Final match run 20270101_073909 also loaded both client scripts with zero luau.script.failed/denied and no snapshot rejection. Issue remains open for the intermittent assembly failure; separate hot-swap script-stop defect filed as issue-1540e405a223.

## Resolution

### 2027-01-01T08:19:02.199Z — creator-authoring

Fixed: per-kind byte-coverage Luau snapshot assembly + hash verification; gen 1791 build, runtime proven gen 1793 run 20270101_081122 with 0 rejected/superseded and late-join/reconnect snapshots. Evidence docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md; proof evidence-563e5cadb877.

Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md (integration, proven)

## Agent suggestion

### 2027-01-01T08:19:02.245Z — creator-authoring

Fixed and runtime-proven on pinned generation 1793, run 20270101_081122. Implementation: src/network/multiplayer-tick.cpp now keeps one bounded Luau snapshot assembly per snapshot kind (map<uint8_t, Assembly>) with session/revision/contentHash/total matching, per-kind unique-byte coverage bitmap so interleaved kinds never supersede and duplicates/overlaps cannot complete early, and hash verification retained; Welcome clears assemblies. Spec: docs/specs/networking/networking.md. Build: gen 1791 request build-request-3710527ee571 (attempt game-dll-20270101T064429900417Z-2c6589), carried into gen 1793. Runtime: final default-timing two-client TDM run 20270101_081122 (gen 1793) had luau.snapshot.rejected=0 and luau.snapshot.superseded=0 on both clients; luau.remote_project.received=7 (client-01) and 11 (client-02) including late join, project-map vote/switch, and two client-02 leave/rejoin reconnects; reconnect1 loaded edited hash e3415588... and reconnect2 baseline b0670ca6... on project:creator_tdm_map_proof_v1. Proof record evidence-563e5cadb877 (proven). Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md.
