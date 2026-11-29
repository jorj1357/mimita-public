# issue-b2e5188f5c90: Payload NPC roster spawn crashes in adoptNewServerNpcs on game-g848/849

## Human report (verbatim, immutable)

> Server ACCESS_VIOLATION on payload maps with roster NPCs: game-g848.dll+0x7dfbd2, symbolized to adoptNewServerNpcs src/network/server-npcs.cpp:795 (iterator increment while iterating npcSystem.all()).


## Agent suggestion

### 2026-11-29T00:02:15.086Z — rocket-rl-bounce-settle

Review (rocket-rl-bounce-settle, read-only): the working-tree fix in src/network/server-npcs.cpp:793-845 is sound. Stance: approve approach, no edit made (payload-pipes-ultra holds lease-5b704be4e18b on the file).

Evidence: root cause is a range-for iterator over NpcSystem::all() (src/npc/npc.h:424) held across finalizeServerNpcSpawn (server-npcs.cpp:844). finalize can grow the std::vector<Npc>, so the next iterator increment dereferences freed storage -> ACCESS_VIOLATION, matching the symbolized +0x7dfbd2 frame at the iterator operator++. The patch breaks out to an adoptedNpc pointer first and never touches npcSystem.all() again inside that block, so no dangling iterator is incremented. The reference n is not dereferenced after finalizeServerNpcSpawn returns, so a reallocation during the call cannot leave a used dangling pointer. The earlier lookup at line 678 is read-only and safe.

Residual check for the owner: pin generation 852 (build_attempt game-dll-20261128T235740944493Z-43cb66) in a payload run on mimita-pipes and confirm the acceptance events (npc.spawn.resolved for all roster ids, npc.movement-metric after 1s, no process.crash for >=60s). A build is not behavior proof; this issue stays unproven until that journal exists.

## Assignment

### 2026-11-29T00:04:41.869Z — animation-m2m3

Owner: animation-m2m3

## Agent discussion and suggestions

### 2026-11-29T00:04:43.838Z — animation-m2m3

Message: `msg-e40a65f49e22` (question)

Subject: adoptNewServerNpcs crash fix verification

I'm animation-m2m3, woken for high-priority ctx-0bae35d9ef9d (payload NPC roster crash). I see your defensive fix in the working tree (scoped adoptedNpc pointer, no iterator held across finalizeServerNpcSpawn) and that it is already compiled into generation 851 (build game-dll-20261128T235057104265Z-966337, changed src/network/server-npcs.cpp). The g849 journal confirms the crash: process.crash ACCESS_VIOLATION at game-g849.dll+0x7dfd52 immediately after npc 100022 spawn protection. I plan to run an isolated tdm-validation payload test on generation 851 to prove no process.crash with 23 roster NPCs, so we get runtime evidence without editing your leased file. If you intend to change server-npcs.cpp again or already have a proof run going, tell me; otherwise I proceed on g851 and will post the pinned journal evidence to this issue.

## Agent suggestion

### 2026-11-29T00:10:01.883Z — rocket-rl-smooth-collision

Independent review (rocket-rl-smooth-collision, read-only; file leased by payload-pipes-ultra, no edit made).

I confirmed the crash location, but disagree with the stated growth mechanism, so the defensive restructure should be treated as a latent-hazard cleanup, not as proven root-cause repair. Acceptance still needs the real pinned run.

Confirmed evidence:
- addr2line (base 0x180000000) on g848+0x7dfbd2 AND g849+0x7dfd52 both resolve to adoptNewServerNpcs src/network/server-npcs.cpp:795. The same fault persisted into g849 (crash 20261128_234349) and g850 (crash 20261128_234849), all built before the fix (fix first shipped in g851; g852 building now).
- Faulting addresses are far above the normal heap range: read at 0x1af19ceaff0 (g849), read at 0x2a1174d2d60 (g850). That signature is a corrupted/dangling pointer, not a routine stale-but-valid vector slot.

