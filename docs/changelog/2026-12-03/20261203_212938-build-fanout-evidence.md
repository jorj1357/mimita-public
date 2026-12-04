// 2026-12-03 16:29 EST
/* purpose
* preserve passive DLL build measurements and the fanout visibility change
* keep request, worker, phase, file, cache, and resource evidence distinguishable
* record that the shared build and runtime were not controlled for this work
* this file DOES NOT claim the latency targets are met
* this file DOES NOT claim a causal link between host CPU and compile duration
*/

# Build Fanout Evidence

# Task

- Task ID: work-c4e8b2477d61
- Session ID: work-c4e8b2477d61
- Owner: Codex
- Focus: Build time observability and request-to-ready DLL latency
- Summary: Passively recorded no-op, mixed-header, cache-repair, four single-source, and one two-source DLL attempts. Propagated measured per-header fanout into immutable attempt metrics and postmortems, and added it to recent-generation dashboard history. No build setting or build behavior changed. The under-1s no-op and under-10s warm single-.cpp targets remain unmet.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-03T16:29:38-05:00
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf

# Pre-existing changes

- Exact status output: the shared checkout was dirty from concurrent MiMITA work. Existing source, config, issue, changelog, and handoff edits were preserved. `devscripts/dev_loop/gui.py` already had a separate pending change in `_game_dll_queue_view` showing pending compile count; this session added only a non-overlapping recent-generation history block.
- Files not created or modified by this session: all pre-existing checkout changes other than the three targeted Python files and this changelog. The two issue discussions below were appended through the coordinator.

# Requested behavior

- Passively observe real root-dev-loop builds and report attempt IDs, stage durations, compiled/reused/pending counts, per-file queue/compile times, changed-header fanout, and CPU/RAM.
- After no-op, single-.cpp, and header samples where available, add only missing typed measurements at their owner, expose them in the dashboard, and compare the next matching attempt.
- Targets: request-to-result no-op under 1 second; warm-cache one-.cpp edit without shared-header fanout under 10 seconds; measure header and cold/full builds; report which build types reach sub-1-second end-to-end timing.
- Do not start, stop, or change build settings just to collect data.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/build-time-observability.md`, `docs/specs/dev-loop/build-performance-budget.md`, `docs/specs/dev-loop/dashboard.md`, `docs/specs/dev-loop/system-resource-measurement.md`, `docs/specs/dev-loop/hot-modules-and-header-boundaries.md`, `docs/architecture/live-development/incremental-build-and-header-fanout.md`, `docs/workflows/measurement-hypothesis-driven-improvement.md`.
- Exact requirements: stable per-attempt records; monotonic request, worker and phase time; per-TU compile and queue time; cache counts; measured changed-header fanout; host/process resource sidecars; dashboard recent-generation history; no-op and changed-source performance budgets.
- Why the change follows the specification: the worker already computes `changed_headers`, `changed_header_fanout`, and `header_fanout_top`. The dev-loop summary discarded those fields, while the postmortem reported the build-note estimate as if it were measured fanout. This change carries the existing data and labels estimates separately; it does not change compilation, scheduling, linking, or publication.
- Conflicts or decisions: the owner signal for `devscripts/dev_loop/game_build.py` received no reply during a bounded 30-second coordination wait. I acquired the edit lease and continued with a narrow non-overlapping change. The existing observability spec already requires these fields, so no new spec decision was needed. A separate large compile-time architecture change is not authorized by this instrumentation patch.

# Exact implementation changes

## File: `devscripts/dev_loop/game_build.py`

- Lines/functions/headings: `_worker_metrics_summary` around line 966 and attempt metrics around line 2013.
- Old content or behavior: attempt summaries kept compile/cache aggregates and slowest TUs, but dropped the worker's measured changed-header list, per-header fanout map, and top dependents.
- New content or behavior: the summary carries `changed_headers`, `changed_header_fanout`, and `header_fanout_top`, including typed empty defaults for no-op and unmatched failed attempts.
- Reason: preserve the worker's already measured header data in immutable `.dev/build-timings/<attempt>.json` records.
- Why unrelated behavior is preserved: no worker, compiler, scheduling, object-cache, or build-input code changed.

## File: `devscripts/dev_loop/build_postmortem.py`

- Lines/functions/headings: `build_postmortem` around lines 82 and 234.
- Old content or behavior: `header_fanout` came from the first build note, so a mixed build's estimate could disagree with measured per-header dependent counts.
- New content or behavior: measured counts populate `header_fanout_per_header` and `header_fanout_top`; scalar `header_fanout` uses the measured maximum when present; the note estimate is separately labeled `header_fanout_note_estimate` and `header_fanout_source`. A build with no changed headers reports `not_applicable`.
- Reason: distinguish measurements from user-supplied estimates and avoid treating no-header attempts as missing fanout data.
- Why unrelated behavior is preserved: the postmortem recommendations use measured values for the >50 dependent warning; the note estimate remains visible separately.

## File: `devscripts/dev_loop/gui.py`

- Lines/functions/headings: recent DLL generation history around line 3207.
- Old content or behavior: history showed changed paths, compile/reuse counts, and stage time, but omitted the changed-header fanout map.
- New content or behavior: each history row displays up to five measured changed-header counts and an overflow count.
- Reason: make the same data available in the dashboard history.
- Why unrelated behavior is preserved: the pre-existing timer/pending-count change in `_game_dll_queue_view` was left intact.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/dev_loop/game_build.py` | Fanout fields dropped from attempt metrics | Carry existing typed worker fields | Preserve measured data | Revert only this session's hunks |
| `devscripts/dev_loop/build_postmortem.py` | Note estimate presented as fanout | Report measured map and note estimate separately | Correct evidence labeling | Revert only this session's hunks |
| `devscripts/dev_loop/gui.py` | No header fanout in recent-generation history | Show up to five measured headers | Dashboard visibility | Revert only this session's hunk; preserve prior timer edit |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` | Earlier build-stage evidence | Appended fanout gap and two post-edit single-source attempts | Keep evidence in owning issue | Append-only issue record; do not erase |
| `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md` | Existing resource gaps | Appended aligned/unknown resource evidence for two attempts | Resource-pressure handoff | Append-only issue record; do not erase |
| `docs/changelog/2026-12-03/20261203_212938-build-fanout-evidence.md` | Absent | This record | Session evidence | Remove only if this session is formally reverted |

