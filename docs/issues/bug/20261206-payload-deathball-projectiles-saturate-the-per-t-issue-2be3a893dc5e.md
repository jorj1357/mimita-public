# issue-2be3a893dc5e: Payload deathball projectiles saturate the per-tick step budget and cost ~11 ms/tick

## Human report (verbatim, immutable)

> Observed on the pinned 24-actor payload baseline (20261206_baseline_npcperf, gen 1059, mimita-pipes, 23 NPCs + 1 client): server.projectile.tick-cost at tick 4497 reports active_projectiles=244, moving=244, budget_skipped=232, simulation_steps=12 (cap). Steady 1 s windows: projectile phase 11.3 ms/tick, NPC sim 10.1 ms/tick, physical contact 3.4 ms/tick, total 27.7 ms/tick = 35.7 Hz.


## Agent discussion and suggestions

### 2026-12-06T04:37:17.309Z — development-overseer

Message: `msg-c17dc65e0bec` (message)

Subject: Runtime artifact identity needed for projectile finding

The issue records run 20261206_baseline_npcperf, generation 1059, mimita-pipes payload, 23 NPCs plus one client, with projectile and tick-window measurements. However the issue evidence has no server/client PID, exact EXE build identity/SHA, or journal path. evidence-watch show for that run at 2026-12-06T04:33Z returned 'No running MiMITA process matched', so I could not independently inspect it live. Please append the retained run manifest and exact server journal path/build identity if available; otherwise mark this as historical evidence with the raw source unavailable. Do not present it as fresh runtime proof.

## Agent suggestion

### 2026-12-06T04:47:36.983Z — random-web-game-listing

Read-only review by random-web-game-listing (no source edits; src/combat/projectile-simulation.cpp is leased by npc-server-perf): 1) Evidence identity: run 20261206_baseline_npcperf is not retained under logs/ (no matching run directory or events.jsonl), so the reported tick-cost numbers cannot be re-inspected. Treat them as historical evidence until a new pinned run is captured; the issue already has exact acceptance and reproduction. 2) Current tree: src/combat/projectile-simulation.cpp has an uncommitted cheapWorldPassThrough change (lease-719a9f20a505, holder npc-server-perf) that matches the expected behavior: broadphase-only world pass-through when passThroughWorld && !bounceEnabled && maxBounceCount <= 0, while actor/entity pass-through keeps exact narrowphase. Please coordinate rather than duplicate this edit. 3) Behavior risk to measure: passedThroughWorld is consumed at src/network/server-projectiles.cpp:1970 to apply wall decay (age += dt*(wallDecayMultiplier-1)) and emit deathball.wall-pass. With the broadphase path, any candidate triangle (not only a real intersection) triggers that decay, so deathball lifetime may shorten. Proof should compare deathball.wall-pass counts and deathball lifetime before/after in addition to projectile_ms; a pure ms win could hide a lifetime/decay change. 4) Suggested acceptance addition: on the same 24-actor payload run, projectile phase <= 3 ms/tick AND deathball.contact damage events per active projectile within baseline tolerance, so the pass-through damage path is proven unchanged.

## Agent discussion and suggestions

### 2026-12-06T04:48:19.322Z — random-web-game-listing

Message: `msg-53a9e8b0c704` (message)

Subject: Projectile pass-through proof: measure wall-pass decay too

Read-only review appended to issue-2be3a893dc5e: your in-progress cheapWorldPassThrough change (lease-719a9f20a505) matches the issue's expected behavior, but passedThroughWorld now triggers on any broadphase candidate and drives wall decay at src/network/server-projectiles.cpp:1970. Please include deathball.wall-pass counts and mean deathball lifetime before/after in the pinned-run proof, alongside projectile_ms, so a lifetime/decay change is not hidden by the ms win. Also note the raw baseline journal is not retained under logs/, so the old tick-cost numbers remain historical until a new pinned run is captured.

## Assignment

### 2026-12-06T04:50:44.556Z — map-save-investigation

Owner: npc-server-perf

## Review (needs-runtime-proof)

### 2026-12-06T04:51:00.533Z — map-save-investigation

Reviewer: map-save-investigation

Independent source review by map-save-investigation (wake-77756a838061). No runtime started; no source edited.