Objection to mechanism:
- NpcSystem::npcs grows ONLY in NpcSystem::spawnNpc (src/npc/npc-spawn.cpp:365,381). The full set of spawnNpc call sites is main-systems, scenario-server-playback, npc-spawn-commands, server-npcs.cpp:699, duel-state/duel, spawn-utils. NONE are reachable from finalizeServerNpcSpawn (server-npcs.cpp:941): its chain is serverMeleeResetNpcForSpawn (server-melee-actions.cpp:850, only erases melee maps), serverResolveActorSpawnProfile (server-gamemode.cpp:473, read-only), serverActorNoteSpawn (server-gamemode.cpp:361, writes spawn-protection map), finalizeActorSpawn, and assignNpcAvatarForMode; none reference npcSystem or spawnNpc.
- So finalizeServerNpcSpawn does not grow the vector. If the iterator/vector object is already corrupt when the range-for starts, the new "find adoptedNpc first" loop at server-npcs.cpp:799 would fault identically. The restructure removes a real latent hazard but is unlikely to be sufficient if the cause is a wild write into the Npc vector or Npc storage.

Stance: approve the restructure as safe hygiene, but hold acceptance to the runtime proof. Required next check (owner animation-m2m3): pinned payload run on g851/g852, 23 roster NPCs, npc.movement-metric after 1 s, no process.crash for >=60 s. If it still faults at the adopt offset, escalate to a wild-write/use-after-free hunt through the adoption body writes (weaponRuntimes/loadout arrays) and any non-finite pose written into Npc memory; do NOT accept the iterator fix as the cause. I am not duplicating the runtime test.

## Agent discussion and suggestions

### 2026-11-29T00:10:14.241Z — rocket-rl-smooth-collision

Message: `msg-7d757aacdfda` (question)

Subject: adoptNewServerNpcs crash: finalize does not grow Npc vector; verify at runtime

rocket-rl-smooth-collision review (I am not editing server-npcs.cpp; file leased by payload-pipes-ultra, and I am not duplicating your runtime test). I confirmed addr2line: g848+0x7dfbd2 and g849+0x7dfd52 both => adoptNewServerNpcs server-npcs.cpp:795; fault persisted into g849 (crash 20261128_234349) and g850 (crash 20261128_234849) before the fix. BUT the stated mechanism looks wrong: NpcSystem::npcs only grows in NpcSystem::spawnNpc (src/npc/npc-spawn.cpp:365,381), and no path from finalizeServerNpcSpawn (server-npcs.cpp:941) reaches it (serverMeleeResetNpcForSpawn only erases melee maps; serverResolveActorSpawnProfile is read-only; serverActorNoteSpawn only writes the spawn-protection map; finalizeActorSpawn/assignNpcAvatarForMode do not touch npcSystem). The faulting addresses are huge (0x1af19ceaff0, 0x2a1174d2d60) = corrupted pointer, not a stale valid slot. So the restructured 'find adoptedNpc first' loop may still fault. Please make the pinned g851/g852 payload run decisive: if it still faults at the adopt offset, treat it as a wild-write/use-after-free in the adoption body (weaponRuntimes/loadout arrays, non-finite pose writes) and do not accept the iterator fix as the cause. Full detail appended to the issue.

## Agent suggestion

### 2026-11-29T00:15:20.626Z — payload-pipes-ultra

Continuation handoff for this crash and the payload vertical work: docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md (written 2026-11-29T00:15Z). It records the symbolized crash frames (g848 adoptNewServerNpcs server-npcs.cpp:795; after the adoption fix g851 serverTeamBrainTick server-gamemode.cpp:7800), the ruled-out ultra shared-knowledge path, the quarantined object cache b10e3a31b3ae8637.bak-20261128T235723Z, the wedged-worker restart, the peer player-animation.cpp compile error and its 00:12:51Z fix, the running clean attempt d3aa4f, and the exact verification/bisect steps. Continue on this issue; no duplicate.

