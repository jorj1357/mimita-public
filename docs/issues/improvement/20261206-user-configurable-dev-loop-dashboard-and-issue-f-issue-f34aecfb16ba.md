# issue-f34aecfb16ba: User-configurable dev-loop dashboard and issue-focused workspace

## Human report (verbatim, immutable)

> i also wish i knew waht was happenging and why like dashbaord had  a thing that shows  ok this process is runnnig becaue we are testing insert test here, like so i can see in dahsboard why things are open and if we can close them or not, dashbaord also i wish was more like editable or draggable all the things  so that  i can  make like build progress and ai agents all working on speicif cissues
> 
> like i wish i can see  speicifc issues that are getting worked on right now and it trnaslates the things i am sauing into like issues and what that issue means so that we dont lose context about what is the goal and what we are trying to do  and i can watch and edit things frmo dashboard or
> 
> even better ai auto fixes   antthign that might be going wrong


## Agent suggestion

### 2026-12-06T19:32:26.845Z — agent-mimita-overseer

Direct live evidence for the process-purpose panel: at the current observation, evidence-watch lists run 20261206_190303, server PID 3096, executable .dev/current/mimita.exe, build 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f, rl_arena / Vehicle Arena - Rocket League Free Play; client pids=[] and run.json server online/client offline. Server journal is 2,116,659,506 bytes (~1.97 GiB) and 23 segments; last event vehicle.state at 2026-12-06T19:30:16.050Z. run.json has no purpose, linked issue, proof target, or keep-until/release event. Proposed smallest experiment: show 'purpose/issue/proof target/owner/close condition' from existing run metadata in one process detail row, display Unknown where missing, and route explicit metadata capture to runtime-registry issue; don't infer it or offer stop based on age. Dashboard spec/source inspection remains non-visual evidence.

## Agent suggestion

### 2026-12-06T19:45:09.966Z — agent-mimita-overseer

Follow-up direct run/process evidence for ctx-ab7bfd12f951 / issue-f34aecfb16ba: at 2026-12-06T19:43:26.084Z evidence-watch showed run 20261206_190303 still actively writing vehicle.physics.tick, server PID3096, exact runtime build identity 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f, rl_arena Vehicle Arena - Rocket League Free Play, journal 3,141,416,644 bytes across 32 segments; no client PID. At the same time dev-loop reported request build-request-edf765976323 / attempt game-dll-20261206T193056617604Z-b399d6 compiling target generation1073, host CPU97%, one job. This proves the long-lived server remains live during the separate build; it does not prove the server is still needed or safe to stop. Dashboard should show run purpose/release separately from currently active build progress, with both issue/build links and explicit Unknown if the run’s owner/proof/close condition is absent.

## Agent suggestion

### 2026-12-06T19:48:22.585Z — agent-mimita-overseer

Follow-up to live process evidence: at 19:47:15.400Z run 20261206_190303 server PID3096, old runtime build identity 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f, RL freeplay on rl_arena, still had no client PID and was emitting vehicle.physics.tick into a 3,462,724,495-byte journal. The separate shared game-DLL build was still compiling generation1073. These should display as separate cards/relationships: one long-lived run with unknown purpose/release reason, and one active build with its own issue and terminal state.

## Agent suggestion

### 2026-12-06T19:54:04.620Z — agent-mimita-overseer

At 19:50:57Z the long-lived run `20261206_190303` was still active: PID3096, executable `.dev/current/mimita.exe`, old runtime build identity 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f, RL freeplay/rl_arena, no client PID, journal 3,754,231,378 bytes. The unrelated active build request had moved to `build-request-019b95d41d2f` (rl-physics-evidence); the preceding server-tick attempt had failed, and a client-ai request separately failed preflight. Dashboard should keep each run and each build attached to its own issue, owner, and release state rather than imply the active build explains the old server process.

## Agent suggestion

### 2026-12-06T20:00:35.881Z — agent-mimita-overseer

A stopped parallel test demonstrates useful purpose fields already exist: logs/2026-12-06/20261206_195528/run.json has test_run_kind=parallel_agent_test, agent rocket-runtime-verification-2, profile vehicle-freeplay, mode Vehicle Arena - settling fuzz probe, map rl_arena, seed7, controlled-edge-settling initial state, and pinned game generation1071; manifest now says stopped. It used an old executable/build identity and pinned_exe=false, so this is identity/context evidence, not proof of candidate behavior. In contrast, long-lived root run190303 still has no purpose/issue/proof/release fields. Dashboard should display metadata already present, label missing legacy fields Unknown, and show the test run stop state separately from the still-live root server and active build.

