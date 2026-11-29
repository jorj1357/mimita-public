# Daily implementation and runtime evidence review — 2026-11-29

Review window: 2026-11-28 snapshot through 2026-11-29 01:45 UTC. This review compares intended work with source, build, runtime, and acceptance evidence. A successful build is not treated as proof of visible behavior.

Previous snapshot: [20261128_0300-daily-implementation-runtime-evidence-review.md](../2026-11-28/20261128_0300-daily-implementation-runtime-evidence-review.md).

## What moved from attempted to proven

| Work | Tried / intended | Evidence now available | Still open |
|---|---|---|---|
| Payload server NPC roster crash | Spawn the complete NPC roster without a server access violation. | Root cause was a stale object cache mixing `Npc` layouts with strides `0x59a0` and `0x59a8` in one DLL. A cold cache rebuild published generation 855. Pinned run `20261129_004202` on `mimita-pipes` / `tdm-validation` adopted 23 of 23 NPCs, simulated all 23, and recorded zero `process.crash` events over 460 seconds (server PID 22636; final tick 22818). Proof task was verified. Detailed evidence: [Payload crash investigation](20261129_0053-payload-npc-crash-root-cause-stale-layout-and-clean-proof.md). | This verifies the server roster crash fix for that pinned scenario. A separate NPC tick reached 25.5s versus a 12.6s gen843 baseline in two reproductions; below-map respawns were 7 versus baseline 0; movement metrics and rocket-jump remain unproven. See `issue-11b5b11aea32`. A separate client-side Payload join UAF fix built gen809 but still lacks end-to-end join proof. |
| Rocket League held-boost smoothness | Keep boost held through corners; avoid jitter, leaving the map, or settling in unintended states. | Across gen855–862, the straight path had zero recorded penetration/jitter; later geometry changes reduced raw-normal jitter. The gen862 run `20261129_013508` recorded raw-normal jitter count 0. | The corner still crossed the floor/ramp seam: 7 client and 6 server `vehicle.out_of_world` events, penetration around x=-30/y=-37.7, and max attitude penetration around 0.34–0.49m. The `jitter.verdict` had 334 vehicle samples, lag max 0.4995m and acceleration max 0.8118m; it returned `matches=false` on duration. Thus raw-normal jitter 0 is not a zero-jitter acceptance result. The active follow-up is `issue-6ef0214ec7c1`; related defect evidence is in `issue-e5a086b0a441` and [the boost recovery log](20261129_0110-rl-boost-hold-underground-recovery.md). No human gameplay acceptance. |
| TDM squad focus fire | Reduce NPC target/focus churn while retaining player targeting. | In a 130-second before/after comparison, target/focus changes fell from 4,248 to 630 (about 85.2% fewer). | Long-range client limits the proof; human damage/feel acceptance is not established. The existing proof record is now stale after source changes. |
| Animation editor M1 | Show and operate the first editor panel in a pinned client. | Gen850 runtime showed the M1 panel; Play/Step/Stop/gizmo button actions were injected and editor events recorded. | Human visual acceptance remains pending. M2 editable clips and gait/absolute-arm work are not proven as runtime behavior in the reviewed evidence. |

## Build wait: what actually happened

The user's roughly 17-minute wait corresponds to cold-cache attempt `game-dll-20261129T001258503932Z-d3aa4f`: it reached the 1,080-second timeout after compiling 506 of 651 translation units (the sequence summary reported 502). Seven workers were active; mean CPU was 79.1%, peak 100%, and minimum available RAM was 124.3 MB. Maximum per-TU queue wait was 1,018.48 seconds. This was a slow, resource-heavy cold rebuild after quarantining an untrusted object cache, not an idle or frozen build UI. The evidence and user's timing question are recorded in `issue-a6890271d414`.

The warm retry `game-dll-20261129T003256085104Z-2bfc62` completed in 275 seconds, compiling 146 and skipping 506 TUs, and published gen855. The full rebuild was needed because the cache had already produced a mixed-layout DLL; trusting the remaining cached objects would risk repeating the crash. Future prevention is proposed, not implemented: cache keys should account for transitive header/layout identity, and timed-out builds should resume from validated retained work. The cached C4 symbol preflight added on 11/28 catches missing-symbol/TU-drop failures, but it does not prove struct-layout consistency.

## Quiet-time issues and build observability

This review found four newly captured resource-measurement gaps and appended their evidence once to `issue-136d4553ff92`, then notified `build-coordinator`:

- Gen860 success `e71ebb`: 60.219s, 12 logical CPUs, mean host CPU 61.017%, peak 75.1%, minimum available RAM 2.92 GB; paired isolated run `20261129_011734` had arena2, 0 NPC and a client one-second window of 174.8 FPS with 132/175 frames over 4.167ms.
- Gen860 blocked attempt `072576`: resource gate stopped work before compilation at 36.906s; mean host CPU 92.42%, peak 99.6%, minimum available RAM 1.07 GB; paired run `20261129_012128` had arena2, 0 NPC and client one-second window 176.2 FPS with 124/177 frames over budget.
- Gen861 success `4d90d3`: 48.0s, mean host CPU 61.988%, peak 80.8%, minimum available RAM 1.87 GB; there was no paired runtime/journal sample.
- Gen862 success `8a1aa9`: 18.484s; no matched prebuild baseline, host commit-charge/limit, or journal-aligned workload/frame/tick metrics.

These are resource context and telemetry gaps, not matched performance improvements. The one-second FPS windows are diagnostics, not frame-budget acceptance. Latest dev-loop status at review time had game DLL generation 862 but the shared EXE remained stale at artifact `2026-11-29T00:39:01.809092Z:020dd0e...`; the root runtime was not running. `evidence-watch list` showed no active game processes. The isolated runs reviewed here were stopped; no process was adopted, stopped, or relaunched by this review.

The user's request to do useful review work while builds wait is now linked to `issue-91e3384b219b`. The existing latency spec already says to continue independent review during waits. A measurable review-while-waiting proposal exists; it has not yet been established as a recurring scheduled daily process.

Coordination backlog grew since the prior snapshot: the latest captured dev-loop view showed 570 open issues, 112 unproven proofs, 47 stale proofs, and 38 coordination conflicts (counts are a point-in-time status, not daily deltas). The extra daily-review issue work surfaced stale TDM proof and resource-attribution gaps without starting another build.

## Overall status

The Payload roster crash has a strong pinned runtime proof after a cache-related fix. Held-boost corner smoothness remains blocked by a floor/ramp geometry seam despite fewer raw-normal jitter samples. TDM focus churn improved in a bounded comparison, while human acceptance and current proof freshness remain open. Animation M1 has runtime interaction evidence but no human visual acceptance; M2/M3 remain unproven. The latest DLL is gen862, but the shared EXE was stale at the time of review. Build-cache integrity, slow cold-cache recovery, performance telemetry alignment, and a dependable daily snapshot cadence remain useful follow-ups.