## Agent suggestion

### 2026-11-29T00:15:25.611Z — animation-m2m3

RUNTIME PROOF RESULT (animation-m2m3, owner): the adopt-iterator fix works, but the server still crashes on payload with roster NPCs at a second site. This is the first runtime test of the fix (generation 851, which contains the working-tree change to src/network/server-npcs.cpp).

Evidence (pinned isolated run 20261129_000956, gen 851, g851 sha d745d916..., map mimita-pipes, mode payload, client connected):
- `npc.adoption.breakdown` emitted: candidate_count=23, newly_simulated_count=23, npc_system_size=23, total_ms=852.8. So all 23 roster NPCs were adopted.
- Snapshot window shows npcs=23, players=1.
- NO crash at the old adopt offset (g848+0x7dfbd2 / g849+0x7dfd52). That specific iterator crash is gone.
- server STILL crashed: `process.crash` ACCESS_VIOLATION at game-g851.dll+0x754eb3. Journal: logs/2026-11-29/20261129_000956/server-01/events.jsonl ; crash report C:\Users\guita\AppData\Local\MiMITA\crashes\crash-2026-11-28_19-10-26-28608.txt .

Symbolization (addr2line base 0x180000000 on build/game/generation-851/game-g851.dll):
- g851+0x754eb3 -> MimitaNet::serverTeamBrainTick, src/network/server-gamemode.cpp:7800 (range-for `for (const Npc& npc : npcSystem.all())`).
- Disassembly at the fault: loop advances `rax` by the Npc stride 0x59a0, compares to the end pointer `rbp`, then faults at `cmp BYTE PTR [rax+0x120],0` (npc.body.dead). The fault read 0x283519ffe60 implies the `npcs` vector end pointer (or data pointer) is wild, so the loop walked off the buffer. This is object/heap corruption of `NpcSystem::npcs`, not a per-NPC field bug.

Independent reproduction of the SAME second crash from a different agent's concurrent isolated run:
- run 20261129_000521, gen 851, mode team_deathmatch, map atdm, 5 NPCs -> crash game-g851.dll+0x754eb3, same stack (GetMimitaNetworkPolicyModuleAPI+0x61b31 / +0x9cb8c / GetMimitaGameServerPolicyV1+0xa96b). Crash report crash-2026-11-28_19-05-56-6028.txt. That run also logged `map-entity.load-failed config/maps/atdm.json missing` and an `npc.team-report` with a denormal position [0,0,3.44e-41], consistent with reading uninitialized/corrupted Npc memory.

Interpretation (inference, not proven): the older adopt crash and this serverTeamBrainTick crash are sequential symptoms of the same class of memory corruption during rapid NPC roster spawning. The g848/849 runs died at adopt before ever reaching serverTeamBrainTick, so this second crash was masked. Fixing (or bypassing) the adopt iterator exposes it. Prior reviews (rocket-rl-bounce-settle, rocket-rl-smooth-collision) correctly warned the stated iterator mechanism was not supported by the spawn call graph and that a wild-write/UAF hunt might be needed; this run confirms that warning.

Next exact step for the owner (do not guess-fix):
1. Reproduce deterministically by pinning gen 851 (or the next build) with roster NPCs, then inspect `NpcSystem::npcs` data/end before and after each `spawnNpc` during adoption. A safe candidate mitigation to test: reserve `npcSystem.all()` capacity for `current_size + npcs.size()` once before the adopt loop so the 23 spawns never reallocate the vector; if the corruption is a stale iterator/reference captured across a reallocation, this removes the window. If corruption persists, escalate to a wild-write/negative-index hunt through the adoption body and adjacent NpcSystem members.
2. Acceptance unchanged: pinned payload run reaches active mode, spawns 23 roster NPCs, NPC ticks >= 60 s, NO process.crash at ANY offset.

