# Independent DLL build-stage review (issue-136d4553ff92)

- Timestamp: `2026-12-06T04:30:00Z`
- Agent: `issue-review-sweeper`
- Wake: `wake-17afdcf28dce`
- Issue: `issue-136d4553ff92`
- Result: appended one evidence-grounded issue review (review id 891, verdict `evidence-gap`) and one process proposal on `issue-b396205aaecf`. No source edit, no build, no test run, no process stopped, no fix/close/proof claimed.

Read-only evidence used (all in `.dev/build-timings/`):

- `game-dll-20261206T015457089527Z-6cabb7` (gen1059 success, 202.5s): 4 changed .cpp, header fanout 0, compiled 5 / skipped 725. Named stage timeline: manifest_snapshot 0.73s, manifest_validation 0.13s, source_snapshot 2.07s, codegen 0.84s, coherence 0.78s, changed_source_preflight 184.03s, object_cache_scan 0.23s, compile 0.66s, link 4.24s, coherence_validation 1.83s, publish 1.21s; ~4s of the 202.3s wall remains unattributed (~2%). The prior 2026-11-21 attempt had a 43.6s unmeasured gap and 137-302s manifest/source snapshots, so those stages are now resolved.
- Dominant cost is the changed-TU compile: server-packet-chat.cpp 183.561s, player-render.cpp 109.695s, vehicle-render.cpp 98.639s, actor-rendering-module.cpp 21.294s; compile_sum 413.58s but wall 184.64s, so wall ~= longest TU. Parsed GCC -ftime-report for server-packet-chat.cpp: parsing 88.02s, lang. deferred 56.20s, opt+generate 34.46s, template instantiation 75.33s. This is front-end/template/include cost, not disk/scan/link.
- Resource pressure: mean host CPU 98.33%, peak 100%, minimum available memory 212.9 MB; worker capacity collapsed 7->4->3->2->1 (host_saturated_aggressive_jobs). Direct observation, not a causal claim; because wall ~= longest TU, capacity collapse did not add much to this batch.
- `game-dll-20261206T020018792791Z-f9008a` (gen1059 no-op): total 5.83s, worker 1.06s, object_scan 0.047s, 0 compiled / 729 skipped. No-op path is fast and fully attributed.
- Live-observability gap: the dominant compile has translation_unit.started/completed plus intermittent capacity events only; the largest JSONL silence in 6cabb7 was 57.5s. Snapshot progress is live (manifest.subphase.progress), but the long single-TU compile is not.
- Build-note attribution mismatch: 6cabb7 compiled server-packet-chat.cpp/vehicle-render.cpp (note 5fdfc9eb70a9) but that note attached to the later no-op f9008a; 6cabb7 summary.notes and postmortem.why name only note ad4537b7ab6b (actor-rendering-module.cpp/player-render.cpp). This breaks gate-6 note traceability for the critical-path TU.
- Housekeeping (not a latency cause): 149 background snapshot.cleanup.failed (WinError 5) events; trash now 238 dirs / 681.8 MB. Already tracked with a measurement-first proposal on `issue-916633ab3313`; not re-proposed.

Proof state: `dll-build-stage-accounting` is open with no task-proof and `cpp-latency-compile-time-report` is in_progress with no task-proof, even though the attempt emits full phase accounting and parsed compiler_timing. This is missing evidence, not a zero.

Coordination writes (issue discussions only):
- Review: `issue-136d4553ff92` (id 891).
- Process proposal: build-note-to-attempt reconciliation as a build-to-proof link on `issue-b396205aaecf` (measurable: for 3 multi-note batches, `changed_sources_without_note=0` and no note lands on a later attempt).

## Decision record

### Change: append one evidence review and one deduplicated process proposal (no source change)
- Problem and observed evidence (run/issue link): gen1059 attempt `game-dll-20261206T015457089527Z-6cabb7`; review id 891.
- Options considered:
  1. Append a snapshot-trash proposal to `issue-916633ab3313` — rejected because that issue already has the same measurement-first proposal; duplicating it would add noise.
  2. Append a build-note-to-attempt reconciliation proposal to `issue-b396205aaecf` — chosen.
- Why this option: it is the one new, deduplicated process gap in the evidence and fits the existing build-to-proof link scope.
- Falsifiable check (event or metric that proves it worked): next 3 multi-note builds report `changed_sources_without_note=0` and no note created before an attempt's source_snapshot attaches to a later attempt.
- Rollback: remove the appended suggestion and review via `git checkout --` on the two issue markdown files.

Claims: build/timing/resource evidence only. No runtime, gameplay, CPU-causality, or human-acceptance claim is made.
