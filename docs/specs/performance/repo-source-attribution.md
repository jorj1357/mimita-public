# Repository source-level resource attribution

**Status: DRAFT — for owner review. No implementation is authorized.**

Issue: `issue-74a220f83f1f`.

## 1. Purpose and scope

This contract defines one report that connects measured CPU and memory use to
the source locations that can be supported by the active profiler, across the
repository's languages and runtime processes. A report must answer:

- What source functions and lines received the most CPU samples during this
  exact UTC interval?
- What was their estimated CPU time and share of the target process and whole
  host?
- Which allocation call sites account for currently live allocated bytes, when
  the runtime can measure that relationship?
- Which process, build, source revision, runtime mode, test/scenario, and journal
  produced the evidence?
- What is known, unknown, unsymbolized, or outside profiler coverage, and what
  is the next useful measurement or code owner to inspect?

The report contract is language-neutral. Collection and symbol resolution are
language/runtime adapters and may use different native tools. A language or
memory category without a valid adapter is reported as unsupported or
unresolved, never as zero cost.

This specification does not assign CPU to inactive source files, prove that a
sampled line caused a user-visible slowdown, equate RSS with allocations from
one source line, change gameplay, start or stop processes, or authorize automatic
optimizations. The report ranks evidence and suggests the next investigation;
an owner selects and verifies any change.

## 2. Evidence contract

### Good evidence

- `profile.started` records `profile_id`, collector and adapter versions,
  capture configuration, target PIDs plus creation times, requested UTC start,
  and the linked run/test identity.
- `profile.completed` records exact `start_utc` and `end_utc`, monotonic
  duration, sample counts, lost samples, profiler overhead, symbol coverage,
  language coverage, process totals, and durable raw/report paths.
- The persisted `profile.json` and readable `profile.md` identify each ranked
  source row with repository-relative path, line, function when known,
  language, process/runtime, CPU sample weight, estimated CPU milliseconds,
  and separately labeled process and whole-host percentages.
- Stack results distinguish leaf/self samples from inclusive stack cost.
  Inclusive rows may overlap and are not summed into a false 100% partition.
- Memory results report process RSS/working set/private/commit independently
  from source-attributed allocation bytes. An allocation row includes the
  allocation site, live bytes/counts at the snapshot, allocated/freed byte
  churn in the interval, and peak live bytes only when the adapter measures
  those values.
- Every result links to the exact test/scenario definition, run manifest,
  per-process `events.jsonl`, executable and module hashes, source revision,
  and raw profile artifact. User-facing timestamps are shown in the selected
  display timezone while stored values remain UTC ISO 8601.
- `profile.coverage` reports the fraction of CPU samples symbolized by language,
  module, function, and source line; the fraction of repository runtime
  languages with an adapter; unsupported libraries/modules; and profiler
  overhead. Coverage is never inferred from a row being absent.
- `profile.failed` or an `INCONCLUSIVE` report names the missing identity,
  symbol, counter, permission, coverage, or artifact required to support the
  claim.

### Bad evidence

- A line is shown with an exact-looking CPU percentage from a sample count
  without sample interval, process denominator, time bounds, or coverage.
- Inclusive stack counts are summed as if each sample belonged to only one
  line, or process percentages are mislabeled as whole-host CPU.
- Process RSS/private bytes are divided among source lines without allocation
  records that support the mapping.
- Unsymbolized samples, profiler gaps, missing run identity, lost samples, or
  unknown languages disappear from the report or are treated as zero.
- A report references a mutable `latest` binary or a journal without pinning
  executable/DLL hashes and the source revision used to symbolize it.
- The profiler's own CPU/memory cost is omitted or exceeds the agreed budget
  without the report marking the sample overhead-confounded.
- A source edit is recommended as a proven fix solely because its line appears
  in the profile; a matched before/after measurement and feature proof are
  still required.

### Accuracy indicators

Every report includes sample interval and count, lost samples/events, estimated
CPU milliseconds, target-process and whole-host denominators, symbolized sample
percent by source line/function/module, unmapped sample percent, language
adapter coverage, allocator tracking coverage, and profiler CPU/RAM overhead.
CPU sample shares are estimates of sampled execution time, not exact per-line
retired cycles. The report must say this beside the values.

## 3. Current state and facts

- `docs/operations/performance/wpr-cpu-capture.md` defines a bounded Windows
  ETW/WPR sampled stack capture and WPA symbol-resolution workflow.
- `docs/changelog/2026-11-23/20261123_0835-wpr-sampled-function-attribution.md`
  demonstrates GCC DWARF/`addr2line` resolving sampled C++ instruction pointers
  to repository and standard-library source lines for one pinned DLL.
