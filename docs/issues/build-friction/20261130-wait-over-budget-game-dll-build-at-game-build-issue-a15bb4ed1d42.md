# issue-a15bb4ed1d42: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (real-build; detector-behaving-as-designed; evidence build_id/generation/reason inaccurate)

### 2026-11-30T06:11:53.866Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-fd24ed351b73) at 2026-11-30T06:10Z. Read-only: no source edit, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE CHECK (observability/friction record, not a behavior claim)
- wait_id game-dll-build:2026-11-30T05:49:30.564Z, stage game_build, elapsed 60.294s, started_utc 2026-11-30T05:49:30.564Z, request_ids [build-request-69c219aab1a9].
- Exactly-once half SATISFIED: exactly 1 issue carries this wait_id (this issue) and exactly 1 wake request exists (.dev/agent-wake/requests/wake-fd24ed351b73.json, created 2026-11-30T05:50:31.377Z). The wake retried codex->opencode after the first adapter exited; that is one request, not a duplicate wake.
- Evidence-fields half only WEAKLY satisfied: build_id / generation / reason do not identify this occurrence (see EVIDENCE-QUALITY DEFECT). readiness ready=true, score 8, missing=[].

ROOT CAUSE OF THE WAIT (this is a real build, not a no-op and not a stalled stage)
- Matched attempt: game-dll-20261130T054930575107Z-c37512 = generation 928, revision 7b65a2941aeedc16f87fc75156c3c761e9f9342c1ed61dc02cadad154b207170, exit_code 0, success=true, no_op=false. build.started 05:49:30.637Z, build.completed 05:54:06.339Z.
- Real wall time 275.786s. Phases: compile 254.981s, link 4.505s, object_scan 6.608s, publish 0.419s; queue_wait_max 240.676s, queue_wait_mean 138.129s. Compiled 16, skipped 642.
- Changed inputs: src/combat/melee-client.cpp, src/combat/weapon-melee-config.cpp, src/combat/weapon-melee-config.h, src/network/multiplayer-interpolation.cpp. The build note (anim-editor-return, "Complete the action phase pose contract so authored actions settle to idle after recovery") expected 240s; actual 275.786s = overrun +35.786s.
- Slowest TUs: melee-client.cpp 37.255s (preprocessing 17.49s, parsing 24.29s); weapon-melee-config.cpp 36.449s (template instantiation 15.20s, overload resolution 14.48s); weapon-viewmodel.cpp 25.314s; weapon-json-config.cpp 20.274s; scenario-recorder.cpp 19.161s.
- The 60.294s wait fired ~60s into the compile phase while melee-client / weapon-melee-config were still compiling and later TUs were queued up to 240.7s. The build progressed normally the whole time. The detector fired as designed against a fixed 60s budget that is below this build's own 240s note estimate and its 275.8s actual wall time.

EVIDENCE-QUALITY DEFECT (first divergence from the issue's own acceptance)
1. build_id in the issue evidence is 2026-11-29T23:30:59.272025Z, the prior EXE/artifact build (state latest_build_id), not this DLL attempt. Same defect class documented in the immediately prior sibling review issue-c8cf1f07407f.
2. generation is recorded as 927, but the in-flight attempt published generation 928 at 05:54:06. 927 was the last published generation at detection time (from the previous attempt d42eda); the field is a stale pre-publish snapshot, so it does not name the build that overran.
3. reason is the last 240 chars of the most recent [GAME_STAGE] line; here a truncated compiler_timing fragment ending in ..."tree FRE":0.31 ... (a 0.31s GCC phase). That is misleading evidence for a 275s compile overrun, and matches the 240-char stale-fragment behavior in issue-c8cf1f07407f.

RESOURCE EVIDENCE (directly observed for this attempt)
- admission phase status=block, blocker high_cpu "100% host CPU > 90%" (host_cpu_percent 99.7, ram_available_mb 1521.2, admission_mode=warn).
- Build resource sampling: 272 samples over 275.8s; mean_host_cpu_percent 67.86, peak_host_cpu_percent 99.87, minimum_available_memory 1343.4 MB (1.4086e9 bytes). runtime_alignment=unavailable (fresh server/client journal not matched), so in-game workload is unknown.
- Inference (labeled as inference): high host CPU contention likely inflated queue_wait_mean (138s) and the slowest compile times; the aligned runtime workload is unknown, so host pressure is not a proven cause. This is the build-resource-sampling gap class (host_commit_charge + journal_aligned_live_mode_workload unavailable).

HEADER FANOUT
- src/combat/weapon-melee-config.h changed with no recorded fanout. Postmortem cache_invalidations show ~13 dependent TUs recompiled because "dependency newer than object: ...weapon-melee-config.h". Postmortem suggestion: run dependency_graph.py --affected and pass --header-fanout.

RECURRENCE
- Same over-budget game-dll-build class as umbrella issue-136d4553ff92, issue-d220df93f7cb, and sibling issue-c8cf1f07407f (which already references this issue). Treated as one occurrence of the existing class; no duplicate issue created. This review adds the concrete real-build + host-contention + shared-header case to the class.

RECOMMENDATIONS (owner build-coordinator / umbrella issue-136d4553ff92; no fix claimed here)
1. In check_wait_budget() game-dll branch, populate first-class build_attempt_id, revision, and generation from the parsed build payload instead of self.latest_build; keep generation null until it is known (fixes build_id=prior-EXE and the stale 927).
2. Replace the 240-char raw tail with a structured last-stage summary (name/state/elapsed) and emit a compile-phase heartbeat so `reason` is current and readable when the budget fires.
3. Decide whether a legitimately progressing multi-TU compile should trip a flat 60s "stall" budget, versus a progress/percentage or note-expected_seconds-scaled budget. This changes wait policy (shared authority) and needs the owner/human decision; this agent did not change it.
4. Require --header-fanout for shared combat headers such as weapon-melee-config.h so cache-invalidation cost is visible in the build note.

CONFIDENCE
- High: real-build identity (gen 928, 275.786s, success), stage timings, queue waits, exactly-once issue+wake, and the build_id/generation/reason mismatches (artifact + code observation).
- Medium: magnitude of host-CPU contribution to wall time (samples exist, runtime workload unaligned).
- No runtime/behavior proof applies to this observability record; this agent requested no build or test run.

Evidence paths: .dev/build-timings/game-dll-20261130T054930575107Z-c37512.jsonl; .dev/build-timings/game-dll-20261130T054930575107Z-c37512.json; .dev/build-timings/game-dll-20261130T054930575107Z-c37512.resource.jsonl; .dev/agent-wake/requests/wake-fd24ed351b73.json; .dev/agent-wake/events.jsonl; build/game/current.json; build/game/ready.json.