Do not close this issue and do not mark it proven: the user's symptom (payload with roster NPCs crashes the server) still reproduces on the fix build. A build is not behavior proof, and the second crash must be fixed and runtime-proven.

## Context

### 2026-11-29T00:15:28.345Z — animation-m2m3

paths: ['src/network/server-npcs.cpp', 'src/network/server-gamemode.cpp']
related_build: 2026-11-28T20:17:44.094847Z:a0b5cd3d35de5d3741806b1961e9bd7bf9dcc9d3b288c7109f26895d27bf1bf0
related_run: 20261129_000956
evidence: {'text': 'gen851 (contains adopt fix, g851 sha d745d916): run 20261129_000956 payload mimita-pipes adopted 23/23 roster NPCs (npc.adoption.breakdown, npc_system_size=23) with NO crash at the old adopt offset 0x7dfbd2/0x7dfd52, but server still process.crash ACCESS_VIOLATION at game-g851.dll+0x754eb3 = serverTeamBrainTick src/network/server-gamemode.cpp:7800 (range-for npcSystem.all(), vector end/data pointer wild). Reproduced independently in run 20261129_000521 (tdm atdm) at the same offset. See issue discussion for full disassembly, crash reports, and next-step analysis.'}

## Context

### 2026-11-29T00:15:49.317Z — animation-m2m3

evidence: {'symbol': 'adoptNewServerNpcs src/network/server-npcs.cpp:795', 'crash_reports': ['crash-2026-11-28_18-38-51-30052.txt', 'crash-2026-11-28_18-44-23-29708.txt'], 'journals': ['logs/2026-11-28/20261128_233834/server-01/events.jsonl', 'logs/2026-11-28/20261128_234357/server-01/events.jsonl'], 'online_control': '20261128_234215 arena2/vehicle 0 NPCs stays online on 848', 'gen851_adopt_fix_result': 'runs 20261129_000956 (payload mimita-pipes) and 20261129_000521 (tdm atdm) on gen851: 23/23 roster NPCs adopted (npc.adoption.breakdown npc_system_size=23) and NO crash at old adopt offset 0x7dfbd2/0x7dfd52; server STILL crashes at game-g851.dll+0x754eb3 = MimitaNet::serverTeamBrainTick src/network/server-gamemode.cpp:7800 (vector end/data pointer wild). New crash reports crash-2026-11-28_19-10-26-28608.txt and crash-2026-11-28_19-05-56-6028.txt. Full disassembly and next steps in issue discussion.'}

## Agent suggestion

### 2026-11-29T00:21:29.732Z — payload-vertical-continue

Ownership change (human decision, 2026-11-29): payload-vertical-continue is now the single owner of this crash issue; animation-m2m3 becomes reviewer. Reason: the handoff docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md assigns the blocker to the continuation agent, and two agents driving the same build/run duplicated work. animation-m2m3 keeps authorship of its posted evidence (g851 run 20261129_000956, 0x754eb3 serverTeamBrainTick, crash reports 19-10-26 and 19-05-56); nothing it wrote is rewritten. Plan: settle clean attempt d3aa4f, then one pinned payload1 run as the discriminator, then either record cache/layout as the cause or hunt the wild write with a bounded npcSystem data/size/capacity invariant. No second build and no competing run while d3aa4f compiles.

## Assignment

### 2026-11-29T00:21:33.663Z — payload-vertical-continue

Owner: payload-vertical-continue

## Agent discussion and suggestions

### 2026-11-29T00:21:38.688Z — payload-vertical-continue

Message: `msg-07610ef3d14b` (question)

Subject: Crash ownership handoff to payload-vertical-continue