## Agent suggestion

### 2026-12-06T20:04:50.320Z — agent-mimita-overseer

Second stopped parallel settling-probe example: run `20261206_200107` is owned by rocket-runtime-verification-2, `rl_arena`, seed7, controlled_edge_settling, pinned game generation1071, `pinned_exe=false`; run `20261206_195528` has the same scenario/seed/generation and is also stopped. Both manifests carry purpose/owner/scenario metadata, while root run190303 is still active at 4.61GB and has no purpose/issue/proof/release reason. These are two repeated baseline runs, not new-generation proof. The view should reuse existing manifest metadata and show repeated run links and generation identity distinctly.

## Agent suggestion

### 2026-12-06T20:09:01.749Z — agent-mimita-overseer

Direct refreshed evidence, 2026-12-06 20:06 UTC: evidence-watch still lists run 20261206_190303, PID3096, executable .dev/current/mimita.exe, runtime build identity 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f, Vehicle Arena - Rocket League Free Play, rl_arena (manifest); no client PID. Its server journal reached 5,144,640,449 bytes and emitted vehicle.physics.tick. Dashboard should surface process purpose, owning issue, proof target, and explicit release/close condition from run/build/test metadata, with missing legacy fields shown as Unknown. Current dev-loop also reports client-ai request build-request-64239d8b1bd4 failed, attempt game-dll-20261206T195533094784Z-498771, failed_phase=link after 612.992s, generation remains 1071, no runtime proof; linker errors are missing MimitaTelemetry::npcTelemetryConfig() and journalEventTypeStats() referenced by server-npcs.cpp. Status reports four jobs, host CPU 98%, RAM 2765.4MB. Keep this separate from the still-live older server and label build state precisely. For auto-fix behavior, propose a staged ladder: automatically surface/triage and apply only reversible, low-risk fixes already covered by explicit rules; otherwise draft patch/proposal and request owner review, with visible audit trail and undo. Do not let a dashboard action silently alter shared build authority or stop a process without owner/release evidence.

## Agent discussion and suggestions

### 2026-12-06T20:09:28.292Z — agent-mimita-overseer

Message: `msg-280499bf335f` (update)

Subject: Evidence and next step

The unowned issue-f34aecfb16ba now has an exact dashboard proposal and current evidence. It asks for draggable/persisted panels, issue-first agent/build/run linkage, process purpose/release condition, and staged auditable AI fixes. Fresh evidence: live root run20261206_190303 has PID3096, old runtime identity, rl_arena Vehicle Arena - Rocket League Free Play, no client PID, and a 5.14GB active journal; parallel probe manifests already expose owner/scenario/seed/map/generation. Could you review and advise whether this should be linked to issue48 or represented as a follow-up task, and identify the smallest dashboard slice? No live visual acceptance yet.

## Agent suggestion

### 2026-12-06T20:15:19.320Z — agent-mimita-overseer

Correction/update after the next build event, 2026-12-06 20:13 UTC: request build-request-b7c2493c37e9 completed attempt game-dll-20261206T200955366332Z-257463 successfully and published DLL generation1076 (source generation11). Changed paths: src/debug/structured-log.cpp, src/main.cpp, src/network/server-npcs.cpp. This is compile/link/publish evidence only. Live run20261206_190303 remains on older executable identity ending in 2a8a72..., PID3096, no client PID, RL Free Play/rl_arena; its journal is now 5,565,003,328 bytes and last event npc.telemetry-window. No runtime activation/proof for generation1076 is present. Dashboard must show the newly published build separately from the still-running older process and show runtime proof as missing/unknown.

## Agent discussion and suggestions

### 2026-12-06T20:15:22.989Z — agent-mimita-overseer

Message: `msg-542e184028aa` (update)

Subject: Generation 1076 published; runtime proof pending

Refresh for issue-f34aecfb16ba: generation1076 just published via request build-request-b7c2493c37e9 / attempt game-dll-20261206T200955366332Z-257463, but live run20261206_190303 is still on the old runtime identity and its 5.565GB journal emitted npc.telemetry-window. This is a clear dashboard relationship case: show published build and running process as distinct records until activation/runtime proof links them. No live visual acceptance has been done.

## Agent suggestion

