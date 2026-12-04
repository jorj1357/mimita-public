// 2026-12-03 17:07 EST
/* purpose
* record two natural DLL attempts after fanout telemetry was added
* distinguish a failed single-source edit from a cache-repair attempt
* preserve stage, per-file, fanout, and resource evidence without causal overclaim
* this file DOES NOT claim either latency target is met
* no build or runtime control was changed in this session
*/

# Task

- Task ID: work-fb1b1cc0675f
- Session ID: work-fb1b1cc0675f
- Owner: Codex
- Focus: Passive observation of natural DLL attempts and edit-to-ready timing
- Summary: Recorded failed single-.cpp attempt `bad871` and successful cache-repair attempt `32b4cd`. The first spent 267.945s compiling `server-npcs.cpp`, then failed linking the missing object for `recast-navigation.cpp`; the second invalidated that source's depfile and rebuilt it, so it was not a no-op. Appended evidence to the build explainability, resource sampling, and missing-build-why issue threads. No compiler input, build setting, build behavior, or runtime was changed.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-03T22:07:03Z, UTC
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf

# Pre-existing changes

- Exact status command: `git status --short`. The shared checkout was already broadly dirty from concurrent work. Existing edits were preserved. The current session added this changelog and appended two coordinator issue discussions; no source files or build settings were edited.
- Files not created or modified by this session: all pre-existing paths in the checkout, including the earlier fanout telemetry changes.

# Requested behavior

- Passively observe natural DLL builds and record stage timings, file compile and queue timing, cache/fanout counts, and resource pressure.
- Add only missing typed instrumentation at the owning stage and show fanout in the dashboard. Compare later matching builds where they occur.
- Targets: clean no-op request-to-ready <1s; warm single-.cpp edit without header fanout <10s. Measure header and cold/full builds; report which types reach <1s.
- Do not start, stop, or alter builds/settings to collect evidence.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/build-why-and-postmortem.md`; `docs/specs/dev-loop/agent-coordination.md`; `docs/specs/dev-loop/agent-proof-and-verification.md`.
- Exact requirements: keep build ownership in the root dev-loop; preserve immutable attempt/postmortem evidence; distinguish compile, link, validation, publish, and runtime claims.
- Why the change follows the specification: this session collected only naturally started attempts, used the immutable timing summaries and resource sidecars, and did not control the shared build/runtime.
- Conflicts or decisions: no clean no-op or post-instrumentation header build occurred. No latency or causal claim is made from these samples.

# Exact implementation changes

## File: `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md`

- Lines/functions/headings: appended evidence through `agent-coord issue suggest`.
- Old content or behavior: prior issue discussion had measurements through generation 1005.
- New content or behavior: added immutable evidence for `bad871` and `32b4cd`, the missing link object, and a recommendation to map the object to its TU before changing cache behavior.
- Reason: retain the new attempt evidence and avoid labeling a cache defect without source mapping.
- Why unrelated behavior is preserved: issue discussion only; no source/build mutation.

## File: `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md`

- Lines/functions/headings: appended evidence through `agent-coord issue suggest`.
- Old content or behavior: prior issue described gaps in build resource collection.
- New content or behavior: added the 294-sample resource window, process attribution limits, and measured resource-collector CPU/discovery cost as a review target.
- Reason: distinguish direct host observations from missing runtime alignment and possible telemetry overhead.
- Why unrelated behavior is preserved: issue discussion only; no sampler behavior was changed.

## File: `docs/issues/build-friction/20261203-game-dll-build-published-without-the-queued-npc--issue-77aebc00bf8d.md`

- Lines/functions/headings: appended evidence through `agent-coord issue suggest`.
- Old content or behavior: issue recorded a prior missing build-why report.
- New content or behavior: added attempt `32b4cd` evidence with `why_missing=true`, an empty reason, and no note ID.
- Reason: tie the missing explanation to an immutable build request.
- Why unrelated behavior is preserved: issue discussion only.

## File: `docs/changelog/2026-12-03/20261203_2202-build-source-latency-and-link-failure.md`

- Lines/functions/headings: this file.
- Old content or behavior: no record for the two attempts in this session.
- New content or behavior: records natural attempt IDs, stage/file/cache/fanout/resource metrics, limitations, and next evidence needed.
- Reason: preserve durable build evidence for review.
- Why unrelated behavior is preserved: documentation only.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` | Existing issue discussion | Two measured attempt records appended | Build evidence | Preserve append-only discussion |
| `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md` | Existing resource issue discussion | One measured resource record appended | Resource evidence | Preserve append-only discussion |
| `docs/issues/build-friction/20261203-game-dll-build-published-without-the-queued-npc--issue-77aebc00bf8d.md` | Existing issue report | One measured build-why record appended | Missing build reason evidence | Preserve append-only discussion |
| `docs/changelog/2026-12-03/20261203_2202-build-source-latency-and-link-failure.md` | Absent | Created | Session record | Remove only this new file if reverting |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: not applicable.