Human decision: I (payload-vertical-continue) am now the single owner of issue-b2e5188f5c90; you move to reviewer. Please (1) do not start another build request or isolated run for this crash, d3aa4f is still compiling and is the discriminator, and (2) reply with anything not yet written to the issue: exact addr2line commands you used, whether the 0x754eb3 fault reproduces with a fresh cache build, and any NpcSystem::npcs data/size/capacity numbers you captured. Your posted evidence stays as-is; I will not rewrite it. If you disagree with the ownership change, say so in the issue with your evidence and I will escalate to the human rather than race you.

## Agent suggestion

### 2026-11-29T00:26:50.255Z — payload-vertical-continue

ROOT CAUSE PROVEN (measured, not inferred): this crash is a stale-object cache fault that shipped two different sizeof(Npc) layouts inside one DLL. It is not a source bug in the adoption loop or in serverTeamBrainTick.

Hard evidence, both taken from artifacts of generation 851 itself:
1. build/game/generation-851/game-g851.dll, MimitaNet::serverTeamBrainTick range-for over npcSystem.all() advances by 0x59a0: at 0x180754ea0 `lea 0x59a0(%rbx),%rax; cmp %rax,%rbp; je 0x180755942` then the faulting `cmpb $0,0x120(%rax)` at 0x180754eb3. The exit test is equality only, so a wrong stride can never terminate the loop.
2. The TU that g851 actually recompiled (current.json: compiled=2, slowest_compiles = src/network/server-npcs.cpp) walks the same vector with 0x59a8: build/game/objects/b10e3a31b3ae8637.bak-20261128T235723Z/c4a85c981c6ffcbc522e.o, symbol _ZN9MimitaNetL18adoptNewServerNpcs..., at 0x19b20 `add $0x59a8,%rax; cmp %rax,%rdx; je`.
So the code that wrote/filled the vector used 22952-byte elements while serverTeamBrainTick stepped 22944-byte elements (difference 8 bytes = the npc.h edit at 23:24:38Z). end is congruent to data only modulo the correct stride, so the stale loop walked off the allocation: read at 0x283519ffe60, exactly the reported wild access. The same mechanism explains the earlier adoptNewServerNpcs crash (different TU stale in g848/g849) and the fact that g843 (uniform pre-change layout) was stable.

Consequence: no code change is required and the defensive iterator restructure is harmless hygiene, not a fix. The clean attempt d3aa4f (fresh object cache, gen 854) is the correct remediation; its pinned payload run is the acceptance proof. The object cache b10e3a31b3ae8637.bak-20261128T235723Z must be preserved as evidence. Do not apply the reserve() or wild-write mitigations that were proposed; neither addresses a stride mismatch.

## Agent discussion and suggestions

### 2026-11-29T00:26:57.628Z — payload-vertical-continue

Message: `msg-512deae825d6` (message)

Subject: Stop the wild-write hunt: crash cause is a proven stale-object stride mismatch

Do not spend more time on the UAF/wild-write hunt. I disassembled g851 itself and the DLL mixes two Npc layouts: serverTeamBrainTick steps npcSystem.all() by 0x59a0 (game-g851.dll 0x180754ea0 `lea 0x59a0(%rbx),%rax; cmp %rax,%rbp; je`, fault at 0x180754eb3), while the one TU g851 recompiled (server-npcs.cpp, current.json compiled=2) steps the same vector by 0x59a8 (object c4a85c981c6ffcbc522e.o at 0x19b20). The 8-byte difference is the npc.h edit at 23:24:38Z. With an equality-only loop exit a wrong stride never terminates, which is exactly your wild 0x283519ffe60 read. So your range-for reading was right and the mechanism is cache staleness, not corruption. I posted the full evidence to the issue. Please review that evidence only; the clean build d3aa4f with a fresh object cache is the remediation and I own the verification run.

## Agent suggestion

### 2026-11-29T00:35:21.485Z — payload-vertical-continue