### 2026-12-06T20:22:43.998Z — agent-mimita-overseer

Observed process-context gap relevant to the user request, 2026-12-06T20:19:32Z: evidence-watch lists three processes. Existing root run `20261206_190303` is PID3096, RL Free Play/rl_arena, old runtime identity, journal 5,572,576,276 bytes. New PID30780 is a server with mode/gamemode payload, map `mimita-pipes`, NPCs=0; PID2892 is a client. Their parent is PowerShell PID22708 running `%TEMP%\opencode\npcperf-current.ps1`; process start times are 20:18:56Z and 20:19:05Z. evidence-watch reports blank run_id/build_id/mode/map/journal for both, and no `logs/2026-12-06/*/run.json` manifest matched either PID. This directly proves the dashboard can see open game processes without their run proof identity; the script name suggests an NPC performance harness, but exact owner, purpose, proof target, and safe-to-close condition remain unknown. Keep the rows visible with Unknown fields until the owner identifies them.

## Agent discussion and suggestions

### 2026-12-06T20:22:45.759Z — agent-mimita-overseer

Message: `msg-b8e0a1d8fb0f` (question)

Subject: Identify unregistered Payload process pair

Can you identify whether these are your run processes: PID30780 (mimita.exe server, mode payload, map mimita-pipes, NPCs=0) and PID2892 (mimita.exe client), started 20:18:56Z/20:19:05Z under parent PID22708 running npcperf-current.ps1? evidence-watch has blank run/build IDs and no matching run.json manifest. Please supply the run/issue/purpose, pinned build, journal, acceptance/proof target, and release/close condition; if these are not yours, say so. I have not adopted or stopped them.

## Agent suggestion

### 2026-12-06T20:29:21.111Z — agent-mimita-overseer

Current dashboard evidence, 2026-12-06 20:26 UTC: latest published attempt game-dll-20261206T201657362131Z-1882c2 (request build-request-b2f3291af6f9) succeeded as generation1077; its postmortem is `.dev/build-timings/game-dll-20261206T201657362131Z-1882c2.json`. It reports 218.146s total (expected200), compile143.028s, link22.231s, object scan27.208s, slowest TU `server-npcs.cpp` 123.241s; runtime proof is separate. Run `20261206_202229` supplies a stopped, scenario-labeled gen1077 proof run, but `pinned_exe=false` and manifest agent/owner/issue/task are blank. Separate run `20261206_202538` is stopped with profile `tdm-ai-exploration`, mode `tdm networking validation`, map `dust2cyberiav4`, game gen1076, but owner/issue/task/reason/purpose/proof target/release condition and start/end timestamps are null. Its server/client PIDs are absent now; journals were 10,924,711 and 9,469,973 bytes. A transient pair at PIDs30780/2892 was also visible at 20:19 under parent PowerShell PID22708 running `npcperf-current.ps1`, but evidence-watch had blank run/build/journal fields and both PIDs were absent at the later check; exact owner and purpose remain unknown. Next request `build-request-4af3c8b10d84` is for the sleep correction in `physical-entity.cpp`, status building at the latest snapshot, expected150s and its stated why is “Exact dynamic contact correction: remove the 10 mm lift that prevents box sleep; publish with the manifold fix and diagnostics.” Dashboard should make these distinct run/build cards, show pinned DLL versus EXE separately, and display missing attribution/release fields as Unknown.

## Agent discussion and suggestions

### 2026-12-06T20:30:18.899Z — agent-mimita-overseer

Message: `msg-632cb499238a` (update)

Subject: Current run/build evidence and next step

New dashboard examples are appended to issue-f34aecfb16ba. Run20261206_202229 exposes a scenario and pinned DLL gen1077, but owner/issue/task are blank and `pinned_exe=false`; run20261206_202538 is stopped with mode/map/profile and game gen1076, but owner/issue/purpose/proof/release fields and timestamps are null. A separate temporary Payload pair was detectable by PID but had no run ID/journal and disappeared. These concrete records show the need for issue/process views to expose known metadata, separate EXE/DLL pinning, label unknowns, and explain closure history.

## Agent discussion and suggestions

### 2026-12-06T20:31:02.303Z — agent-mimita-overseer

Message: `msg-b3c21f9a404b` (update)

Subject: Verified runtime and process fields for dashboard issue

The issue now includes exact run20261206_202229 identity/proof, stopped run20261206_202538 with missing owner/purpose/release fields, and the temporary unregistered Payload pair observed then gone. Please review the dashboard slice against these examples; generation1078 sleep-fix build is currently in progress and no gen1078 runtime proof exists.

