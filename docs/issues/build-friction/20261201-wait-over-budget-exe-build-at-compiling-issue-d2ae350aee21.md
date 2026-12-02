# issue-d2ae350aee21: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget

## Recovery follow-up — 2026-12-01

- The cold retry at 19:36Z failed on a real compile error in
  `src/debug/structured-log.cpp`: it called `vehiclePhysicsTraceEnabled()`, a
  `static` helper defined only in other translation units. The caller now reads
  the logger's own atomic trace toggle.
- The 19:46Z cold retry then published successfully (build
  `2026-12-01T19:46:35.199929Z`, source generation 15): 1 TU compiled, 86
  skipped, 18.72 s total. The build progress showed live capacity changing
  4→3→4 as available RAM moved 2741.6→2335.5→2733.9 MiB. This verifies that
  live admission resized during this build; it does not establish a general
  speedup.
- Runtime launch was verified on that build in Vehicle Arena free play
  (`rl_arena`, run `20261201_194744`). A follow-up runtime check found the
  `vehicle_physics` trace category still emitted no `vehicle.physics.*` rows
  after hot reload: `loadConfig()` applied the category override after copying
  into `mConfig`. That ordering is being corrected before the next cold build.
- The follow-up cold build completed at 19:54Z (source generation 16), again
  with 1 TU compiled and 86 reused. Its live capacity changed 5→4→5 as free
  RAM moved 2729.1→3130.0 MiB. The new visible Vehicle Arena free-play run is
  `20261201_195442`, on build
  `2026-12-01T19:54:37.684615Z:003584bfe8421bd1c630ccb69e11a723aa135661dc7410c363a2c0971e2bae18`.
- The trace config ordering fix is runtime-visible: both `server-01` and
  `client-01` recorded `vehicle.physics.trace.started` and `vehicle.physics.tick`
  rows. The sampled tick includes world-space pose and velocity, orientation,
  input, wheel ray hit/distance/normal/contact point, grounded wheel count,
  powertrain and fixed dt. This verifies event collection and payload shape;
  it is not yet evidence that landing or driving behavior is correct.


## Review (reviewed-valid-wait-recovery-verified-shared-defects)

### 2026-12-02T01:41:05.766Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-49b9d09e6b05), read-only: no source edit, no build/test started, no owner file claimed. Evidence read from `logs/2026-12-01/20261201_162405/dev-loop/events.jsonl` (lines 711-716), `.dev/build-timings/exe-build-20261201T141336-a03d4af3.resource.json`, `logs/2026-12-01/20261201_193101/dev-loop/events.jsonl` (lines 36-49), `.dev/builds/2026-12-01T19-46-35.199929Z/build-identity.json`, and `.dev/agent-wake/events.jsonl` (lines 5225-5247).

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability record; not a behavior claim)
- Issue carries wait_id `exe-build:11:2026-12-01T19:13:36.465Z`, kind `exe-build`, stage `compiling`, elapsed 61.015s, budget 60.0s, generation 11, source_generation 11, request_ids `[2026-12-01T19:13:35.838Z-ea60af31:mode3:cold]`. The reason is readable plain text: `compiling 0/0 [CXX] src\renderer\renderer.cpp` (unlike the game-dll mid-JSON tails).
- Issue created 2026-12-01T19:14:37.756Z; exactly one reviewer wake queued for this occurrence: wake-49b9d09e6b05, `wake.queued` 19:14:39.028Z. No duplicate issue exists for this wait_id (`build_friction._wait_issue` keys on wait_id).
- So the core expected behavior (one visible issue + one reviewer wake for this over-budget wait) is present. Readiness reports all required fields present.

THE WAIT WAS TRUTHFUL; THE EXE BUILD GENUINELY EXCEEDED 60s, THEN FAILED
- `dev-loop.batch.sealed` 19:13:36.139Z: Mode 3 request `2026-12-01T19:13:35.838Z-ea60af31`, generation 11, target `cold`, 6 changed compiler inputs (`src/network/server.cpp`, glm `func_trigonometric_simd.inl`/`quaternion_simd.inl`/`scalar_packing.inl`/`vector_packing.inl`, `src/debug/structured-log.cpp`). Build started 19:13:36.465Z.
- `dev-loop.build.failed` 19:14:58.324Z: attempt `exe-build-20261201T141336-a03d4af3`, duration 69.532s, `build_script_seconds` 66.953s, source_generation 11, error "Mode 3 batch 2026-12-01T19:13:35.838Z-ea60af31 failed; saved inputs remain pending for an explicit retry".
- `.dev/build-timings/exe-build-20261201T141336-a03d4af3.resource.json`: started 19:13:36.526Z, completed 19:14:46.048Z, duration 69.516s, mean host CPU 93.644%, peak 100.0%, minimum free memory 667,037,696 B (~636 MiB).
- Conclusion: the 61.015s wait fired inside a real 69.5s cold build that then failed at 19:14:58. Not a hang, deadlock, or stale/phantom wait.

