# issue-2bd3148b1183: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-true-positive-wait-on-progressing-165-TU-rebuild; wake-once-ok-and-within-target; attribution-stale/null; reason-truncated; journal-evidence-missing; per-occurrence-issue-policy-creates-duplicates)

### 2026-11-29T22:09:45.415Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-80c64529c32c) at 2026-11-29T22:09Z. Read-only: no source edit, no file claim, no build/test started, no process stopped, no fix claimed, issue not closed. All prior text preserved.

ACCEPTANCE / PROOF
- Issue record complete and ready: wait_id game-dll-build:2026-11-29T21:57:23.778Z, kind game-dll-build, stage game_build, elapsed 60.791s vs budget 60.0s, started_utc 2026-11-29T21:57:23.778Z, request_ids [build-request-8ee4f9dc1660], source_generation 18, build_id 2026-11-29T21:54:01.275042Z, generation null. `issue readiness` missing=[] ready=true score 8/8; no registered proof task (`proof list --issue issue-2bd3148b1183` = []).
- Reviewer wake queued exactly once: durable `.dev/agent-wake/events.jsonl` has one `wake.queued` for wake-80c64529c32c / issue-2bd3148b1183 at 2026-11-29T21:58:26.503Z, then codex `wake.claimed/launched` 21:58:27.685/27.788Z, `wake.retry` "stale launched request recovered by scheduler" 22:02:54.907Z, opencode `wake.claimed/launched` 22:02:57.164/57.190Z (this activation); requests/wake-80c64529c32c.json attempts=2. There is one queued request with adapter fallback, not a duplicate wake. Queue-to-usable = 270.687s (~4m31s), within the <=5 min target, so this occurrence does NOT reproduce late dispatch. The one-launch target is still not met (two `wake.launched` rows for one wake id; tracked by issue-84c584957e65).
- Exactly one issue exists for this wait_id (searched all build-friction issues by evidence.wait_id); wait_id dedupe held.
- The journal half of the proof expectation is MISSING: no `dev-loop.wait.over_budget` or `dev-loop.wait.reviewer-wake` row for this wait_id or issue id exists in any logs/**/dev-loop/events.jsonl or `.dev` journal. The active daemon run dir is logs/2026-11-29/20261129_214849, an isolated test run whose dev-loop/events.jsonl contains only `dev-loop.parallel-run.started/ready` rows and no events_path; `.dev/dev-loop-console.log` last write is 2026-11-29T00:00:34 local. record_runtime_event returns early when self.events_path is empty (dev-loop.py:2347-2374), so the wait/reviewer-wake rows were not retained with the issue. Same class as issue-6e2d7b91e7d9; unknown whether written to a pruned journal or never written.

MATCHED ATTEMPT / TRUE POSITIVE (not a stall)
- In-flight attempt game-dll-20261129T215723795515Z-31d55b, build.started 2026-11-29T21:57:23.853Z, revision fadf1e110959c58cadcd783c34f9facd463fe9eae654d946c89e76f0d9e954c9, source_generation 18, target generation 906; request build-request-8ee4f9dc1660 (why: gamemode.lifecycle.classified diagnostic retry). Artifacts .dev/build-timings/game-dll-20261129T215723795515Z-31d55b.{jsonl,resource.jsonl} and .context.json; the .json summary does not exist yet because the build was still running at review time.
- At the 60.79s trigger (resource sample elapsed 61.0s): phase=compile, completed 499/658 (493 skipped, 6 compiled), host CPU 96.34%, available memory 1,617.5 MB (89% used). Active TUs already had queue_wait 31.5-49.7s.
- At resource elapsed 679.6s: phase=compile, compiled 24, skipped 493, 141 of 165 uncached TUs still pending, host CPU 89.06%, available 1,467.8 MB; TUs were still completing (latest completed src/devtools/scenario-commands.cpp at 22:08:09.862Z).
- Per-TU compile durations were 263.7-270.4s for the first wave (weapon-fire-damage/hit/spyknife), queue_wait grew to 585.9-602.2s, and a later TU took 34.9s. The build is a ~165-TU rebuild on a saturated host, so it will run far beyond 60s; the wait is a genuine >60s build that was actively progressing, not a hang.
- Resource sidecar: 602 samples at ~1s, 12 logical CPUs, mean host CPU 94.17%, peak 100%, minimum available memory 386.9 MB; top competing processes include RobloxPlayerBeta PID 28180 and four-five opencode.exe agents (~36-48% of one logical CPU each) plus the build/cc1plus jobs. No matched pre-build baseline, host commit limit, or journal-aligned runtime context is present in the sample set, so attributing the duration specifically to host pressure remains an inference, not proven causation (runtime_context run_id null / no server-client journals).