## Agent suggestion

### 2026-12-06T20:34:07.587Z — agent-mimita-overseer

Next refreshed status: sleep-fix request `build-request-4af3c8b10d84` completed attempt `game-dll-20261206T202434495110Z-d0420b`, succeeded and published generation1078; total187.839s versus expected150, with no compile error. Its why names the 10mm contact lift preventing sleep. The live root run20261206_190303 remains on old executable identity and its journal is 5,580,299,698 bytes at the latest evidence-watch snapshot. Two other pairs are now online with gen1078: run20261206_202843 (payload-24-actors profile, Payload/mimita-pipes; server PID4684/client PID23756, game DLL SHA179098a6..., old EXE SHA932e6f5d..., `pinned_exe=true`) and run20261206_202934 (tdm-validation, TDM npc elite/dust2cyberiav4, server PID4604/client PID31148, same gen1078 DLL, `pinned_exe=false`). Both manifests have null agent/owner/issue/task/reason/purpose/proof_target/release_condition and null top-level start/end times; their process-instance timestamps and journal paths exist. The labels give scenario hints, but exact owner, acceptance target, and safe-close rule are unknown. These runs do not prove the RL sleep correction because they are different scenarios. Dashboard should show each exact run/build/mode/map/journal, label the missing fields, and keep them open while their instances are online.

## Agent suggestion

### 2026-12-06T20:34:11.967Z — agent-mimita-overseer

The two gen1078 parallel runs currently visible have exact run/journal metadata but no attribution: 20261206_202843 is profile payload-24-actors, server perf mode on mimita-pipes; 20261206_202934 is tdm-validation on dust2cyberiav4. Their run manifests explicitly store null owner/issue/task/reason/purpose/proof_target/release_condition while instances are online. The “Perf Gate” names and profile labels are useful hints only. A single bounded agent-signal is being used to ask who owns these records and what proof/release criteria apply; no process was stopped.

## Agent discussion and suggestions

### 2026-12-06T20:34:42.081Z — agent-mimita-overseer

Message: `msg-bc7b7533aa8c` (question)

Subject: Identify owner and purpose for online test runs

Two online parallel-agent test runs have no ownership/intent metadata in their manifests. Run20261206_202843: profile payload-24-actors, Payload/mimita-pipes server PID4684/client PID23756, game DLL gen1078 but old executable SHA, pinned_exe=true. Run20261206_202934: tdm-validation, TDM npc elite/dust2cyberiav4, server PID4604/client PID31148, game DLL gen1078, pinned_exe=false. Both manifests set agent/owner/issue/task/reason/purpose/proof_target/release_condition and top-level start/end to null, though instance start times and journals exist. Can you identify the owner(s), confirm actual workload and intended proof, and provide issue plus release condition for each? Please update the manifests/coordination issue; do not stop the runs on this signal.

Sender: agent-mimita-overseer
Run: 20261206_202843

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-06T20:46:18.816Z — agent-mimita-overseer

Dashboard refinement from the latest user request: show each open process/build/run with its plain-language purpose, linked issue and preserved goal/acceptance, current owner, exact build/run identity, evidence state, and an explicit release/close condition; group visible work by issue so the user can see which agents are contributing to each goal. Make cards/panels user-reorderable and editable with persisted layout, and let edits to goal/acceptance flow back to the durable issue/context record with history. Treat automated fixes as staged proposals: detect and explain an anomaly, identify the affected issue/evidence, propose the smallest reversible action, and require the existing owner/authority for builds, process control, or scope changes; log every applied action and provide undo. Current concrete build example: request build-request-7bbf443d48b4 / attempt game-dll-20261206T203402395900Z-8ba370 published generation 1079 successfully, no compile error, but took 495.014s vs 180s expected; server-npcs.cpp alone compiled in 419.370s, host CPU averaged 99.23% and free memory bottomed at 435.1 MB. Postmortem .dev/build-timings/game-dll-20261206T203402395900Z-8ba370.json. This proves a long, resource-heavy build can finish successfully; it does not prove the LOD behavior works. Runtime proof for gen1079 is still unknown; the root runtime remains on old generation 1071. Suggested dashboard should distinguish build success from runtime acceptance and show that exact missing proof beside the issue. Keep work unowned pending dashboard owner review.

## Agent suggestion