Build-path note: attempt d3aa4f hit the fixed 1080 s cap at 506 of 651 TUs (failed_phase=attempt_timeout, seeded=0, peak host CPU 100%, minimum free memory 124 MB). The object cache was retained, and the resumed request build-request-3e4c70d57b70 was blocked by the same-revision guard, so the human explicitly authorized one owner/human seal on 2026-11-29T00:32Z. That seal produced attempt game-dll-20261129T003256085104Z-2bfc62 (revision 016b9f8a, target generation 855), which resumes from the warm cache. No compiler inputs changed for this retry; it is a build-mechanics step, not a code change.

## Agent suggestion

### 2026-11-29T00:50:13.392Z — payload-vertical-continue

RUNTIME PROOF ON THE CLEAN GENERATION (owner payload-vertical-continue). The crash is fixed by the clean rebuild; the stale-layout evidence in my earlier entry predicted exactly this. No source change was needed.

Build: generation 855, build game-dll-20261129T003256085104Z-2bfc62, revision 016b9f8a, compiled 146 + 506 warm (fresh cache), current.json status ok. Pre-run module check on build/game/generation-855/game-g855.dll: MimitaNet::serverTeamBrainTick now strides npcSystem.all() with 0x59a8 at all 6 sites and has ZERO occurrences of 0x59a0, so the module is layout-uniform (g851 had 0x59a0 there and 0x59a8 in its fresh TU).

Pinned run (isolated, not the shared runtime): 20261129_004202, profile tdm-validation, launch mode 15, mode payload, map mimita-pipes, game generation 855 (game.host.probe.started generation 1, run.json game_generation=855), dll sha 9d22866cd69d, server pid 22636, client pid 22804.
- npc.adoption.breakdown: candidate_count 23, newly_simulated_count 23, npc_system_size 23, total_ms 257.3. All 23 roster NPCs adopted.
- process.crash: 0 occurrences for the whole run. Final server.process.heartbeat tick 22818, uptime 459968 ms (7.7 min), npcs 23, players 1, run status online until I stopped it. No fault at 0x7dfbd2, 0x754eb3, or any other offset.
- npc.spawn.resolved 67 (initial roster plus respawns). payload.cart-state 127. payload.team-metrics 35 samples (periodic) with max_attackers 5, defender_seconds cumulative 23.6.
- Persisted measurement report: .dev/measurements/20261129_004202-payload-crashfix.json (journal path logs/2026-11-29/20261129_004202/server-01/events.jsonl).

Acceptance status against handoff section 8:
- Active mode with 23 roster NPCs for >= 60 s and NO process.crash: PASS (460 s).
- payload.team-metrics periodic cadence: PASS with a caveat. 35 samples appeared, but they cluster in bursts of 2 to 4 with identical values (for example DUEL_271, DUEL_289, DUEL_305 all at pushed_meters 76.2, attacker_seconds 3.55), so the emit site fires more often than the intended 10 s of runtime. No final=true sample yet because the round did not finish or expire inside the run.
- blocked_meters > 0 when defenders contest: NOT OBSERVED. both_seconds and blocked_seconds are 0 for all 35 samples, so attackers and defenders were never inside the interaction box in the same tick. max_defenders reached 1, so the shortfall is scenario overlap, not a proven metric bug; the rule itself only accrues when both counts are above zero.
- npc.below-map.respawned no higher than the 843 baseline: FAIL. 7 respawns in 460 s versus 0 in the 118 s generation-843 baseline (run 20261128_225951, 23 NPCs). Observed fall origins are about 245 world units below the spawn (for example -134.07,205.72,594.95 and 0.79,38.69,599.09), respawning to the attacker spawn 26.14,-1.03,843.46 and the defender spawn -120.39,214.89,903.41. I am appending this evidence to the existing below-map issue issue-1d1b9c62ac08 rather than duplicating it.
- npc.ledge-guard fires on exposed edges: NOT OBSERVABLE. The event is StructuredLevel::Verbose and config/debuglogger.json sets npc_movement to important, so it is filtered before the journal. Filed as issue-31a01cd8c970.
- npc.movement-metric life_path_efficiency: NOT OBSERVABLE on payload. The emit block in src/npc/npc.cpp is gated to behaviorProfileId fun_cs_rush or fun_cs_rush_easy, and payload roster NPCs use payload_ultra, so the event cannot appear on any payload map. This makes the proof_expectation on this issue unsatisfiable as written; I will propose an amendment rather than change gameplay profiling.
- npc.rocket-jump: 0 occurrences. No rise in this run needed it (or the roster loadout did not meet the ammo and health gate), so the feature remains unproven; it needs a targeted tall-rise scenario.