# State / schema changes

- Domain: none.
- Old schema: unchanged.
- New schema: unchanged.
- Migration: none.
- Reverse: not applicable.

# Deleted paths

- Path: none.
- Before: not applicable.
- Why: not applicable.
- Reverse: not applicable.

# Diagnostics

- Owner/category: root dev-loop game-DLL attempt summary, worker metrics, resource sidecar.
- Input: natural build request and source/cache state.
- Decision: `bad871` was a changed-source single-.cpp attempt; `32b4cd` was a zero-source cache repair, not a true no-op.
- Output: immutable `.dev/build-timings/` records and issue evidence.
- Failure or rejection reason: `bad871` failed at link because LLD could not open object `build/game/objects/b10e3a31b3ae8637/11b6dc2df410ec8a823b.o`.
- Rate limiting: no new diagnostic code was added.

# Validation

- Focused skill paths and results: not applicable.
- Tests and exact commands: no tests run; no code changed.
- Build status: `bad871` failed at link; `32b4cd` published generation 1007. No build was requested by this session.
- Runtime or hot-reload evidence: none claimed. The later shared run `20261203_220224` was observed running and left untouched.
- Output files: `.dev/build-timings/game-dll-20261203T215136231755Z-bad871.json`, `.dev/build-timings/game-dll-20261203T215136231755Z-bad871.resource.json`, `.dev/build-timings/game-dll-20261203T215136231755Z-bad871.resource.jsonl`, `.dev/build-timings/game-dll-20261203T220042478746Z-32b4cd.json`, `.dev/build-timings/game-dll-20261203T220042478746Z-32b4cd.resource.json`.

# Measured evidence

- Before values: the two prior post-instrumentation source-only attempts on `server-npcs.cpp` completed in 50.016s and 47.890s; both were above the 10s target. The last prior no-op was 5.963s, above the 1s target.
- After values: `bad871` request-to-result 431.328s, unsuccessful; `32b4cd` request-to-result 70.512s, successful cache repair but not a no-op. None of these types reached <1s or <10s.
- Timestamps: `bad871` 2026-12-03T21:51:36.232Z–21:58:47.568Z; `32b4cd` 2026-12-03T22:00:42.478Z–22:01:52.990Z.
- Attempt `bad871`, request `build-request-d5c20c22f648`, generation remained 1005:
  - Changed path `src/network/server-npcs.cpp`; no changed headers; `changed_header_fanout={}`; 2 compiled, 664 skipped, no cache invalidations; pending count absent.
  - Changed-source preflight 281.594s; that source compiled 267.945s with 2.391ms queue wait. Generated identity TU compiled 8.652s. Object scan metric 0.513s. Compile total 290.484s; link metric 75.796s. Link phase accounting was 119.094s including response preparation 29.062s and LLD 75.750s. Validation/publish did not occur. Total 431.328s, worker 413.391s.