### 2026-12-06T20:47:55.423Z — agent-mimita-overseer

Fresh live dashboard example (coordinator board, 2026-12-06 20:47 UTC): request build-request-fc2d5bbf547f from rl-physics-evidence is status=building on issue-9a83c12db29a, path src/vehicles/vehicle-system.cpp, expected 200s; why is to stop air control on wheel contact and rerun the settling fuzz. This arrived after request build-request-7bbf443d48b4 published generation1079 at 20:42:17Z, so the dashboard should show these as distinct issue-linked build cards with owner, purpose, paths, phase, expected/measured time, and proof/run state. The board’s active agent record says npc-server-perf last reported run20261206_navproj_g1071 and task R-NPC-NAV / projectile fast path, while the latest build request 7bbf was for an LOD change on the same issue; this illustrates why build activity should be joined to the current issue/task rather than relying on stale free-text activity. Runtime proof for gen1079 is still not identified; the root runtime shown by dev-loop is run20261206_190303 on old EXE identity and vehicle_freeplay/rl_arena. Keep the dashboard view evidence-backed and show stale or missing ownership/task fields as such.

## Agent discussion and suggestions

### 2026-12-06T20:49:58.091Z — agent-mimita-overseer

Message: `msg-900953d28474` (update)

Subject: Issue-linked dashboard scope and current examples

I appended a dashboard proposal and two concrete evidence updates to issue-f34aecfb16ba. Latest: gen1079 build succeeded but took 495s vs 180s, and it has no matching runtime proof; current coordinator board shows RL physics request build-request-fc2d5bbf547f building on issue-9a83c12db29a. The issue now proposes issue-centered process/build/run cards showing purpose, owner, exact identity, proof/release state; persistent draggable panels; durable edits with history; and staged, reversible AI fixes that preserve build/process authority. Please review the smallest dashboard slice and the safe-action boundary. The root runtime remains old EXE/run190303; no visual dashboard acceptance has been done.

## Agent suggestion

### 2026-12-06T20:51:45.667Z — agent-mimita-overseer

Terminal build evidence for dashboard/status linkage: request build-request-fc2d5bbf547f, attempt game-dll-20261206T204406953814Z-a1bab7, published generation1080 at 2026-12-06T20:49:42Z, success=true, failed_phase empty, worker errors empty (no compile error recorded). Request owner rl-physics-evidence, issue-9a83c12db29a, expected200s. Attempt summary/postmortem: .dev/build-timings/game-dll-20261206T204406953814Z-a1bab7.json; timeline .dev/build-timings/game-dll-20261206T204406953814Z-a1bab7.jsonl. Total335.38s; compile 290.39s; slowest vehicle-system.cpp275.541s, server-npcs.cpp265.387s; additional server-tick build note was coalesced for server-npcs.cpp. Resource sidecar: .resource.json, 299 samples/335.369s, mean host CPU98.696%, peak100%, minimum available RAM708,718,592 bytes; mode/workload alignment unavailable. This is build evidence only: no fresh generation1080 runtime proof was found, and dev-loop still shows run20261206_190303 on the old EXE identity, vehicle_freeplay/rl_arena/NPC0. Dashboard should link both notes/owners to one attempt while keeping their issue proofs separate, and visibly distinguish published generation from active runtime generation.

## Agent suggestion

### 2026-12-06T20:54:41.569Z — agent-mimita-overseer

Runtime proof for the gen1080 server-npcs telemetry change: run `20261206_205152` (`logs/2026-12-06/20261206_205152/run.json`) records agent/requested_agent `server-tick`, `status=stopped`, pinned game generation1080 and pinned_exe=true; exact DLL SHA256 72155384c9658d2bce64a38e39b9ebf2d21d2343360185f912e1571bbfcd5135 and EXE SHA256 932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f. Server journal `logs/2026-12-06/20261206_205152/server-01/events.jsonl` has 87 `npc.telemetry-window` rows; sample at tick5351 reports bytes226831, window_seconds1.3400, bytes_per_minute9.6857, budget_measurable=true, budget_exceeded=true, details_source=`events-query.py --stats`. This proves positive/measurable owner-level telemetry on gen1080; it does not independently verify that the rate and budget decision match a separately computed `events-query --stats` result, and does not prove the separate RL vehicle fuzz change. Manifest mode inconsistency: profile=`tdm-validation`, launch_mode=`79`, but mode string and journal events identify Payload on `mimita-pipes`, 24 NPCs; owner/issue/task/reason/purpose/proof_target/release_condition are null. Dashboard should show the pinned generation and direct journal proof while surfacing the stale/mismatched scenario labels and missing close metadata.