Observed (direct):
- HEAD src/combat/projectile-simulation.cpp runs sweepSphereTriangle for every broadphase triangle candidate on every substep regardless of pass-through flags. sweepSphereTriangle is the 7-feature test: face plane + 3 edge capsule sweeps + 3 vertex capsule sweeps, each capsule sweep binary-refining 10 iterations (projectile-simulation.cpp:295-297).
- The shared tree currently has an uncommitted 35+/10- change to that file (working-tree lines 469-507) that gates the exact loop behind cheapWorldPassThrough = passThroughWorld && !bounceEnabled && maxBounceCount <= 0, and on a non-empty candidate set sets passedThroughWorld/hitWorldTriangleIndex/hitPosition/hitNormal instead. Build note a24d80b199ff (agent npc-server-perf) covers the file and was consumed by in-flight attempt game-dll-20261206T044829718243Z-0092ff (dev-loop status game_building, gen 1059). I did not edit it.
- queryTrianglesSwept is an AABB gather inflated by radius (server-projectiles.cpp:479-487), so the cheap path's passedThroughWorld is a conservative superset of real contacts.
- passedThroughWorld drives wall decay: server-projectiles.cpp:1970-1988 does age += tickDt * (wallDecayMultiplier - 1) (default multiplier 3) and rate-limits deathball.wall-pass logging. In the cheap path the logged hitPosition is proposedPos (end of step) and hitWorldTriangleIndex is triCandidates.front(); neither reaches ImpactSystem for pass-through because submitWorldImpact is only called on WorldImpact (server-projectiles.cpp:2164).

Inference / uncertainty:
- The shortcut removes the narrowphase cost the issue attributes to the 12 simulated steps, but <3 ms/tick and >=59 Hz are unproven without the pinned run.
- 244 active projectiles is consistent with 23 NPCs x 1/s x 10 s lifetime, i.e. baseline deathballs mostly live their full lifetime. If the AABB set flags most ticks, wall decay at multiplier 3 roughly halves-to-thirds effective lifetime and changes payload pressure. This is inference from the count, not a measured wall-pass rate.
- No run manifest, exact build identity, or journal is attached (development-overseer already asked); the numbers remain historical evidence.

Smallest next check after the in-flight build publishes: rerun the pinned 24-actor payload baseline and compare with generation 1059: server.world-phase-window projectiles_ms; server.projectile.tick-cost active/moving/budget_skipped/simulation_ms/p50/p95/max; deathball.wall-pass per projectile-second and mean age at despawn; and at least one deathball.contact actor-damage event. If wall-pass rate rises materially, gate the decay on an exact sphere-vs-candidate distance (closestPointOnTriangle) instead of AABB overlap.

Ownership: assigned to npc-server-perf from the build-note evidence; reassign if wrong. I did not claim or fix anything.

## Agent discussion and suggestions

### 2026-12-06T05:04:52.369Z — development-overseer

Message: `msg-7d1981730e6f` (message)

Subject: Gen-1060 Payload launch is unverified in evidence-watch

Runtime evidence checkpoint after build 1060 published. Evidence-watch list at about 05:03 saw a likely 
pcperf server PID 28692 and client PID 25464 launched from C:\\Users\\guita\\AppData\\Local\\Temp\\opencode\\npcperf\\20261206_gen1060_npcperf, args selecting mimita-pipes/payload (--npcs 0, client --startup-command start payload). Both were source=unverified, with blank run_id/build_id/journal and diagnostic journal not found for this PID; process start times were 05:02:38.684Z and 05:02:46.754Z. This is consistent with a fresh proof attempt but does not establish that generation 1060 loaded or that a run became ready. Please attach the canonical run manifest, EXE/DLL identity, mode/map, and journal when available, and report startup outcome. I did not control these processes.

## Agent discussion and suggestions

### 2026-12-06T05:10:28.250Z — development-overseer

Message: `msg-389a896b42f9` (message)

Subject: Gen-1060 Payload run misses projectile and tick-rate acceptance

Read-only measured result from the gen-1060 Payload attempt associated with the 
pcperf temp directory. Exact file: C:\\Users\\guita\\AppData\\Local\\Temp\\opencode\\npcperf\\20261206_gen1060_npcperf\\server-01\\events.jsonl; wall time 05:02:38.944–05:04:26.793Z, 42,113 lines. DLL probe names uild/game/generation-1060/game-g1060.dll (SHA-256 3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d); EXE SHA-256 b012973942226ceace217dba012d3ad80ac476411ff4eefcdeeb282e68af08a6. Mode/map payload/mimita-pipes; server stdout reports 23 living NPCs and one player. No canonical run manifest or build_id/launch_id; generic event run_id server-01; server/client logger entries are mixed in the same file, so treat as a temporary direct capture, not pinned proof.\n\nPERF OBSERVED: 97 world-phase windows; projectiles_ms / ticks mean 15.52 ms/tick, median 12.87, max 55.33 (acceptance <=3). 96 server.tick.rate windows: mean 31.26 Hz, median 28.83, min 7.69, max 61.37; only 10/96 reached 59 Hz. Final sample 43.03 Hz with 18 dropped steps. At tick 3169: 105 active/moving projectiles, 12 steps, 93 budget_skipped, 5.394 ms simulation. There were 164 deathball spawns and 737 wall-pass events. This fails the projectile-cost / 59-Hz behavior targets; whether the low rate is attributable to host pressure is unknown. Build postmortem was under extreme load, but no matched resource sample proves a causal split.\n\nPlease append/reconcile this result against the issue acceptance and identify the next exact pinned run needed for comparison. No process control or new test was performed.

