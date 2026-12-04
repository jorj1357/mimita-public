// 2026-12-03 17:46 EST
/* purpose
* persist queued/in-flight compile task count in each DLL attempt record
* show that count beside compiled and reused files in generation history
* preserve passive build evidence without changing build policy
* this file DOES NOT claim either latency target is met
*/

# Task

- Task ID: build-explainability
- Session ID: work-4162bcb68f93
- Owner: Codex
- Focus: Build telemetry completeness and passive DLL latency observation
- Summary: Added the missing typed `pending_compile_tasks` metric to immutable DLL attempt metrics and recent-generation dashboard history. Passively observed a natural header attempt, a later three-source attempt that confirmed the field, and a precompile failure. No build was started, stopped, or reconfigured for data collection.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-03T22:46:43Z, UTC
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf

# Pre-existing changes

- The shared checkout was already broadly dirty, including earlier fanout propagation and live pending-count dashboard changes in `game_build.py` and `gui.py`. Those were preserved; this session added only the attempt-summary field, generation-history presentation, spec updates, and this changelog.
- Concurrent build/resource evidence was appended by the passive observer to `issue-b9edd402e658`; the pending-metric evidence and decision were appended to `issue-136d4553ff92`.

# Requested behavior

- Observe natural dev-loop builds and capture request-to-ready time, phases, file queues/compiles, cache reuse, header fanout, and CPU/RAM pressure.
- Add only missing typed measurements and show them in the dashboard. Do not alter build behavior until measurements justify it.
- Targets: clean no-op under 1s; warm single `.cpp` edit without header fanout under 10s; measure headers and cold/full builds; identify any type under 1s.

# Specification alignment

- Updated `docs/specs/dev-loop/build-time-observability.md` and `docs/specs/dev-loop/dashboard.md`.
- The live queue already exposes queued and in-flight tasks. The immutable attempt summary did not preserve this field, so `pending_compile_tasks` now carries the matching progress value, and generation history displays it when available.
- This is telemetry/presentation only. No compilation order, worker capacity, cache, or build trigger was changed.

# Exact implementation changes

- `devscripts/dev_loop/game_build.py`: add `pending_compile_tasks` to the attempt metrics; map it from matching progress for success/failure, use zero for a matching no-op, and retain `null` when no attempt-matched progress exists.
- `devscripts/dev_loop/gui.py`: show compiled, reused, and recorded pending counts in recent DLL generation history. Existing active-build pending display remains in place.
- `docs/specs/dev-loop/build-time-observability.md`: specify the typed attempt metric and its null/zero semantics.
- `docs/specs/dev-loop/dashboard.md`: specify pending counts in generation history and record the decision.

# Validation

- `git diff --check` passed for the edited source/spec files.
- Python `ast.parse` passed for `game_build.py` and `gui.py`.
- No tests or builds were run to validate this instrumentation. The running attempt predates the code edit, so a later natural attempt must confirm the serialized metric and history display.

# Passive build evidence available at this point

- Clean no-op `game-dll-20261203T210840…`: 5.963s request-to-ready, 1.224s worker. It did not meet the <1s no-op target.
- Successful warm single-source `server-npcs.cpp` samples in generations 1002/1003 took 50.016s and 47.890s. They did not meet the <10s target. `bad871` changed only `server-npcs.cpp`, compiled it in 267.945s, then failed in link; it is not a successful latency sample.
- Successful cache repair `32b4cd` took 70.512s but rebuilt `recast-navigation.cpp` for a missing/invalid depfile; it is not a no-op or a clean single-source sample.
- Natural header-touching attempt `game-dll-20261203T223152013523Z-fff722` succeeded as gen1010 in 779.183s (770.830s worker), 22:31:52.013Z–22:44:51.196Z. It changed `vehicle-profile.h` and three `.cpp` files; measured header fanout was 20, 25 compiled, 641 reused, and 24 cache invalidations. Stages: scan 24.039s, compile 726.792s, link 14.922s, coherence validation 1.372s, publish 0.790s. `vehicle-system.cpp` took 325.064s (0.320ms queue wait); maximum TU queue wait was 577.715s. Resource sidecar: 685 samples, 12 logical CPUs, mean CPU 99.70%, peak 100%, minimum available RAM 133.82MiB. The attempt predates the metric edit, so pending is null in its saved metrics.
- The first post-edit natural build, `game-dll-20261203T224559292523Z-559735`, succeeded as gen1011 in 266.576s (259.485s worker), 22:45:59.292Z–22:50:25.869Z. Its immutable metrics record `pending_compile_tasks: 0`, confirming serialization on a matching attempt. It changed three `.cpp` files, measured no header fanout, compiled 4 (including the identity wrapper), and reused 662. Preflight 244.419s, scan 0.165s, compile 245.540s, link 5.566s, coherence validation 1.319s, publish 2.029s. `npc.cpp` took 243.059s; maximum TU queue wait was 0.174ms. Resource mean CPU was 99.43%, peak 100%, minimum available RAM about 1020MB. This verifies telemetry but is not a single-file performance comparison.
- Natural attempt `game-dll-20261203T225127619268Z-7117b9` failed before compiler work in 3.910s during `packet_registry_codegen.py`; it had no measured changed paths or cache/fanout counts and is not a no-op sample. Its five resource samples showed 12 logical CPUs, mean CPU 98.275%, peak 99.875%, and minimum available RAM 4,335,439,872B; per-process CPU and runtime alignment were unavailable.
- Post-edit attempt `game-dll-20261203T225441531716Z-be77f9` succeeded as gen1012 in 440.351s attempt time (435.130s worker), from accepted request22:54:41.467Z to ready23:02:01.883Z (440.416s). Worker entry was22:54:45.903Z, 4.372s after attempt start. Despite `changed_paths=[]`, `no_op=false`: 31 dependency invalidations (29 dependencies newer than objects, 2 missing/invalid depfiles) caused a stale rebuild, not a clean no-op or cold/full compile. It compiled32 and reused634; `pending_compile_tasks` was0. There were no changed headers in the attempt report. Stages: scan4.813s, compile419.710s in the postmortem (419.718s phase timeline), link7.430s (7.616s phase timeline), coherence validation1.043s, publish0.874s. Mean/max per-TU queue wait was169.287/360.436s; `server-gamemode.cpp` took62.184s. The dev-loop ready event contains the nested postmortem; the earlier server-journal/ready.json absence was not a missing-persistence defect. Postmortem resource values: mean CPU98.36%, peak100%, minimum available RAM165.3MB, but this sample is contaminated by observer PID21448 running a zero-timeout watcher loop (up to96.01% of one logical CPU /8.001% host, about35.7MB private) through most of the attempt. Do not attribute that pressure or the build duration to the build alone. `why_missing=true`. A true cold/full attempt has not yet been captured.
- No observed build type reached <1s. The latest clean no-op took 5.963s; successful warm single-source samples took 50.016s and 47.890s; the header attempt took 779.183s. No post-edit no-op or single-source attempt has yet matched those classes. The recent-generation view now has the field, but that rendering remains to be confirmed in a natural refresh.

# Remaining goal work

- Continue passive observation for the next natural clean no-op or warm single-.cpp/no-header attempt; compare request-to-ready latency and confirm the dashboard display if one occurs. Also continue until a true cold/full build (>500 compiled TUs) is captured if it occurs naturally.
- Do not request a build or restart the loop for validation.
- Keep the broader goal active until the next matching comparison and remaining sample classes are reported.