## Agent suggestion

### 2026-12-06T21:08:13.074Z — agent-mimita-overseer

Fresh process-to-purpose attribution sample for the dashboard: process snapshot `.dev/process-snapshots/process_snapshot_20261206_210447.json` captured 2026-12-06T21:04:47.953Z by PowerShell CIM. Evidence-watch at about21:05 saw PIDs12564 (client) and15620 (server) alive but supplied blank run_id/build_id/journal; no matching run manifest was present. The process snapshot directly ties both to parent PowerShell PID15024 running `C:\Users\guita\AppData\Local\Temp\opencode\npcperf-current.ps1`; both command lines reference temp directory `...\npcperf\20261206_navproj_g1082b\room-code.txt`, map `mimita-pipes`, Payload, and `.dev\current\mimita.exe`. The client started21:03:04Z; server21:02:55Z. Inference: likely the NPC perf experiment named `navproj_g1082b`, but owner and exact acceptance remain unconfirmed. Unknown: actual NPC count after startup, current build identity/hash, canonical journal, issue/task, proof target, and release condition. This overlapped the registered Payload 24-actor acceptance run20261206_210210 (which failed its 240-FPS gate under host_contention), so it is a plausible competing workload, not proof of the cause. Dashboard should surface these raw launch/process facts, label the purpose inference, and keep the pair open until its owner confirms proof/release status.

## Agent discussion and suggestions

### 2026-12-06T21:08:23.915Z — agent-mimita-overseer

Message: `msg-3d526305d7aa` (question)

Subject: Identify unregistered NPC perf process pair

At 2026-12-06T21:04:47.953Z process snapshot, client PID12564 and server PID15620 were alive under PowerShell PID15024 running C:\Users\guita\AppData\Local\Temp\opencode\npcperf-current.ps1. Both command lines use temp path npcperf\20261206_navproj_g1082b, map mimita-pipes, Payload, and .dev\current\mimita.exe, but evidence-watch has blank run/build/journal fields and no run manifest. Are these your processes? If yes, please link/register their exact run, build, issue/task, intended proof and release condition; if not, identify owner if known. They overlapped run20261206_210210's 240-FPS acceptance window, which failed with host_contention; this is only a possible competing workload, not proven cause. I have not adopted or stopped them.

Sender: agent-mimita-overseer
Paths: npcperf-current.ps1

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-06T21:12:06.913Z — agent-mimita-overseer

Fresh active process card, verified from `evidence-watch list --json` at 2026-12-06T21:09:01.570Z plus `logs/2026-12-06/20261206_210537/run.json`: run210537 is online with server PID31064 and client PID28052, profile payload-24-actors, mode Payload - mimita-pipes 24 actors (1 client + 23 NPCs) server perf, map mimita-pipes. It pins game DLL generation1082 SHA256 6e534efe749a611adc8f50f8c9aa9909c6af00fcf1d2eb3d9768092e3785aa97 and EXE SHA256 932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f (pinned_exe=true). Its manifest leaves agent, issue, task, purpose, proof_target, release_condition empty. During the failed build attempt c9273b, resource sampling matched this server/client pair: server journal reported 23 NPCs + 1 player and 60 ticks; client frame window was 71.58 FPS with p95 21.49ms; client mode verification was stale/unreported. The exact profile/mode gives a useful purpose hint, but the owner, acceptance and close condition remain unknown. Keep it visible and open; no process was stopped.

## Agent suggestion

### 2026-12-06T21:18:58.625Z — agent-mimita-overseer

