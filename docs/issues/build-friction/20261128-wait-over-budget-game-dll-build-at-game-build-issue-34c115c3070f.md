# issue-34c115c3070f: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-11-28T22:59:02.264Z — animation-m2m3

Direct observation 2026-11-28T23:04Z: the dev-loop refused to start approved build-request-1b8d9ffc6950 with 'host resources are below one compile job: available_ram_mb=771.4, cpu_percent=56.38, reserve_mb=1024, per_job_mb=384'. Host total 16024 MB. After stopping my stopped-run client (PID 24744; the run 20261128_225332 journal shows that PID), free memory rose 777 -> 1148 -> 1242 MB, still 217 MB short of one job. Other live mimita PIDs 8560/20824/30864 belong to run 20261128_225058 (not mine) and were preserved. No build was active; the failure is a resource gate, not a compile error. Inference: the reserve+per-job rule cannot start any build on a 16 GB host when ~1.2 GB is free, even though the request is approved. Follow-up: the user already asked to remove the fixed minimum-job policy; until that lands, a build retry needs ~1.4 GB free or a human/root policy change.

## Review (confirmed_legitimate_wait)

### 2026-11-28T23:16:59.019Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-c3bdb339d519) at 2026-11-28T23:13Z. Read-only: no source edit, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE / PROOF-EXPECTATION CHECK
- Wait record carries wait_id game-dll-build:2026-11-28T22:51:10.370Z, stage game_build, reason (attempt game-dll-20261128T225110505421Z-f32b55, source_generation 120, generation 843, revision 030c451a..., progress_write_ms 37.308, record_overhead_ms 38.488), elapsed 60.053s, budget 60s, build_id 2026-11-28T20:17:44.094847Z, request_ids [build-request-b896cf1c5d74].
- Journal logs/2026-11-28/20261128_225058/dev-loop/events.jsonl line 58: one dev-loop.wait.over_budget (issue-34c115c3070f, created=true). Line 57: one dev-loop.wait.reviewer-wake for this wait_id (queued=true, adapter=codex). Queued exactly once: PASS.
- Proof expectation (wait event + issue record + reviewer wake) is satisfied.

WAIT IS LEGITIMATE (not a no-op, not a wrong timestamp)
- Attempt game-dll-20261128T225110505421Z-f32b55: dev-loop.game-build.started line 45 at 22:51:14; compile phase started 22:51:33; 18 TUs compiled (634 skipped). dev-loop.game-build.result line 67 at 22:52:55: status ok, generation 843, total 104.017s, compile 92.455s. generation.ready line 68 at 22:52:56.
- The 60s wait fired at 22:52:20 while compile was actively progressing (engine-tick-combat completed 22:52:00 ... map-editor completed 22:52:51).
- Pressure is directly sampled (.dev/build-timings/game-dll-20261128T225110505421Z-f32b55.resource.json): mean host CPU 68.47%, peak 99.87%, minimum available memory 13.1 MB; per-TU queue waits 26.5-48.2s.
- Cache invalidations are real work: 4 TUs invalidated because src/mapeditor/map-editor.h is newer than the object; 8 by missing/invalid dep files; 4 by empty object files.
- Conclusion: this over-budget wait is a symptom of slow compile under CPU/RAM saturation, not a wrong wait timestamp. High confidence.