# Contract / ABI changes

- Contract: none.
- Version bump: none.
- Compatibility: additive JSON summary and dashboard fields.
- Reverse: remove the added summary/postmortem/display fields.

# State / schema changes

- Domain: `.dev/build-timings` attempt JSON and postmortem JSON.
- Old schema: worker fanout fields were absent from the immutable summary; scalar postmortem value was sourced from the note.
- New schema: adds `changed_headers`, `changed_header_fanout`, `header_fanout_top`, `header_fanout_per_header`, `header_fanout_note_estimate`, and `header_fanout_source`.
- Migration: additive; existing JSON readers may ignore these fields.
- Reverse: remove the additive fields and restore note-only scalar behavior.

# Deleted paths

- Path: none.
- Before: not applicable.
- Why: not applicable.
- Reverse: not applicable.

# Diagnostics

- Owner/category: root dev-loop build attempt summary, postmortem, and recent-generation dashboard history.
- Input: worker snapshot fields already measured by `game_build_worker.py`.
- Decision: carry the typed map/list through; label build-note values as estimates.
- Output: immutable attempt summary and postmortem JSON; bounded dashboard history line.
- Failure or rejection reason: missing measured map remains explicit; a note estimate does not count as worker measurement.
- Rate limiting: dashboard displays at most five changed headers per attempt.

# Validation

- Focused documents reviewed: `docs/ROUTER.md`; routed build timing, performance budget, dashboard, resource, build authority, hot-module, header fanout, measurement, and task-completion documents listed above.
- Tests and exact commands: no tests were run. Source changes were reviewed with `git diff`; passive attempt JSON/JSONL and resource sidecars were read directly.
- Build status: no build was started or requested by this session. Natural attempt `game-dll-20261203T212253475627Z-9bc2ad` and the next matching `game-dll-20261203T212652436489Z-b3add3` completed after the Python source edits and contained the new typed fields. Neither changed a header, so the new dashboard fanout row has not yet been exercised with non-empty data. No post-edit canonical no-op attempt was confirmed.
- Runtime or hot-reload evidence: none claimed. The runtime sidecar for gen1003 references run `20261203_212608`, `survive_disasters` on `funworld3`, but exact overlap with the slow compile is unverified. No process was controlled.
- Output files: the attempt records and resource sidecars listed under Measured evidence; the two issue discussion documents above.