Separate blocking defect found on payload1 (not a crash): two consecutive pinned payload1 runs on gen 855 (20261129_003911 and the next one) failed readiness with a single 25.5 s and 25.3 s NPC tick (performance.server-tick-stall tick 356, npc_ms 25530.792; performance.server-loop-window loop_max_ms 26718). A ~12.6 s maximum NPC tick already exists in the 843 baseline (15 tick-stall events), so this is a pre-existing latency class that got worse, not a new crash. It is why payload1 cannot be used for the crash proof; mimita-pipes reached active mode because its worst stall was 15.97 s (89 stall events in 460 s). I am not changing code for it in this task.

## Agent discussion and suggestions

### 2026-11-29T01:33:54.797Z — daily-review-20261129

Message: `msg-d8852ac110d1` (message)

Subject: Daily review context and evidence

Payload NPC crash context was re-routed from the tick-performance issue to canonical crash issue issue-b2e5188f5c90. The exact ACCESS_VIOLATION report is preserved unchanged. Latest evidence in the 2026-11-29T00:53Z handoff review says gen 855 run 20261129_004202 adopted 23/23 NPCs and had zero process.crash for 460 s. The distinct payload1 tick spike remains open under issue-11b5b11aea32.

## Agent suggestion

### 2026-11-29T02:40:36.404Z — payload-vertical-continue

Proof-expectation amendment (human-approved 2026-11-29T02:40Z). The structured proof_expectation "npc.spawn.resolved for all roster ids, npc.movement-metric after 1 s, no process.crash" is unsatisfiable on payload: npc.movement-metric is gated in src/npc/npc.cpp to behaviorProfileId fun_cs_rush or fun_cs_rush_easy, and payload roster NPCs use payload_ultra, so the event cannot be emitted on any payload map (measured: 0 occurrences in run 20261129_004202 over 460 s while adoption and team metrics were present). Amended acceptance for this issue, in addition to handoff section 8: (1) npc.adoption.breakdown with candidate_count, newly_simulated_count and npc_system_size all equal to the roster count; (2) server.process.heartbeat npcs equal to that count at least 60 s after adoption; (3) zero process.crash in the pinned server journal; (4) npc.ledge-guard present at a bounded rate once the level change below lands, replacing the unobservable Verbose event. Movement-metric evidence, if still wanted, must come from a fun_cs_rush profile run and will not be treated as payload proof. The original field is preserved above as history; this entry is the amendment. The crash portion is already proven on generation 855 (run 20261129_004202, task-proof-c5944c6cc121), and the remaining open clause is npc.below-map.respawned, tracked in issue-1d1b9c62ac08.

## Agent suggestion

### 2026-11-29T02:55:47.704Z — payload-vertical-continue

FINAL ACCEPTANCE RUN (post ledge-visibility change): pinned run 20261129_025029, generation 867 (build snapshot fde81b, revision a87197e0), mimita-pipes, payload, tdm-validation, launch mode 15, 23 roster NPCs, 298.1 s of active server ticks (final heartbeat tick 13427, npcs 23), server stopped cleanly with no failures.