- `docs/specs/performance/perf-evidence-automation.md` and
  `devscripts/perf-watch.py` report runtime frame scopes and link them to a run;
  `devscripts/perf-attribution.py` ranks known run-level owner phases.
- `src/perf/perf-frame.cpp` and `src/perf/npc-cpu-probe.h` contain targeted
  sampled NPC callsite probes. They are not a whole-repository line profiler.
- `src/perf/perf-allocator.cpp` counts global allocation calls and cumulative
  allocated bytes, but does not retain allocation call stacks or current-live
  bytes by source line.
- `docs/specs/dev-loop/system-resource-measurement.md` defines process/host CPU,
  working-set, private-byte, commit, paging, identity, and overhead reporting.
  These process-level memory metrics do not identify source allocation sites.
- C++, Python, and JavaScript source are present in the current repository.
  Each runtime needs a compatible collection/symbol adapter; one profiler
  cannot be assumed to resolve all three.

## 4. Existing owners / reuse map

| Concern | Existing owner to reuse | Reuse boundary |
|---|---|---|
| Host/process CPU and memory counters | `devscripts/dev_loop/build_resource_sampler.py`; `docs/specs/dev-loop/system-resource-measurement.md` | Use the established PID/create-time identity and normalization. Do not create a competing one-second process sampler. |
| Windows native sampled stacks | `devscripts/cpu-wpr-capture.ps1`; `docs/operations/performance/wpr-cpu-capture.md` | Reuse bounded ETW/WPR capture and protected elevation workflow. |
| C++ symbols and source lines | pinned compiler debug symbols plus `addr2line`/WPA, as demonstrated in the 2026-11-23 attribution record | Resolve only against the exact binary and source revision; retain unresolved rows. |
| Frame/tick scopes and run-linked metrics | `src/perf/perf-frame.cpp`, `devscripts/perf-watch.py`, `devscripts/perf-goal-gate.py` | Keep owner scopes as complementary deterministic measurements; do not replace them with sampled stacks. |
| Current allocation totals | `src/perf/perf-allocator.cpp` | Reuse aggregate counters; do not claim line-level live memory from these counters. |
| Run/test identity and journals | root dev-loop, runtime registry, `run.json`, canonical `events.jsonl` | Resolve the exact PID, run, process role, mode/map, build, and journal from these authorities. |
| Machine-readable report evidence | `devscripts/perf-attribution.py`, `devscripts/perf-evidence.py` | Extend/reuse their identity and JSON report conventions where owners agree; avoid a second verdict authority. |

## 5. Terms

- **CPU sample weight**: time represented by a sampled instruction or stack,
  estimated from the configured sampling interval.
- **Leaf/self CPU**: samples attributed to the currently executing source
  location. This is the non-overlapping basis for a percentage partition.
- **Inclusive CPU**: samples for which a location appears anywhere in the
  stack. Parent and child inclusive rows overlap.
- **Allocation site**: source location whose allocation call created bytes
  still live at a measurement snapshot. It is not necessarily the later owner
  or user of the object.
- **Live allocated bytes**: outstanding allocation bytes tracked by an
  allocator adapter at the snapshot. It is not process RSS, private commit, GPU
  memory, or total host memory.
- **Coverage**: measured fraction of target-process CPU samples or allocation
  bytes that the adapter can resolve to a source location.

## 6. Desired report behavior

One command or dev-loop action MUST create a bounded capture for an identified
test/run, and produce:

1. `profile.json`, a stable machine-readable record;
2. `profile.md`, a concise ranked summary with source hyperlinks when the host
   can resolve the exact source revision;
3. immutable raw profiler artifacts and symbol inputs or their hashes;
4. a report index entry linking these artifacts to the test/scenario and run.

The time interval is half-open `[start_utc, end_utc)` and stored in canonical
ISO 8601 UTC with milliseconds or finer precision. The monotonic duration is
stored separately and is authoritative for rate calculations. Each process is
identified by PID plus creation time to prevent PID reuse from merging samples.

The machine record MUST include:

- schema version, `profile_id`, status, start/end UTC, monotonic duration,
  sample interval, collector PID/version, adapter versions, configuration,
  overhead, errors, loss counts, and artifact hashes;
- host OS, processor when available, logical CPU count, physical RAM, host CPU
  and memory counters over the same interval;
- target process identity (PID/create time, executable, parent, command line
  where safe, role, run/runtime ID, launch ID), plus verified/unknown status;
- repository commit and dirty-source inventory/hash, exact EXE and DLL/module
  IDs and hashes, source snapshot used for symbolization, and relevant build
  generation;
- test/scenario ID and definition path, run ID, mode/map/workload, actor/player
  counts, capture visibility, build state, and per-process journal paths;