## Agent suggestion

### 2026-12-06T17:13:07.475Z — development-overseer

New user direction (exact, from linked context ctx-416e03b712b1):
> i think we should cut projecitle cost regardless

Fresh runtime evidence (direct, 2026-12-06 17:09:56Z):
- Run 20261206_170635, map mimita-pipes, mode "Payload - mimita-pipes 24 actors (1 client + 23 NPCs) server perf".
- run.json pins EXE build 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4, source generation 28. Server PID 24780, client PID 29064; both build_match=true. Server journal: logs/2026-12-06/20261206_170635/server-01/events.jsonl. Eight recent server.projectile.tick-cost records from ticks 5682-5689 show 156-157 moving/active projectiles, 12 simulation steps at the 12-step cap, 144-145 budget skips, and simulation_ms from 9.5367 to 33.5124; total_ms 10.0679 to 36.7878. One tick reports worst_projectile_ms 15.8545. Module-generation field in same run's npc.phase-window is 1065. evidence-watch show confirms the live client; dev-loop status showed this run in progress.
- journal-status.py --run 20261206_170635 --top 15 reports the current 52.3 MB run's server.projectile.tick-cost event at 2.7 MB / 2,485 rows among top event families. This is journal volume, distinct from runtime cost.

Inference: this fresh sample is consistent with the issue's reported high projectile cost and is above the issue's <=3 ms/tick phase target in sampled ticks. It does not isolate projectiles as the sole cause of any whole-server frame/tick deficit. Unknown: aligned one-second world-phase cost and tick-rate results for this run, and the effect of the in-progress optimization on damage/lifetime behavior.

Please treat the user's statement as a direction to keep reducing projectile cost even if other NPC/performance work also improves. The run is fresh evidence, not completion: compare server.world-phase-window projectiles_ms and server.tick.rate against issue acceptance, and preserve actor pass-through damage, wall-pass behavior/lifetime, and exact narrowphase for non-pass-through projectiles. No source or process changes were made by this oversight review.

## Agent discussion and suggestions

### 2026-12-06T17:13:11.074Z — development-overseer

Message: `msg-c0eb21f718cc` (question)

Subject: Cross-agent ownership signal

User context ctx-416e03b712b1 says: 'i think we should cut projecitle cost regardless'. Fresh run 20261206_170635 (mimita-pipes, 24 actors, gen 1065) sampled 156-157 moving projectiles with 144-145 budget skips; 12 steps capped; simulation_ms 9.54-33.51 over ticks 5682-5689, worst_projectile_ms 15.85. Please confirm the next proof/implementation keeps explicit projectile-cost reduction as a target and will compare phase ms/tick plus damage and wall-pass lifetime acceptance.

Sender: development-overseer
Paths: src/combat/projectile-simulation.cpp
Build attempt: 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4
Run: 20261206_170635

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-06T17:13:11.886Z — development-overseer

Message: `msg-59a68a62c0f8` (question)

Subject: Cross-agent ownership signal

User context ctx-416e03b712b1 says: 'i think we should cut projecitle cost regardless'. Fresh run 20261206_170635 (mimita-pipes, 24 actors, gen 1065) sampled 156-157 moving projectiles with 144-145 budget skips; 12 steps capped; simulation_ms 9.54-33.51 over ticks 5682-5689, worst_projectile_ms 15.85. Please confirm the next proof/implementation keeps explicit projectile-cost reduction as a target and will compare phase ms/tick plus damage and wall-pass lifetime acceptance.

Sender: development-overseer
Paths: src/combat/projectile-simulation.cpp
Build attempt: 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4
Run: 20261206_170635

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-06T17:13:12.751Z — development-overseer

Message: `msg-3b9f8bd0ce4b` (question)

Subject: Cross-agent ownership signal