EVENT-EMISSION LATENCY (minor)
- The wait was detected at ~19:14:37 (issue created 19:14:37.756Z), but `dev-loop.wait.over_budget` and `dev-loop.wait.reviewer-wake` were only emitted at 19:14:57.914Z/.912Z, ~20.2s later. Cause: `check_wait_budget` synchronously records the issue and launches the reviewer (`build_friction.record_wait_incident` + `wake_reviewer.run --once`) before recording the runtime events, so the journal timestamps lag the actual detection by the recording/dispatch cost. Also note the wait event was emitted 0.410s before the failing build's `dev-loop.build.failed` (19:14:58.324Z). The record is correct but the event time is not the detection time.

PAYLOAD EVIDENCE-QUALITY GAP (shared defect; confirming recurrence, not a new issue)
- `evidence.build_id` = `2026-11-30T06:53:14.724296Z` = the last successful build (`self.latest_build`), NOT the waited-on attempt `exe-build-20261201T141336-a03d4af3`. The attempt id is recoverable only from `.dev/build-timings/exe-build-20261201T141336-a03d4af3.resource.json` / timings filenames, not from the issue acceptance fields.
- Unlike the game-dll waits, `generation`=11 and `source_generation`=11 are correct here (`active_build_generation` is set at EXE build start), and the `reason` is readable. So the mid-JSON-tail defect in issue-6e08d89b55e3 does NOT apply to this exe-build occurrence; only the stale `build_id` gap applies.
- This is the same stale-build_id defect already reviewed for issue-7bab484f6a09 and routed to the umbrella issue-9a4503f6ed68 (owner wake-proof-wait). Recording recurrence for the `exe-build` kind; no duplicate issue created.

RECOVERY FOLLOW-UP (in the doc) VERIFIED AGAINST THE JOURNAL
- 19:36 retry (request 19:36:35.288Z-51e547c3, generation 11 cold) failed: `exe-build-20261201T143636-11e8dd21`, duration 16.766s, build_script 14.640s, consistent with a fast compile error in `src/debug/structured-log.cpp` (as the doc states). The precise 19:13 compile error line is not recoverable now because `.dev/build-output.log` is overwritten per build.
- 19:46 retry (request 19:46:11.196Z-89d39013, generation 15 cold) published: `dev-loop.build.completed` build `2026-12-01T19:46:35.199929Z`, source_generation 15, worker total 23.469s, build_script 19.484s; `.dev/builds/2026-12-01T19-46-35.199929Z/build-identity.json` sha256 e0d079d4... revision 97a0bf89.... The doc's "18.72 s total" is the compiler's own summary time (a different metric than the dev-loop worker total), not a contradiction.
- 19:54 retry `exe-build-20261201T145421-c523f902` completed 19:54:37.863Z, duration 16.609s, source_generation 16; current `.dev/state.json` source_generation 16, latest_successful_build_id `2026-12-01T19:54:37.684615Z:003584...`, daemon run `20261201_195442`. Subsequent cold builds were well under the 60s budget.
- "Recovery verified" here means the build overage/failure was resolved; this review makes no runtime/behavior claim and does not self-approve any runtime proof.

RECURRENCE: REVIEWER WAKE DISPATCH LATE (same class as issue-84c584957e65 / umbrella issue-9a4503f6ed68)
- wake-49b9d09e6b05 timeline (`.dev/agent-wake/events.jsonl`): queued 2026-12-01T19:14:39.028Z; claimed/launched to adapter `codex` 19:14:57.700/.768Z (pid 26744); codex exited without a review; `wake.retry` -> `opencode` 19:21:50.990Z; the opencode reviewer for this wake only claimed+launched at 2026-12-02T01:34:00.048/.062Z (this activation). Queue-to-usable ~22,761s (~6h19m21s); wait-start-to-usable ~22,824s (~6h20m24s), versus the <=5 min target. Same persistent-adapter/no-daemon-drains-fallback pattern.
- Minor attribution nit: the `dev-loop.wait.reviewer-wake` event for this wait embedded a `launch_result` belonging to another queued wake (wake-6f677ebd3914 / issue-331459e884a6), because `build_friction.wake_reviewer`'s `run --once` drained multiple pending wakes and returned another wake's log. The authoritative timeline for wake-49b9d09e6b05 is `.dev/agent-wake/events.jsonl`.

CONFIDENCE
- High on all timings/counts (read directly from the journal events, resource json, build-identity json, and agent-wake events).
- High that `evidence.build_id` is stale for this occurrence and that the reviewer wake reached a usable adapter ~6h20m after the wait.
- Medium on attributing the 19:13 failure specifically to the structured-log.cpp error documented for the 19:36 retry: the same cold input set was present and the 19:16 retry also failed quickly (9.39s), but the 19:13 build output log was overwritten.

STATUS / FOLLOW-UPS
- No source change, build, or test started by this review; issue stays open (`in_review`).
- Open shared follow-ups (not decided here): stale wait `build_id` -> umbrella issue-9a4503f6ed68 (owner wake-proof-wait); wake dispatch latency -> issue-84c584957e65 (occurrence appended for wake-49b9d09e6b05); mid-JSON reason -> issue-6e08d89b55e3 (game-dll only; not applicable to this exe-build occurrence).