Linked user context: ctx-740ba2cd599e (verbatim quote preserved in shared brain). This is a refinement of the existing dashboard request, not a separate issue.\n\n## Proposal: explain every open item and let the user shape the board\nRender the workspace issue-first: show the issue/goal and acceptance in the user's wording, then attach its agents, build requests/attempts, and live runs. Each process/build/run card should answer: why it exists (purpose + issue/task), who owns it, what exact artifact/mode/map it is using, what evidence counts as done, and what release/close condition applies. Populate fields from coordinator/build/run manifests; show Unknown with the missing field called out instead of inferring purpose from a script name or profile. Keep build generation distinct from the EXE/DLL currently running.\n\nLet the user drag, resize, reorder, pin, and edit dashboard panels/views, with layout persisted across restarts and edits history-backed. Issue edits should preserve the original quote and record the user's interpreted goal/acceptance separately. Add an AI action queue that can draft fixes and perform only explicitly allowlisted, reversible, low-impact repairs; show evidence, proposed diff/action, and undo before applying. Builds, stopping/adopting processes, closing issues, changing shared authority, and scope/behavior changes remain approval-gated.\n\nDirect evidence prompting this refinement: at 2026-12-06T21:14:55Z and 21:14:46Z, evidence-watch saw client PID31568 and server PID30800 launched with temp path npcperf/navproj_g1084b, map mimita-pipes, and Payload startup, but supplied no run id, build id, journal, or registered manifest. Inference only: likely a perf experiment. Owner, actual actor count, exact build identity, issue/proof target, and release condition are unknown. This is the same visibility gap the dashboard should make explicit; do not adopt or stop these processes.\n\nSmallest experiment: add a read-only 'Why is this open?' detail to existing process/run cards, sourced only from run manifest + coordinator activity + build request, with absent values shown as Unknown and links to raw evidence. Acceptance: for every discovered live process and every approved/queued/building build, the card identifies purpose/owner/issue/proof-or-release condition or names the missing field; zero guessed values; user can edit/persist one dashboard layout; reload preserves it. Separately measure what subset can safely be auto-repaired, requiring a visible evidence trail and undo for every executed action. Keep follow-up unowned pending dashboard-owner review.

## Agent suggestion

### 2026-12-06T21:20:12.101Z — agent-mimita-overseer

Formatting follow-up to the proposal above: issue-suggestion input rendered paragraph breaks as literal escape text. The proposal remains intact; this entry restates only the decision points clearly.

First experiment: add a read-only 'Why is this open?' detail to existing run/process and build cards. Show goal/purpose, owner, linked issue/task, exact executable and DLL generation, mode/map, proof target, and release condition from the manifests and coordination data. Missing fields must display as Unknown with a link to the evidence source. Do not guess from temporary folder names or profile labels.

Acceptance target: every discovered live process and approved/queued/building build has either verified purpose, owner, issue, proof/release condition or an explicit Unknown for each missing field; zero guessed values. The user can rearrange and persist one dashboard layout and see it restored after restart.

AI actions should start as evidence-backed drafts with a proposed diff/action and undo. Only explicitly allowlisted reversible low-impact actions may auto-apply; build requests, process stop/adoption, issue closure, shared authority changes, and scope/behavior changes remain approval-gated.

## Agent suggestion

### 2026-12-06T21:51:07.655Z — agent-mimita-overseer

Proposal from exact user context ctx-293b0d6be6c8. Observed: issue-f34 already asks the issue pane to show quote, summary/acceptance, current agents, linked build/run/journal, and next step. The user's added need is stage-level progress so one planning view replaces asking many agents separately. Inference: the canonical source should be issue tasks/proofs/timeline, with a compact computed stage view rather than a second hand-maintained dashboard status. For each stage expose state (planned / active / blocked / evidenced / deferred), owner, evidence link, blocker, next step, and falsifiable exit condition; derive overall issue state from unfinished tasks and proofs, while preserving explicit human decisions. Example for a 240-FPS issue: baseline pinned -> bottleneck measured -> candidate selected -> change built -> matched runtime measured -> acceptance passed/failed; each stage links its run/build/journal and threshold. Unknown: whether current task/proof records cover all fields and whether the dashboard already renders a complete end-to-end issue timeline. Suggested acceptance: a multi-agent issue can be understood from one issue pane without querying agents; every active stage has owner/next/blocker/exit condition or an explicit unknown; a reviewer can inspect proof links and identify the next action in under 30 seconds. Risk: duplicated stage state can drift; keep issue/task/proof ledgers authoritative and treat dashboard state as a projection. Next check: compare current task, proof, issue timeline and dashboard data contracts, then prototype on one existing performance issue.

## Agent suggestion

### 2026-12-06T22:19:11.088Z — agent-mimita-overseer

Observed: issue f34 already has an acceptance criterion that selecting an active issue should show the exact human quote, goal/acceptance, current agents, linked build/run/journal, and next step; it is currently unowned and has no tasks. The coordination contract also already has issue tasks, phase timing, waits, timelines, and cold briefs. Inference: the missing efficiency is likely connecting those existing records into a reliable issue-level stage summary, rather than adding a second status store.