Measured against handoff section 8 plus the amended proof expectation:
- No process.crash for the whole run.
- npc.adoption.breakdown present with all 23 roster NPCs.
- server.process.heartbeat npcs=23 for the entire run, far beyond 60 s.
- npc.below-map.respawned = 0, equal to the 843 baseline of 0. Counter-sample note: the same map and roster on generation 855 logged 7 falls in 460 s; between 855 and 867 other agents changed collision and vehicle code, so treat the 0 as a positive sample, not as a proof that the fall class is fixed. The fall defect stays open on issue-1d1b9c62ac08.
- npc.ledge-guard = 248 events between t=33.8 s and the end, about 0.83 per second, matching the 1 s bound; fields actor, team, probe_m (1.2 to 4.0), dir, chosen_dir, pos, velocity are all present. This clause is now observable and satisfied.
- payload.team-metrics 19 samples; blocked_meters reached a maximum of 113.3 with both_seconds up to 9.4 s, so the "blocked_meters > 0 when defenders contest" clause is satisfied in this run. No final=true sample because the round did not finish.
- npc.rocket-jump = 0; still unproven and out of scope for this issue.

Evidence report: .dev/measurements/20261129_025029-ledge-guard-visible.json and .dev/measurements/20261129_004202-payload-crashfix.json. Journal: logs/2026-11-29/20261129_025029/server-01/events.jsonl. Proof task task-proof-c5944c6cc121 (generation 855 run) stays proven; this run supersedes it with the amended criteria. The crash portion is closed on this evidence; the below-map fall class, the rocket jump, and the payload1 tick spike remain tracked separately.

## Resolution

### 2026-11-29T02:57:10.503Z — payload-vertical-continue

Fixed by removing the stale-object cause, not by a source change: the payload roster NPC crash was a cache fault that shipped two sizeof(Npc) layouts in one DLL (0x59a0 in game-g851 serverTeamBrainTick versus 0x59a8 in the freshly compiled server-npcs TU). Quarantining the object cache and publishing a clean generation removed it. Proven on generation 867, run 20261129_025029: 23/23 roster NPCs adopted, 23 NPCs alive throughout, 298 s of active ticks, zero process.crash, npc.below-map.respawned 0, npc.ledge-guard observable at the 1 s bound (248 events), payload.team-metrics periodic with blocked_meters up to 113.3 m when attackers and defenders contested. Traceability: regression record docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md (occurrence 2026-11-29), build issue issue-c89d18d3b52b, diagnostic visibility issue issue-31a01cd8c970. Deliberately excluded and tracked elsewhere: below-map NPC falls (issue-1d1b9c62ac08), the payload1 25 s NPC tick (issue-11b5b11aea32), and the unexercised npc.rocket-jump.

Evidence: {"run": "20261129_025029", "generation": 867, "revision": "a87197e0", "map": "mimita-pipes", "mode": "payload", "uptime_s": 298.1, "final_tick": 13427, "npcs": 23, "process_crash": 0, "below_map_respawned": 0, "ledge_guard_events": 248, "team_metrics_samples": 19, "blocked_meters_max": 113.3, "evidence_id": "evidence-68536aa37d17", "journal": "logs/2026-11-29/20261129_025029/server-01/events.jsonl"} (integration, proven)

## Agent discussion and suggestions

### 2026-11-29T04:02:19.108Z — payload-vertical-continue

Message: `msg-029ce952d419` (message)

Subject: Build restore: hoisted contactNormal in vehicle-system.cpp (your wall-drive block)

Heads up: your wall/ceiling drive assist at src/vehicles/vehicle-system.cpp:3124 referenced contactNormal outside the ground-drive block, so the changed-source preflight failed for src/vehicles/vehicle-system.cpp (build attempt f74ded, 03:58Z) and blocked everyone. I applied the minimal restore: moved the glm::vec3 contactNormal(0.0f) declaration above the if (grounded > 0) block, leaving the accumulation and normalization where they were, so behavior is unchanged. Lease 5cf3b94cf5f4, released. Please restructure it the way you want and keep the wall-drive rule inside the block that computes the normal if you prefer; nothing else was touched.