- ranked source rows, process-level counters, memory measurements, coverage,
  unresolved data, raw artifact references, and evidence-backed next steps.

For each language adapter, the report MUST state the source language, runtime,
profiler, symbol format, resolution method, and known blind spots. A report can
combine adapters only when their sample windows and denominators are aligned.
If windows differ, show separate windows and do not produce a merged ranking.

The report MUST keep these comparisons distinct:

| Metric | Meaning | Valid denominator |
|---|---|---|
| CPU milliseconds / target process CPU % | Estimated sampled execution in that process | Process CPU time over the exact interval |
| Whole-host CPU % | Estimated capacity consumed across all logical CPUs | Logical CPU count × monotonic interval |
| Inclusive stack % | Time samples whose stack contains a function | Same process CPU denominator; overlapping rows labeled |
| Working set / RSS | Resident pages attributed by OS to process | Process-level only; never source-line-split |
| Private bytes / commit | Private committed process memory | Process-level only; never source-line-split |
| Live allocations by source site | Tracked outstanding allocation bytes at snapshot | Total bytes tracked by that allocator adapter |
| Allocation churn by source site | Bytes/counts allocated or freed during interval | Adapter's measured allocation/free events |

The readable summary MUST rank the top CPU source rows, top live allocation
sites where available, top process CPU/RAM contributors, and uncovered or
unresolved categories. Each suggested next step identifies the owning function
or spec, the smallest discriminating next test, and the relevant command or
scenario path when known. It distinguishes direct measurement from inference.

## 7. Ordering and authority

1. Resolve the test, run, process identity, code revision, and executable/module
   hashes before capture begins. Do not infer them from the newest process or
   newest binary.
2. Capture host/process resource counters and profiler samples on the same
   monotonic clock. Record UTC wall-clock bounds for human and artifact links.
3. Preserve raw samples; symbolize only against the exact module/build and
   immutable source snapshot. A symbol failure does not discard raw samples.
4. Normalize CPU once in the shared report layer. Adapters supply raw sample
   weights and locations; they do not invent their own whole-host denominator.
5. Merge reports by run/process only when run IDs, PIDs/create times, executable
   hashes, and overlapping intervals match. Unknown identity stays separate.
6. Generate next steps only after coverage and denominator checks. Never
   auto-edit code, kill processes, or change runtime settings from profiler
   output.

## 8. Failure and recovery

- Missing symbols, stripped binaries, JIT code without runtime symbol maps,
  unsupported languages, incomplete allocators, profiler permission failures,
  event loss, and process exits are explicit report statuses.
- If CPU samples exist but source mapping fails, report process/module/function
  levels that are proven and include the unresolved percentage.
- If allocation tracking cannot observe frees or all allocator paths, do not
  label a byte count as current-live memory. Report cumulative allocation
  churn separately and mark live attribution unavailable.
- If process identity changes during capture, split the process rows at the
  identity boundary and link both creation times.
- If profiler overhead exceeds the agreed limit, mark the profile
  `overhead_confounded`; do not use it as an unqualified before/after result.
- If a test run lacks required journal or artifact identity, retain the raw
  capture as diagnostic-only and mark the report `INCONCLUSIVE`.
- Profiler failures are optional diagnostic failures. They MUST NOT turn a
  successful build or gameplay test into a failure.

## 9. Performance budgets and measurement method

Use the existing low-overhead process sampler for host/process counters. Use
opt-in bounded CPU and allocation profiling; never write a row per frame or
per allocation to `events.jsonl`. Raw profiler output remains a separate
bounded artifact. Measure collector/profiler CPU, private bytes, working set,
disk output, and dropped samples as part of every profile.

The process/host sampler retains the limits in
`docs/specs/dev-loop/system-resource-measurement.md`. The maximum additional
CPU and memory overhead for stack and allocation profiling is an open decision
for the named owners; until settled, the profiler MUST publish measured
overhead and mark a run confounded if it materially changes the workload.

For comparisons, pin the same host, code/build identity, test/scenario, mode,
map, roster, capture duration, and active process count. Include at least one
baseline with the profiler disabled and one bounded profile capture. Repeat
matched captures enough times to expose variance; preserve every result,
including inconclusive and worse outcomes. Follow
`docs/workflows/measurement-hypothesis-driven-improvement.md` for code changes.

## 10. Acceptance

The feature is accepted only when:

- One command/action creates and links the report, raw artifacts, test,
  scenario, run journals, source revision, and exact executable/module hashes.
- CPU top rows show source file/line where resolvable, sampled milliseconds,
  sample count, interval, self and inclusive values, process share, whole-host
  share, symbol coverage, and unresolved share.