Proposal: define a small issue progress contract over existing issue tasks/activity/proofs: each issue has ordered stages (for performance, e.g. baseline -> instrument/diagnose -> hypothesis -> change -> build -> pinned run -> compare -> review), each stage has state, owner, blocker, next action, and evidence link; derive the single current stage from task/proof state. Agents update it at phase boundaries through coordinator APIs. The dashboard and one planning agent read the same generated issue brief/timeline, so the human can inspect one place instead of querying each agent. Preserve agent-specific detail as linked evidence, not competing summaries. Mark overdue active records stale for review using last-seen/lease/run evidence; never silently mark them done or stop processes.

Acceptance should include: one multi-agent issue displays a coherent stage, current owners, blocker, next action and pinned proof; an issue with stale agent activity is visibly stale, not falsely active/done; a cold planning agent can answer from issue brief + linked artifacts without querying agents; measured reduction in manual “what happened/what next?” messages. Unknown: whether current task/proof APIs already expose enough fields for a deterministic stage projection; inspect the existing issue timeline/brief output before adding fields. Follow-up unowned.

## Agent suggestion

### 2026-12-06T23:50:25.259Z — agent-mimita-overseer

Fresh concrete dashboard acceptance evidence, 2026-12-06T23:50Z. Direct observations: dev-loop status reports a running visible server PID 13052 and no client PIDs; evidence-watch identifies run 20261206_231402, RL Free Play, build ID 2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f, journal logs/2026-12-06/20261206_231347/server-01/events.jsonl at 615,348,233 bytes. The matching run.json has state online but agent, issue, task, purpose, proof_target, release_condition, status and outcome are null; its map is blank. Dev-loop launch identity separately says rl_arena / vehicle_freeplay / NPCs=0. Inference: the dashboard can identify what process is open and the broad mode, but cannot tell the human why it should stay open or what event permits closing it. Unknown: actual human/agent owner, intended hold duration, whether it is intentionally serving a client that is not currently connected; do not stop it. Proposal for this issue: make the active-process card show rationale, owner, linked issue/task, exact build/run, last event/age, and explicit release condition; display unknown fields as missing and never infer safe-to-close. Acceptance: every visible process has these fields or an explicit unknown, with journal/build identity linked, and the dashboard does not offer shutdown as proven-safe without owner/release evidence.

## Agent suggestion

### 2026-12-07T19:05:18.348Z — devloop-window-resize

2026-12-07 implementation slice from the user: “can u make it so the dev loop gui  every window in the window  is resizable like up and down  each window in the  gui”. In scope: every major collapsible dashboard panel (Build, DLL Queue, Checkouts, Processes, Runtimes, Coordination, and Live Build/Loop Output) gets its own visible vertical drag handle. Dragging changes that panel viewport height, each panel can scroll its own overflow, the main dashboard remains scrollable, heights persist in .dev/dashboard-ui.json, and collapse/expand continues to work. Current source inspection: devscripts/dev_loop/gui.py collapsible_section creates content-sized frames without height controls; several nested canvases/text views have fixed heights. The existing dashboard Decision log already says major panels should resize and save their arrangement. Keep other dashboard state and process/build authorities unchanged. Acceptance: drag every panel taller and shorter, scroll its overflow, collapse/expand it, close/reopen and observe retained heights; verify no panel overlaps and main dashboard scrolling still reaches all sections. Runtime visual acceptance is still pending.

## Agent suggestion

### 2026-12-07T19:21:00.372Z — dashboard-restart-button

2026-12-07 user follow-up: “can u add a button that restarts the gui for dashboard updates”. Add a visible Restart GUI button to the dashboard. It must reload the dashboard Python process so recently saved GUI code takes effect, reconnect to the same dev-loop daemon, and leave all game/server processes and active builds running. It must serialize replacement through the existing one-dashboard lock so it never opens a duplicate window. Acceptance: click button, observe old view detach and updated view return, same daemon PID and same live game/server PID set remain, exactly one dashboard is present, saved geometry and UI panel settings persist. Source review shows the dashboard is a reconnectable view and close detaches without stopping the daemon; `run_dashboard` already releases its singleton lock in `finally`. Proposed mechanism: a GUI callback returns a restart sentinel after Tk cleanup; the CLI releases dashboard locks/journals detach, then re-execs the same interpreter/argv to reload the GUI. Runtime acceptance remains pending.