- Failure class `link-other`: missing object `11b6dc2df410ec8a823b.o`. Its adjacent `.d` file names `src/npc/recast-navigation.cpp`; the same object was referenced by the gen1006 and gen1007 link response files. At later inspection the object and `.d` existed with 22:01:46 UTC timestamps, after the failed link. Gen1007 independently invalidated `recast-navigation.cpp` for a missing/invalid depfile and recompiled it. This links the failed object to the later cache repair; what removed or invalidated it remains unknown. No `build/game/game-generation.ready.postmortem` was present at inspection; use the embedded immutable summary postmortem.
- Attempt `32b4cd`, request `build-request-360aa6576506`, generation 1007:
  - `changed_paths=[]`, but `no_op=false`: missing/invalid depfile invalidated `src/npc/recast-navigation.cpp`. 2 compiled, 664 skipped; no changed headers/fanout; pending count absent.
  - Generated identity provider compiled 30.701s with .219ms queue wait; `recast-navigation.cpp` compiled 21.769s with .368ms queue wait. Scan 2.948s; compile 52.945s; link 3.723s; validation .357s; publish 1.652s; total 70.512s, worker 63.628s. About 6.884s is total minus worker time; it is not separately attributed to a named wait stage.
  - Resource: 71 samples/70.505s; mean CPU 83.824%, peak 99.231%, minimum available memory 5,212,291,072 bytes.
- Resource for `bad871`: 294 samples/431.313s, 12 logical CPUs, mean host CPU 93.301%, peak 100%, minimum available physical memory 566,460,416 bytes. The sampler reports 79,640.625ms sampler-thread CPU, 247,444.946ms process-discovery wall time, and 37,441.53ms runtime-context discovery wall time. This is a measurable telemetry cost, not proof it caused the build duration.
- Resource for `32b4cd`: 71 samples/70.505s, 12 logical CPUs, mean host CPU 83.824%, peak 99.231%, minimum available memory 5,212,291,072 bytes. Sampler-thread CPU was 937.5ms, process-discovery wall 377.576ms, and runtime-context discovery wall 2,228.235ms. This contrasts with `bad871` and weakens the case for changing collection cadence based on one outlier.
- Resource limitations: no matched pre-build baseline, host commit charge/limit, or aligned server/client journal workload. Runtime mode was unverified; exact build-worker PID and process-role attribution were unavailable. Named other-process peaks included System 14.8%, MsMpEng 14.5%, dwm 8.9%, PowerShell 7.5%, GoogleDriveFS 7.3%, and Blender 6.9% of whole-host CPU; observer commands may confound these values.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: `bad871` failed because the link input for `recast-navigation.cpp` was absent at link time, and `32b4cd` later recompiled that TU after a missing/invalid depfile invalidation. The cache/depfile relationship is evidenced; the artifact deletion/invalidation mechanism is not. No source fix or regression classification is claimed.
- Related regression paths: `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md` is related context only; this session did not establish that the same defect occurred.

# Human acceptance

- Visual review: none.
- Gameplay review: none.
- Multiplayer review: none.
- Still unverified: clean no-op under 1s; warm single-.cpp/no-header attempt under 10s; post-instrumentation header build and non-empty dashboard fanout display; low-pressure comparison; cause of missing link object.

# Agent handoff context

- Owner: build explainability / build coordinator.
- Focus: continue passive observation for up to one more natural attempt in the active watcher window.
- Files to check: next `.dev/build-timings/game-dll-*.json`, companion `.resource.jsonl`, and `build/game/game-generation.ready.postmortem` if present.
- What another agent should not redo: attempt `bad871` and cache-repair attempt `32b4cd` are recorded above and in issues `issue-136d4553ff92` and `issue-b9edd402e658`.
- Next exact step: continue passive observation for a clean no-op, a warm single-.cpp edit, or a header edit; verify all counters and timings from the terminal summary. Map the object lifecycle for `recast-navigation.cpp` before changing cache behavior.

# Automatic evidence

- Branch/base/final: `checkpoint/one-checkout-condensation-20261111` / `5803d2b7393b25a00df5ad488db1d2aac06cdbcf` / same commit.
- Git status: shared checkout remains dirty from concurrent work; this session did not modify compiler inputs.
- Build identity: immutable attempt IDs `bad871` and `32b4cd`.
- Generation: failed attempt stayed at 1005; cache repair published 1007.
- Artifact: `build/game/generation-1007/game-g1007.dll`.
- Journal path: no matching runtime proof; resource alignment unavailable.
- Session ID: `work-fb1b1cc0675f`.

# How to reverse

- Uncommitted source file: none touched.
- Deleted file: none.
- Committed change: none.
- Generated file: none changed by this session.
- ABI/state/schema changes: none.
- Reverse only files touched by this session; preserve pre-existing changes.

# Related feature record

- Feature path: `docs/specs/dev-loop/build-why-and-postmortem.md`.