# Measured evidence

All attempts below were observed from the existing root dev-loop. The stage values are wall-clock seconds; per-TU compile and queue times are listed separately. Resource attribution is observational and does not prove causation.

| Attempt / class | Request-to-result; stages (scan, preflight, compile, link, validate, publish) | Compiled / reused / pending | Per-file timing and fanout | Host resource |
|---|---|---|---|---|
| `game-dll-20261203T204714990083Z-57450b`, large failed gen993 | 468.177s; scan3.935, preflight49.812, compile401.801, link6.089 failed, validate/publish0 | 56 / 610 / 0 | Mean/max TU queue wait258.809/385.819s; detailed rows in its JSONL | Mean CPU86.174%, peak100%; minimum available RAM300.6MB |
| `game-dll-20261203T205807665310Z-796b11`, mixed header gen999 | 244.934s; scan4.713, preflight0, compile216.154, link14.548, validate2.475, publish0.815 | 35 / 631 / 0 | Mean/max queue65.935/175.847s; slowest compile `src/mapeditor/map-editor.cpp`78.028s; max queue `src/procedural/procedural-world.cpp`175.847s. Measured fanout: `disaster-primitives.h`28, `vehicle-seat-policy.h`3; build-note estimate26. | Mean CPU98.016%, peak100%; minimum available RAM7.48MB |
| `game-dll-20261203T210840067676Z-1c38e3`, no-op gen999 | 5.963s; manifest snapshot2.612, validation0.012, object scan0.034, no-op result0.007, worker total1.224; about1.048s elapsed before first named stage | 0 / 665 / 0 | No changed headers. This misses the <1s request-to-result target. | Mean CPU80.572%, peak95.703%; minimum available RAM about4.65GB |
| `game-dll-20261203T211007152212Z-dd6fb2`, cache repair gen1000 | 44.980s; scan4.548, compile25.675, link10.518, validate0.403, publish0.802 | 2 / 664 / 0 | `vehicle-networking.cpp` invalidated for missing/invalid depfile; compile24.786s. Not a source-edit sample. | Mean CPU81.732%, peak99.49%; minimum available RAM3.50GB |
| `game-dll-20261203T211928217032Z-3c42fa`, pre-edit single `.cpp` gen1001 | 133.995s; scan7.939, compile97.681, link20.598, validate0.518, publish1.367 | 2 / 664 / 0 | Only `server.cpp` changed and no header changed, but `server-npcs.cpp` was invalidated for a missing depfile and took94.003s (queue0.662ms); identity provider3.095s (queue0.313ms). Not a clean warm-cache sample. | Mean CPU95.84%, peak100%; minimum available RAM3.66GB; 12 logical CPUs |
| `game-dll-20261203T212253475627Z-9bc2ad`, post-edit single `.cpp` gen1002 | 50.016s; preflight41.987, scan0.025, compile0.641, link1.591, validate0.446, publish0.974 | 2 / 664 / 0 | `server-npcs.cpp`41.499s (queue10.101ms); identity provider0.404s (queue0.352ms); no header fanout. | Mean CPU89.864%, peak100%; minimum available RAM3.58GB |
| `game-dll-20261203T212652436489Z-b3add3`, repeated post-edit single `.cpp` gen1003 | 47.890s; preflight38.015, scan0.024, compile0.979, link3.278, validate0.371, publish0.637 | 2 / 664 / 0 | `server-npcs.cpp`37.606s (queue0.302ms); identity provider0.736s (queue0.251ms); no header fanout. | Mean CPU86.800%, peak99.872%; minimum available RAM3.88GB; 12 logical CPUs |
| `game-dll-20261203T213047026620Z-6d0bb1`, later single `.cpp` gen1004 | 263.684s; preflight148.856, scan0.085, compile phase85.428, link18.205, validate0.586, publish1.201 | 2 / 664 / 0 | `server-npcs.cpp`148.429s (queue0.489ms); identity provider85.169s (queue0.390ms); no header fanout or invalidation. | Mean CPU95.775%, peak100%; minimum available RAM1.26GB; 12 logical CPUs |
| `game-dll-20261203T213545241967Z-2c7e08`, two-source gen1005 | 142.118s; preflight119.912, scan0.024, compile phase3.213, link10.909, validate1.533, publish1.098 | 3 / 663 / 0 | `server-policy-module.cpp`101.197s (queue0.710ms), `server-npcs.cpp`119.431s (queue0.299ms), identity provider2.966s (queue0.139ms); no header fanout or invalidation. | Mean CPU92.283%, peak99.872%; minimum available RAM1.31GB; 12 logical CPUs |