- Memory shows process-level RSS/working set/private/commit and separately
  reports allocation-site live bytes/churn only for adapters that can measure
  them. Every denominator and unavailable category is explicit.
- A reader can follow a ranked row to the source at the profiled revision and
  replay/open the matching test definition and journals.
- Existing C++, Python, and JavaScript runtime processes are either attributed
  by their adapter or shown in the unsupported/unresolved coverage table.
- The profile measures its own overhead and cannot silently invalidate the
  workload or its test result.
- A matched before/after run demonstrates the reporting pipeline without
  claiming that sampling alone proves causality or feature acceptance.

## 11. History and attempts

- Existing CPU evidence: `issue-ed3ac775283d` and the 2026-11-23 WPR
  attribution changelogs linked above. The WPR example symbolized selected C++
  samples to `file:line`, but the raw all-event export created a 1.44 GB
  intermediate file; future collection must filter/stream bounded data.
- Existing dashboard/process evidence: `issue-acf28dc22c85` and
  `issue-b9edd402e658`. They report process/host use and dashboard refresh
  costs, not repository-wide source line ownership.
- Existing runtime scope evidence: `devscripts/perf-watch.py` and
  `devscripts/perf-attribution.py`; these answer selected engine scopes/owner
  phases, not arbitrary source locations or allocator live bytes.

## 12. Open decisions

1. Which adapters are required for all active repository languages, and what
   coverage threshold makes a combined report useful rather than
   `INCONCLUSIVE`?
2. Which source of truth owns function/line symbolization and report assembly:
   an extension to `perf-watch.py`, a new `profile-report.py`, or the dev-loop?
3. Which allocation profilers can measure live bytes by callsite for native
   C++, Python, and JavaScript with acceptable overhead and correct free/realloc
   accounting?
4. What CPU and memory overhead limits apply to low-rate stack capture versus
   allocation profiling? Do not settle one limit for both modes without
   matched evidence.
5. Is Windows the first supported host, or must the report contract be proven
   on Linux/macOS before implementation can begin?
6. Which stable canonical event names should own `profile.started`,
   `profile.completed`, `profile.coverage`, and `profile.failed`?
7. What report/artifact retention and size cap should apply to raw ETL and
   runtime profile files?

These decisions block changing this status to `AGREED` and block profiler
implementation. They do not block review or independent measurement of current
capabilities.

## 13. Review checklist

- `docs/specs/performance/performance.md`
- `docs/specs/performance/perf-evidence-automation.md`
- `docs/specs/dev-loop/system-resource-measurement.md`
- `docs/operations/performance/wpr-cpu-capture.md`
- `docs/specs/debug-logging/canonical-jsonl.md`
- `docs/workflows/measurement-hypothesis-driven-improvement.md`
- `devscripts/dev_loop/build_resource_sampler.py`
- `devscripts/cpu-wpr-capture.ps1`
- `devscripts/perf-watch.py`, `devscripts/perf-attribution.py`,
  `src/perf/perf-frame.cpp`, and `src/perf/perf-allocator.cpp`

## 14. Migration plan

1. **Agreement and inventory:** settle supported runtime adapters, symbols,
   report owner/schema, overhead limits, event names, and artifact retention.
2. **CPU report:** reuse existing host/process sampling and WPR ETW capture;
   add filtered streaming symbolization and machine-readable source rows for
   native modules; integrate Python and JavaScript samples through approved
   adapters; publish coverage and exact run/test links.
3. **Memory report:** add or integrate allocator adapters that can attribute
   outstanding allocations and frees to call stacks; report live bytes apart
   from OS process memory; measure adapter overhead and coverage.
4. **Unified triage:** combine CPU, memory, runtime scopes, process counters,
   source revision, build identity, and test journals into one ranked report
   with linked next probes.
5. **Regression proof:** run matched idle and active profiles, verify report
   reproducibility and source links, demonstrate missing-symbol and unsupported
   adapter behavior, and confirm the profiler does not mask build/test results.

## 15. Decision log

### 2026-12-10 — Keep source attribution evidence-backed and adapter-based

Decision: define one language-neutral report contract with per-runtime
collection adapters, sampled CPU estimates, and allocation-site memory kept
distinct from process RSS/private bytes. Reuse existing WPR, performance-scope,
run-identity, and resource-sampler owners. Keep this document in DRAFT until
the profiler owners resolve adapter, overhead, event, and retention decisions.

Rationale: existing tools already resolve selected C++ samples and process
resources, but they do not prove that arbitrary source lines own exact CPU or
all process memory. A universal-looking percentage without coverage and
denominators would be misleading.

Evidence/context: user request recorded in `issue-74a220f83f1f`; current owners
and examples are listed in Sections 3, 4, and 11.

Agreed by: DRAFT author; performance and resource owners pending.