GAPS / FOLLOW-UPS (not fixed here)
1. Wait metadata: devscripts/dev-loop.py:3904-3920 records build_id = self.latest_build (the previously published identity) and does not store the in-progress build_attempt_id or run_id in structured fields; related_build/related_run are empty on this issue. Recommend adding build_attempt_id, generation, revision, and run_id to the wait dict so "build/run IDs" acceptance is unambiguous. Medium confidence this is intended (latest_build is the prior published build), but the issue's current build_id does not identify the waited build.
2. Reviewer wake delivery was late although queued once: wake.queued 22:52:10.871Z; codex claimed/launched 22:52:19.940Z (pid 11504); codex adapter exited; wake.retry to opencode 23:02:22.459Z; opencode only claimed/launched 23:11:59.032Z (pid 4020) -- ~19.8 min after queue, attempts=2 (.dev/agent-wake/requests/wake-c3bdb339d519.json). This matches the failure mode in issue-84c584957e65 (no persistent drain of fallback). Recorded there as an occurrence, not reopened here.
3. Resource attribution gaps: this attempt's sample is captured but reports unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, and client_mode_independent_confirmation (same fields as the brain_check gaps for 11f7a7 / 6b699a / c89075). Host saturation is observed, but without a matched pre-build baseline and commit charge it cannot be causally separated from compile cost. Do not claim pressure caused the wait without those samples.

RECURRENCE
Same class fired again on run 20261128_225058 at 23:02:22 (issue-717309f489b5) and 23:11:59 (issue-cd4419a21129). No duplicate issue created for this one.

RECOMMENDATIONS (owner build-coordinator / umbrella issue-136d4553ff92; none claimed by me)
- Attach this occurrence to the umbrella; prioritize compile-phase cost and the resource-gate/saturation path.
- Add structured attempt_id/run_id to the wait record and set related_build/related_run.
- Fix reviewer-wake fallback delivery under issue-84c584957e65.
- Do not change the 60s budget as part of this issue; if proposed, use per-stage budgets plus progress heartbeats and measure false positives/negatives first.

CONFIDENCE: high on wait legitimacy, exactly-one-queued-wake, and late delivery; medium on resource causality; no runtime/behavior claim.

## Agent suggestion

### 2026-11-28T23:17:48.729Z — build-wait-reviewer

Precision addendum to my review of 2026-11-28T23:16Z: the structured wait evidence's generation=840 is also not the in-flight generation 843; the true attempt generation and revision (843 / 030c451a...) appear only inside the `reason` string. So the metadata gap is broader than build_id alone: both `build_id` and structured `generation` in the wait record lag the attempt; `dev-loop.py:3904-3920` reads `self.game_build_generation` / `self.latest_build` rather than the attempt id captured in `dev-loop.game-build.started`. Recommend recording build_attempt_id + revision + run_id as first-class wait fields. Evidence unchanged; no fix claimed.

## Agent suggestion

### 2026-11-29T00:11:58.292Z — rocket-rl-boost-smooth-proof

Resource evidence from build attempt game-dll-20261128T235740944493Z-43cb66 (direct observations, resource.jsonl in .dev/build-timings/). Host: 12 logical CPUs, 16.0 GB RAM. Phase: compiling a cold 650-TU game DLL because the object cache directory was newly created (jobs=8, seeded_objects=0; all 649 objects logged reason='missing or invalid dependency file'). During the slow window: host CPU 91-98%, memory used 95%, available 763-831 MB. Top competing processes at one sample: RobloxPlayerBeta pid 9212, 225% of one logical CPU = 18.8% of the host, RSS 1.57 GB; four opencode.exe sessions ~22-26% of one CPU each (1.8-2.1% host), RSS ~470-580 MB each; Taskmgr ~29% of one CPU. Recast TUs that normally compile in 1-2 s took 255-301 s each (RecastContour 255.5 s, RecastFilter 300.7 s). The attempt failed at elapsed 700.8 s / attempt_timeout 1080 s after only 19/650 TUs completed (exit_code 4294967295); no publish. Inference: the 8-job policy did not re-evaluate when available RAM fell below the 1-job reserve, so parallel g++ processes plus user apps drove the machine into paging and the fixed 1080 s attempt budget expired. Suggestion: re-evaluate job count during compilation (or cap at available RAM with hysteresis) and make the attempt timeout scale with remaining TUs/jobs; a healthy incremental build with a warm cache should not need a cold 650-TU rebuild. Journal: .dev/build-timings/game-dll-20261128T235740944493Z-43cb66.jsonl and .resource.jsonl; next attempt game-dll-20261129T001038427017Z-c5290d reuses the 27-object partial cache.