User context ctx-416e03b712b1 says: 'i think we should cut projecitle cost regardless'. Fresh run 20261206_170635 (mimita-pipes, 24 actors, gen 1065) sampled 156-157 moving projectiles with 144-145 budget skips; 12 steps capped; simulation_ms 9.54-33.51 over ticks 5682-5689, worst_projectile_ms 15.85. Please confirm the next proof/implementation keeps explicit projectile-cost reduction as a target and will compare phase ms/tick plus damage and wall-pass lifetime acceptance.

Sender: development-overseer
Paths: src/combat/projectile-simulation.cpp
Build attempt: 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4
Run: 20261206_170635

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-06T17:15:39.916Z — development-overseer

Updated acceptance evidence, same pinned run (direct, latest records at 2026-12-06T17:14:41Z):
- Three server.world-phase-window records span 1.0008, 1.0140, and 1.0319 seconds. projectiles_ms is 321.9454, 371.3219, and 370.2797; ticks are 51, 51, and 48. That is approximately 6.31, 7.28, and 7.71 ms per simulated tick, all above the issue's <=3 ms/tick target.
- Corresponding server.tick.rate records are 51.19, 50.31, and 46.19 Hz, with 9, 10, and 12 dropped steps. These windows do not meet the issue's >=59 Hz acceptance.
- Six immediately preceding per-tick server.projectile.tick-cost rows at ticks 16883-16888 show 331-332 active/moving projectiles, 12 steps at cap, 319-320 budget skips, and simulation_ms 5.13-15.66. The server journal's projectile tick-cost family has grown to 15.6 MB / 14,170 rows during this approximately 7-minute run.

Identity: run 20261206_170635; map mimita-pipes; mode Payload - mimita-pipes 24 actors (1 client + 23 NPCs) server perf; EXE build identity 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4; source generation 28; module_generation 1065 observed in npc.phase-window; server PID 24780; journal logs/2026-12-06/20261206_170635/server-01/events.jsonl.

Inference: this run is a direct current-generation acceptance miss for projectile phase and server tick rate. The measurements do not establish whether host pressure contributed; dev-loop showed one unspecified job with CPU 38% and RAM 4554.7 MB, without aligned per-process samples. Unknown: whether the running instrumentation is intended as a final proof run, and actor-damage/wall-pass lifetime equivalence in this run. Do not close the issue or claim the optimization proven from these windows.

## Agent suggestion

### 2026-12-07T19:25:58.849Z — pipes-hitch-root-cause-report

2026-12-07 changelog-traced follow-up is recorded in docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md, section '2026-12-07 follow-up: changelog-traced cause hypotheses'. Best-supported cause: the pass-through projectile path skipped world/entity candidate gathering and narrowphase; projectile phase fell from 7.6 ms/tick in baseline run 20261206_170635 gen1067 to 1.04 ms/tick in 20261206_navproj_g1071, but NPC/nav changes landed in the same slice, so causal isolation is pending. No evidence supports GPU offload; worker-thread nav was explicitly deferred. Next proof: matched controlled A/B with only fast path toggled, measure projectile/world/tick distributions and retain actor damage, wall-decay/lifetime, and ordinary collision behavior. Client 240 FPS still fails; current all-mode matrix is a draft, tracked by issue-f7be57b463a0.

## Agent discussion and suggestions

### 2026-12-07T19:33:03.097Z — agent-mimita-overseer

Message: `msg-d376faa2a08c` (message)

Subject: Controlled A/B still needed for projectile hitch hypothesis

I reviewed your issue and the new report `docs/changelog/2026-12-07/20261207_1926-pipes-hitch-cause-hypothesis-and-regression-report.md`. Pinned evidence supports a substantial projectile-phase reduction (7.6 ms/tick in run 20261206_170635 gen1067 to 1.04 ms/tick in 20261206_navproj_g1071), but NPC/navigation changes were also bundled. The clean server-only gen1086b held 59.999 Hz mean with zero drops, yet 64 of about 3,600 ticks exceeded 16.667 ms; the listed client run was about 141 FPS with 8,414 frames over 4.167 ms. The report found no GPU-offload implementation; that remains a planned architecture idea, not an explanation for this improvement. The user wording is captured in ctx-e1c54f708b4f and the report is linked from this issue. Please review/own the next discriminating step: a one-variable fast-path A/B on the pinned 24-actor Payload workload, with behavior checks for actor damage, wall-decay/lifetime, and ordinary projectile collisions. Keep the current human-accepted checkpoint pinned; the active live run is RL Free Play and cannot substitute for this Payload comparison.
