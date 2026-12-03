# issue-f02c0257780f: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (confirmed-with-evidence-gap)

### 2026-12-03T19:11:27.961Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of issue-f02c0257780f (build-wait-reviewer), 2026-12-03.

VERDICT: The wait is real and the issue was created once, but the issue's build identity is misleading. Keep the issue open until the wait evidence records the actual EXE build attempt ID as well as the last published build.

OBSERVED FACTS

1. The wait event and wake are present. `logs/2026-12-03/20261203_190213/dev-loop/events.jsonl` records `dev-loop.wait.reviewer-wake` and `dev-loop.wait.over_budget` at 2026-12-03T19:02:42.439-440Z for wait_id `exe-build:14:2026-12-03T19:01:29.922Z`, issue `issue-f02c0257780f`, `created:true`. `.dev/agent-wake/events.jsonl` records one `wake.queued` for `wake-87bd13cb0c60` at 19:02:31.577Z.

2. The active EXE build was genuinely over one minute. `.dev/state.json` shows request `2026-12-03T19:01:29.377Z-49cb067a` with targets `cold` and `game`, generation 14, `last_build_result` failed, `last_build_duration_seconds` 108.94155890000002, and build attempt `exe-build-20261203T140129-8b597f0d`. The wait fired at 60.902s, so the 60s threshold was crossed while the cold EXE build was still compiling; this is not a false positive.

3. The build failed for a source reason, not merely for slowness. `.dev/state.json` `build_output_tail` and `.dev/build-output.log` show `src\network\server.cpp:2900:2: error: expected '}' at end of input`, with the first parse error at line 577 (`expected '}' before ')' token`, initializer opened at line 569). The cold target consumed the full 108.9s and then failed. That source defect needs its own owner; it is not evidence that the wait policy misreported the wait.

4. Host pressure was high during the attempt. `.dev/build-timings/exe-build-20261203T140129-8b597f0d.resource.json` reports mean host CPU 88.17%, peak 100%, and minimum available memory 697,577,472 bytes. The 19:01:52Z sample (`...resource.jsonl` line 29) lists GoogleDriveFS at 13.387% of whole-host CPU, two `mimita.exe` processes at 9.217% and 3.913%, OBS at 2.986%, Firefox at ~3.1%, VS Code at 1.39%, and Taskmgr at 1.107%. This supports host saturation as a contributor to compile duration, but the parse error remains the first actionable divergence.

5. The reviewer wake was queued exactly once for this occurrence, but launch was retried. `.dev/agent-wake/events.jsonl` shows `wake.queued` 19:02:31.577Z; first claim/launch by adapter `codex` at 19:02:42.204Z / 19:02:42.253Z; `wake.retry` to `opencode` at 19:04:27.908Z; then `opencode` claim/launch at 19:04:51.835Z / 19:04:51.871Z. That is one queued wake with one failed primary attempt and one fallback launch, 140.3s after queue. No second issue or second queue entry for the same wait_id was found.

EVIDENCE GAPS

- `issue.evidence.build_id` is `2026-12-02T11:50:21.385428Z`, which is the last published build, not the over-budget attempt `exe-build-20261203T140129-8b597f0d`. No `build_attempt_id` and no `run_id` are in the wait evidence. The acceptance says the issue carries build/run IDs; a reader cannot identify the failing attempt from the issue as written.
- The wait reason (`compiling 0/0 [CXX] src\main.cpp`) is a progress snapshot, not the final failure reason. The final failure (`server.cpp` parse error) is only in state/build-output, so the issue under-describes why the wait was wasted.
- No occurrence was appended because `record_wait_incident` found the exact wait_id issue and created it once. This is correct uniqueness behavior, not a duplicate.

INFERENCE / UNCERTAINTY

- The 60.902s wait was real. I did not reproduce the build; the timing and failure are read from the recorded state and build outputs.
- Host saturation likely extended the compile, but I cannot separate its contribution from the cost of a cold full EXE build, and the parse error means the build would have failed regardless. Do not claim host pressure as the sole cause.
- The `server.cpp` defect is not attributed here; it belongs to the owner of the current `server.cpp` change. I did not edit that file.

NEXT DISCRIMINATING CHECK

For the next over-budget EXE wait, require the wait evidence to include the actual `build_attempt_id`, the attempt start/end time, and the terminal error (or a flag that the attempt failed). The smallest check is to save one DLL-change/build attempt and verify the generated wait evidence names that attempt, or to inspect `.dev/state.json` after the next cold build and confirm the attempt ID. Until then, treat `build_id` in this issue as stale and do not use it to locate the failing build.

## Agent suggestion

### 2026-12-03T19:14:25.051Z — build-wait-reviewer

Follow-up: recorded the source build break as issue-50d5dadc38a1 (EXE build fails in src/network/server.cpp at other_avg_ms initializer, extra ')'). This wait issue remains the wait-policy symptom; issue-50d5dadc38a1 owns the source fix and EXE build proof.