The repeated source-only sample improved from50.016s to47.890s (2.126s, about4.3%), but both remain about five times the 10s target. Later compiles of the same 3,680-line `server-npcs.cpp` took148.429s and119.431s under near-saturated host CPU; a two-source build took142.118s total. This identifies compile cost as the largest measured source-edit delay, but the missing matched resource baseline and process overlap prevent a causal CPU claim. No end-to-end attempt in the samples reached under1 second. The no-op sample's 7ms no-op decision is not the request-to-ready result and does not meet the target.

Header data was observed before propagation. Naturally occurring post-edit attempts gen1002–1005 prove the new fields are carried into summaries and `header_fanout_source=not_applicable` is used when no header changed, but their changed-header maps are empty. Actual display of non-empty fanout in a running dashboard remains unverified. The shared dev-loop was not restarted during this work.

Resource sidecars report unavailable matched prebuild baseline, host commit charge/limit, and journal-aligned runtime mode/workload for the cited attempts. Full per-file queue/compile rows and resource samples are in each attempt's `.jsonl` sidecars; no aggregate time is substituted for per-TU rows.

- Timestamps: attempts and samples use the UTC times recorded in their `.dev/build-timings/` records.
- Tick/frame/network measurements: not applicable to the build-only comparison; no runtime proof is claimed.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no behavior regression was observed or introduced; only additive build evidence fields were changed.
- Related regression paths: none.

# Human acceptance

- Visual review: dashboard code path changed; actual non-empty fanout row was not visually inspected.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: a naturally occurring post-edit no-op under1s; non-empty header fanout rendered by the running dashboard; a clean warm-cache one-.cpp attempt under10s; sustained consistency across repeated matched trials; compile-time cause and viable behavior-preserving optimization. A no-op fast path and the deferred hot-layer/coarse-module direction need owner review before changing build behavior.

# Agent handoff context

- Owner: build-explainability; owning issue `issue-136d4553ff92` is assigned to `build-coordinator`.
- Focus: continue passive build observation; do not start builds or change settings only to collect measurements.
- Files to check: `devscripts/dev_loop/game_build.py`, `devscripts/dev_loop/build_postmortem.py`, `devscripts/dev_loop/gui.py`.
- What another agent should not redo: the no-op/header/source/cache-repair attempt records and the fanout propagation patch.
- Next exact step: inspect the next naturally occurring no-op and header attempt, confirm non-empty `header_fanout_per_header` in the summary and dashboard history, then review a behavior-preserving no-op optimization and the required approval boundary for source-edit latency work.

# Automatic evidence

- Branch/base/final: `checkpoint/one-checkout-condensation-20261111` / `5803d2b7393b25a00df5ad488db1d2aac06cdbcf` / same.
- Git status: checkout was already dirty with concurrent work; this session's targeted source changes are the three files documented above.
- Diff stat: additive summary/postmortem/dashboard hunks; no C++ compiler input changed by this session.
- Build identity: latest observed DLL generation1005; no build request was submitted by this session.
- Generation: 1005.
- Artifact: `build/game/generation-1005/game-g1005.dll`.
- Journal path: no runtime journal used as build proof.
- Session ID: `work-c4e8b2477d61`.

# How to reverse

- Revert only the three source hunks and this changelog; preserve concurrent edits in `gui.py` and all other existing files.
- Issue discussion entries are append-only evidence and should not be deleted.

# Related feature record

- `issue-136d4553ff92` — account for every DLL build stage and investigate end-to-end speed.
- `issue-b9edd402e658` — resource evidence gaps and process attribution.
