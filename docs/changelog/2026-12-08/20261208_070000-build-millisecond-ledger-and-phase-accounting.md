# Build millisecond ledger and phase accounting

- Date: 2026-12-08
- Agent: `build-timing-ledger`
- Issue: `issue-136d4553ff92`
- Session: `session-e16e0cf9d5f8`
- Work session: `work-780bdbabb6ff`

## Decision

**Problem and evidence:** The last 100 stored DLL attempts contain 33,187 translation-unit terminal rows, but historical records do not consistently store explicit source and object paths or both elapsed boundaries. Phase labels and compiler work can overlap, so adding their durations can overstate attempt time. A prior attempt also had contradictory phase and worker summaries.

**Options considered:** Keep the existing summary-only report (rejected because it cannot answer which source produced which object or preserve parallel work); call translation-unit duration another build phase and sum it (rejected because workers overlap); add a new independent timing database (rejected because it would duplicate the root dev-loop attempt JSONL owner).

**Chosen option:** Extend the existing worker JSONL and attempt report. Emit terminal source/object records for actual compiles and cache skips, with queue wait, compile duration, UTC timestamps and monotonic attempt-relative start/end offsets. Report inclusive phase intervals, their union, overlap/shared intervals, exclusive phase wall, uncovered attempt wall, and parallel TU compile work as separate views. Store reusable measurement guidance in the existing self-improvement spec; preserve new principles as candidates and generalize only after independent evidence.

**Falsifiable check:** Focused tests must prove that cache skips are not counted as compiler invocations, overlapping intervals produce correct union/shared/exclusive values, failed phases have measurable intervals, and legacy gaps remain marked. The last-100 report must show historical field coverage and provide a per-TU JSON export.

**Durable decisions:** [build-time-observability.md](../../specs/dev-loop/build-time-observability.md), [agent-self-improvement.md](../../specs/dev-loop/agent-self-improvement.md).

## Changes

- `devscripts/game_build_worker.py`: per-TU completion records now include explicit source/object identity, compiler invocation state, queue wait, compile duration, UTC start/end, attempt-relative monotonic boundaries, and separated dependency-check time. Cache-hit skips receive terminal records with zero compiler duration and the exact object checked. Early failed phases persist their interval when a matching start exists.
- `devscripts/dev_loop/game_build.py`: summary fields distinguish compiler invocations and cumulative parallel TU work from successful TU count and attempt wall time.
- `devscripts/build-report.py`: `--limit 100` reports phase interval sums, coverage union, overlap/shared time, exclusive time by phase, unphased wall, and TU work separately. `--json --include-translation-units` exports per-attempt source/object ledger rows. The report labels legacy-derived fields and unknowns.
- `docs/specs/dev-loop/build-time-observability.md`: specifies field meanings, reuse map, report semantics, and acceptance.
- `docs/specs/dev-loop/agent-self-improvement.md`: records a principle for preserving precise suggestions, separating measured facts from inferences, and requiring repeat evidence before generalizing.
- Focused tests cover event/report accounting and cache-skip trace records.

## Evidence and validation

- Last-100 report: 100 attempts, 64 successful and 36 failed, spanning `2026-12-04T04:35:32.848Z` through `2026-12-08T06:28:49.581Z`.
- Historical terminal TU rows: 33,187. Explicit `source_path` and object destination: 750 each; explicit end elapsed offsets: 731. These are historical instrumentation gaps, not zero values.
- The latest visible independent attempt, `game-dll-20261208T062633501507Z-5e590b`, emitted 731 terminal TU records with the requested source/object, queue, duration, UTC and elapsed fields. It failed compilation on unrelated C++ changes owned by another task; this agent did not request or start that build.
- `python -m py_compile` passed for the five changed Python modules.
- `python -m unittest devscripts.quality.test_game_build_time_report devscripts.quality.test_agent_coord.AgentCoordTests.test_build_translation_unit_trace_pins_source_and_object` passed: 15 tests.
- `python devscripts/build-report.py --limit 100` completed and displayed legacy coverage and separate phase/TU accounting.
- `python devscripts/build-report.py --limit 1 --json --include-translation-units` produced parseable JSON in the earlier smoke check.
- `git diff --check` passed before the final failed-phase interval extension; rerun at completion.
- No build was requested or started for this change. Python instrumentation validation is not compiler/runtime proof.

## Remaining gaps

The event ledger still reports uncovered attempt wall, because not every attempt lifecycle stage has a persisted start/end event yet. Historical source/object fields are not reconstructable where they were never written. The report exposes these gaps; it does not claim every millisecond has an owner. Next measurement work should identify the largest uncovered intervals and add stage boundaries at their existing owners, then compare instrumentation overhead and preserve separate runtime and human-acceptance evidence.