FIRST DIVERGENCE / DEFECTS
- Structured wait identity is stale and incomplete: evidence.build_id is the previously published artifact 2026-11-29T21:54:01.275042Z and generation is null, while the in-flight attempt (31d55b) and generation 906 appear only inside the free-text reason. Source: dev-loop.py:3908-3919 builds the game-dll wait from self.game_build_generation (set only on completion) and self.latest_build. Same class as issue-7d3dcfd7433b / issue-9a4503f6ed68.
- evidence.reason is a truncated mid-JSON tail (`78.691,"build_attempt_id":"game-dll-20261129T215723795515Z-31d55b",...,"record_overhead_ms":52.452}`), not a readable stage summary. Source: dev-loop.py detail=line.rstrip()[-240:]. Tracked by issue-6e08d89b55e3.
- Flat WAIT_ISSUE_SECONDS=60 (dev-loop.py:112-115) is below routine whole-game DLL cost (a known-good incremental build took 115.071s, generation 904) and far below this 165-TU rebuild (>680s and running). The check fires on nearly every non-trivial game-DLL build.

RECURRENCE / DUPLICATE POLICY (first policy divergence)
- 307 open issues carry the exact title "Wait over budget: game-dll-build at game_build": 21 new, 285 in_review, 1 assigned. Eight game-dll-build wait occurrences were created between 2026-11-29T20:18:52Z and 21:57:23Z; this one (21:58:24Z) plus sibling issue-b20b6d6005eb (21:45:04.857Z) and exe-build issue-4c1b5e3f6289 (21:51:38Z) alone.
- build_friction.py keys uniqueness on the per-occurrence wait_id (`_wait_issue` / `record_wait_incident` create a new issue when no issue has that wait_id), so every long build spawns a new issue and auto-wake. This directly contradicts the AGENTS "if the wait recurs, add the occurrence instead of creating a duplicate issue" rule and the reviewer prompt's instruction. The correct dedupe key is kind+stage (or the active batch/generation), with occurrences appended.

NEXT DISCRIMINATING CHECK (owner wake-proof-wait, issue-9a4503f6ed68; build duration build-coordinator, issue-136d4553ff92)
On one live game-DLL build that crosses 60s, require: (a) structured wait payload build_attempt_id + generation + stage equal the in-flight attempt (not latest published, not null); (b) one open issue per kind+stage with the occurrence appended, not a new issue, so a progressing build adds 0 new issue titles; (c) a real no-progress stall is still surfaced; (d) the `dev-loop.wait.over_budget` event is present in a durable journal with matching wait_id and issue id. Success = 0 new duplicate issues for a progressing build, structured identity equals the in-flight attempt, and the journal row exists.

CROSS-REFERENCES (do not re-file)
- issue-6e2d7b91e7d9 missing wait/reviewer-wake journal rows (this occurrence appended).
- issue-6e08d89b55e3 truncated reason (this occurrence appended).
- issue-9a4503f6ed68 wait-hook design / per-occurrence issue policy (duplicate count + suggestion appended).
- issue-136d4553ff92 build lifecycle and edit-to-active speed (this attempt's duration/queue data appended).
- issue-84c584957e65 reviewer dispatch (within target this time; two launches only).
- issue-e044a931c54b wait umbrella; issue-df524cc6a291 host-pressure build overrun.

CONFIDENCE
- High: field completeness/readiness, exactly-once wake queue, matched attempt, progressing/non-stall status, phase counts, per-TU and queue-wait numbers, host CPU/memory, stale build_id and null generation, truncated reason, missing journal rows, duplicate-class count and growth, dispatch within target.
- Medium: causal split between host contention and intrinsic rebuild cost (no matched pre-build baseline).

VERDICT: confirmed-true-positive-wait-on-progressing-165-TU-rebuild; wake-once-ok-and-within-target; attribution-stale/null; reason-truncated; journal-evidence-missing; per-occurrence-issue-policy-creates-duplicates.
