// 2026-11-08
/* purpose
* specify how EXE and whole-game DLL builds expose progress and account for elapsed time
* identify whether time is spent waiting, compiling, linking, or publishing
* turn repeated build measurements into evidence for focused improvements
* measure host and process resource pressure alongside build and live-runtime phases
* this file DOES NOT change build authority, scheduling limits, or build inputs
* this file DOES NOT promise an accurate completion percentage
* this file DOES NOT make timing data proof of runtime or gameplay behavior
*/

# Build time and progress observability

## R-BUILD-HEADER-COST-01 — Header rebuild cost history

For each game-DLL attempt, record changed-header dependencies on terminal
translation-unit events using the worker's existing dependency scan. Report
successful compiler invocations and their measured elapsed time, grouped by
header. Count directly changed sources separately. When several changed headers
match a source, report its work in a shared bucket and count the source for
each matching header without assigning its time to any one header. Summed
translation-unit time is parallel work and can exceed build wall time.

The history report ranks headers by exclusively associated compile work and
shows shared work and attempt frequency separately. Missing dependency or timing
evidence stays unknown. Legacy attempts without dependency attribution cannot
be used to rank measured cost. Failed attempts remain visible in per-attempt
evidence and are excluded from the successful-build ranking. The source scan
uses the previous object's dependency list, so associations are estimates of
rebuild burden, not marginal header parse cost or proof of sole causation.

Good evidence includes matching attempt IDs, per-source changed-header lists,
durations and a ranked report. Bad evidence includes double-counted shared
time, invented historical attribution, or reporting summed work as wall time.
The report must require no extra compiler invocation or dependency scan.

Decision 2026-12-24, `ctx-55335abc0f48`. Use existing worker dependency scan
and timing events with the existing build report. Git churn alone misses
uncommitted edits, and attributing whole-build duration to every changed header
double-counts overlapping work. Check with synthetic timing rows covering
shared, directly changed, missing, and failed cases, and inspect the next real
game-DLL attempt for matching event and report totals.

## Audience and authority

This specification is for the dev-loop, its canonical EXE and whole-game DLL build workers, the
dashboard/status readers, and people diagnosing slow builds. It supplements
the build lifecycle in [`dev-loop.md`](dev-loop.md) and the build ownership in
[`agent-lanes-build-authority.md`](agent-lanes-build-authority.md). The
dev-loop remains the EXE build authority; the worker remains responsible for
compilation and linking.

The purpose is to answer, from each build attempt:

1. When was the change or request observed, and how long did debounce and
   scheduler waits take?
2. Which concrete phase is active now, and which source file is compiling?
3. How long did setup, PCH generation, translation-unit compilation, linking,
   validation, and publication take?
4. Which phase dominated wall time, and what evidence supports the next
   improvement?

## Cache reuse and live phase reporting (2026-11-09)

### R-BUILD-HEADER-IDENTITY-01 — Cached objects match their header inputs

An object reused in a game DLL MUST have been compiled against the current
snapshot's repository header contents. File timestamps alone cannot establish
this across immutable snapshots. Record a dependency signature beside each
compiled object using the compiler dependency file and manifest header hashes.
Reject missing or mismatched signatures and rebuild those translation units.
Invalidate legacy cache markers when introducing this contract. A failed build
must not make an old signature valid for a newly written object.

Good evidence is matching signatures for every linked cached object and a
successful pinned server/join run. Bad evidence is a reused object with a
different header signature or a mixed-layout crash. The first migration may
recompile the legacy cache once.

Decision 2026-12-20, issue-84b3d602c5ba. Generation 1434 linked an
`AuthoredBlock` destructor from an older source snapshot with a newer
`MapObjectiveConfig` move. Timestamp-only validation was insufficient.
Per-object signatures preserve incremental reuse. A global header cache key
would rebuild unrelated objects on every header edit.

A lane build must reuse the coordinator's shared ccache when source, compiler,
flags, and precompiled-header inputs match. The build worker normalizes cache
inputs so absolute worktree paths do not create different keys:

- compile source, object, and project-owned include arguments use paths relative
  to the worktree root;
- `CCACHE_DIR` points at the shared coordinator cache;
- `CCACHE_BASEDIR` points at the current worktree root;
- `CCACHE_NOHASHDIR=1` prevents the working directory from changing the key;
- shared external paths (for example the installed GLFW toolchain) are the only
  expected absolute include paths.
- the precompiled header is compiled from a relative source/output path with
  working-directory and file-prefix normalization, so its content does not
  contain the lane worktree path; otherwise every lane PCH gets a different
  cache key even when the source is identical.

The manifest snapshot may reuse a prior content hash when the same path still
has the same size and `mtime_ns`; a changed stat re-hashes the file. This keeps
the request-to-worker interval short without weakening the revision identity
for ordinary edits. Delete `.dev/source-hash-cache.json` to force a full
re-hash, for example after restoring a file and its timestamps by hand.

The build writes `build/progress.json` during the attempt. It reports the active
phase (`setup`, `pch`, `compiling`, `linking`, `staging`, `publishing`,
`build_complete`, `completed`, or `failed`), current translation unit, compiled
and skipped counts, and phase durations. Phase transitions and current-file
updates must be flushed as they happen. The dev-loop status and dashboard read
this file; they must not infer that a build is stuck on the last `[CXX]` line
while the worker is linking or publishing.

For each whole-game DLL attempt, append a `dev-loop.game-build.started` event
to the dev-loop journal with the source generation, revision, a concise note
that saved edits were captured, and bounded changed paths when available.
Append one `dev-loop.game-build.file` event for every compiled or failed
translation unit, with its path, result, elapsed compile seconds, revision,
generation, and UTC observation time. Cache-skip detail must be persisted as
one row per translation unit in the attempt's `.dev/build-timings` stream, not
as one synchronous progress write, stdout line, and journal event per skip.
Report cache-scan activity through a bounded live snapshot at 2-4 Hz and a
compact periodic `dev-loop.game-build.scan` journal event carrying scanned,
skipped, stale, and elapsed values. Emit a final scan summary with the attempt
result. Keep the bounded recent compiled/failed results in
`build/game/progress.json` so the dashboard can show live CXX timing without
parsing journal history. Do not claim a natural-language agent prompt or
author identity unless the build input explicitly supplies it.

A cold build is identified by `compiled` substantially matching the full EXE
translation-unit count and `skipped` being zero. For such an attempt, report the
ccache direct-hit/miss counts and cache size. `player-animation.cpp` or any other
single filename is not evidence of a hang; a stall claim requires no progress
timestamp change, a live worker, and the current phase.

The timing record also reports `scheduler_wait_s`, `pch_s`, `compile_s`,
`link_s`, `staging_s`, ccache hits/misses/errors, and whether the source changed
during the attempt. Whole-game DLL attempts additionally report `build_cause`
(`no_op`, `changed_sources`, `header_fanout`, `identity`, `mixed`, or `rebuild`),
`changed_sources`, `changed_headers`, `changed_header_fanout`,
`header_fanout_top` (bounded top dependents), and `identity_wrapper_count`.
Their immutable worker metrics also include the integer
`pending_compile_tasks` from the matching attempt's latest progress snapshot.
It counts queued and in-flight compile tasks, is zero for a completed no-op or
drained successful build, and is null when progress cannot be matched to the
attempt. This complements the live dashboard count and makes the terminal
attempt record auditable.
Whole-game attempts also report `source_snapshot`, the per-attempt immutable
source tree used by the worker; `source_root` in the worker record identifies
the same tree. Snapshot creation time is separate from manifest, compile, and
link time.
Dependency stats are collected in parallel and the scan reports parse and stat
time separately; neither is compile time. A new lane with identical source should become an
incremental or cached build, not another full cold build.

### R-BUILD-CACHE-EXPLAIN-01 — Cache decision explainability

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| open | Whole-game DLL cache diagnostics | root dev-loop; `devscripts/game_build_worker.py` and `devscripts/dev_loop/game_build.py` | - | 2026-12-13 |

Numbers: no new compile or runtime threshold; cache summary examples are bounded.

Good events: `dev-loop.game-build.started` explains the current and previous
cache identity; the terminal `dev-loop.game-build.scan` accounts for each
translation unit and reports typed invalidation totals.

Bad events: a full compile has unclassified translation units, or an identity
change has no input-level explanation.

Falsifier: the attempt record alone cannot explain why any translation unit
was compiled or skipped.

**Owner:** `devscripts/game_build_worker.py::flags_identity`,
`Progress.record_cache_invalidations`, and `build`;
`devscripts/dev_loop/game_build.py::_worker_metrics_summary`; and
`devscripts/build-report.py` for persisted history.

Every game-DLL attempt records why each translation unit was compiled or
reused, and whether it uses the same object-cache identity as the last
published build. The attempt summary and existing
`dev-loop.game-build.started` / `dev-loop.game-build.scan` records carry:

- The current cache identity and normalized inputs: compiler identity, build
  mode, PCH setting, ordered include-search entries, defines, and other compile
  flags that affect object contents.
- The previous published cache identity and normalized inputs, plus a bounded
  field-by-field difference. If previous inputs are unavailable, report
  `unknown` and why; never infer the changed flag from the hash alone.
- The exact object-cache directory selected and its pre-build inventory:
  object count, depfile count, invalid/empty counts, whether the directory was
  newly created, and whether objects were seeded into it.
- Per-translation-unit compile/skip outcomes and typed causes, aggregated by
  cause in the terminal scan. Causes distinguish absent depfile, unparsable or
  empty depfile, missing/empty object, changed source, changed dependency, PCH
  change, explicit force, and cache-identity mismatch. Keep bounded example
  paths per cause in summary fields while preserving the existing per-TU stream.
- External static dependencies in a separate record, with dependency name,
  cache key, hit/miss, result, and measured duration. RocketSim archive reuse is
  never counted as game-object reuse.

When identity differs from the previous published build, the record states
whether a fresh cache is required by changed compile inputs. If inputs match
but the selected cache is absent or incomplete, it reports cache loss/reuse
failure. A changed include-search order is a compile-input change and must
invalidate affected objects; the worker must not reuse objects across
incompatible settings.

**Good evidence:** the started record explains the selected identity and its
comparison to the previous published identity; the terminal scan accounts for
every source as compiled or skipped with a reason; the postmortem reports
per-reason totals and separately measured external dependency results.

**Bad evidence:** a full rebuild reports only `missing or invalid dependency
file` for every source without saying whether the cache directory was new,
whether flags changed, or whether a prior compatible cache exists; hashes
differ with no input comparison; RocketSim hits are presented as game-object
hits; or missing diagnostic values are written as zero.

**Falsifier:** a reader cannot determine from the attempt record alone why a
translation unit was compiled or skipped, or distinguish a required recompile
after a compile-input change from accidental cache loss.

## Time and identity rules

- Store event timestamps as UTC ISO 8601 with `Z`, following the universal
  format in [`../../architecture/time-and-formatting/time-and-formatting.md`](../../architecture/time-and-formatting/time-and-formatting.md).
- Measure elapsed durations with a monotonic clock. Never derive a duration by
  subtracting wall-clock timestamps.
- The dashboard distinguishes attempt wall time, current phase wall time, and
  time since the last completed translation unit. A heartbeat alone does not
  prove compile progress. During compilation, show a warning after 120 seconds
  without a recorded completion, including when no completion has occurred
  since the phase started. This warning does not establish that a worker is
  hung. Display timestamps as approximate ages when crossing processes.
- Prefer the worker's monotonic elapsed values for attempt, phase and subphase
  clocks. Extrapolate only from a fresh snapshot (at most five seconds old).
  Freeze displayed durations at the last reported value when the snapshot is
  stale, and show its age. Missing durations remain unknown. A fresh heartbeat
  and a recent compile completion are separate signals.
- The dashboard/status must display these as separately labelled values rather
  than one combined clock: attempt elapsed, phase elapsed, last completed file
  and its duration, time since last completion, worker heartbeat age,
  request ID and build attempt ID, published generation, and explicit
  unknown/stale status when data is absent or older than the freshness limit.
- Worker progress snapshots record `worker_pid`, executable, process creation
  time, `heartbeat_utc`, `last_completed_path`, `last_completed_utc`,
  `last_completion_ms`, `last_completion_status`, and bounded output-drop count
  so the GUI and orphan recovery use the same truth. `worker_heartbeat_age`
  advances independently of compile completions and is never presented as proof
  that compilation is advancing.
- Identify every record by build-attempt ID, checkout/lane ID, source
  generation, build mode, and source snapshot identity. On success, also link
  the published artifact ID and executable SHA-256. Failed attempts still
  receive an ID even though they have no artifact ID.
- Build-attempt IDs are unique and sortable: use a UTC timestamp with
  microseconds plus a collision-resistant suffix. The artifact ID remains the
  separate identity of a successful published build.
- Distinguish request/change observation, build-worker start, first useful
  compiler output, compile completion, link completion, and publication
  completion. Do not label the worker's start time as the time compilation
  began if it was waiting for scheduler capacity.
- Preserve the final result and last completed phase for failures. A failed
  build must not inherit the timing summary or result of the previous build.
- A failure must persist and journal its failed phase, a bounded actionable
  cause, the affected path when one exists, the source revision, the attempt
  ID, and the terminal status. A generic nonzero exit code alone is not an
  acceptable failure explanation.

### Changed-source preflight and cache-scan budgets

For a report that proves the change is strictly to existing `.cpp` files, the
worker may compile those changed translation units first and reuse the objects
with the complete-cache marker. This keeps the source-only fast path while
letting a direct compiler diagnostic fail immediately.

For mixed source/header changes, scan the dependency cache first, then compile
all stale translation units—including directly changed sources and header
dependents—in one bounded worker wave. Do not serialize a changed-source
compile wave ahead of its stale dependents: a successful build would pay for
two separate waves. GCC hard-error diagnostics terminate the failing compiler
and cancel its sibling compile processes as soon as the error is emitted.
Record the failed path, compiler output, phase, attempt ID, and source revision.
Header-only changes still require dependency discovery to identify affected
translation units. Linker and final source-coherence failures remain failures
of later phases.

After the dependency scan for a header change, schedule stale translation
units whose cached depfiles name one of the changed headers before unrelated
stale units. The existing depfile is the transitive dependency authority. This
ordering is only a fail-fast hint: compile every stale translation unit exactly
once, preserve the freshness decisions and bounded worker pool, and preserve
manifest order within the dependent and unrelated groups. Record candidate
count, changed-header count, prioritized count and paths, and ordering cost in
the attempt. This improves time-to-first-relevant-error when a dependent fails;
it cannot guarantee a fixed failure deadline for arbitrary errors, compiler
resource contention, or errors that are not represented by changed-header
dependencies. Directly changed `.cpp` files use the early preflight only when
the report proves there is no header or source-set fan-out; in a mixed batch
they join the unified stale-translation-unit wave.

For every attempt, distinguish per-translation-unit dependency-check time from
the wall time spent scanning all depfiles, cache-result recording, worker
output handling, and daemon journal writes. Never present one file's `46 ms`
dependency check as the explanation for a multi-minute scan. While a phase is
active, display its monotonic elapsed time. Do not display initialized `0.000s`
compile/link values as completed work; report a phase result after it runs.
The end-to-end attempt clock begins at accepted request and includes setup,
cache scan, compilation, linking, validation, publication, and any queue delay
owned by this attempt.

### Request approval and wait timing

Keep request lifecycle time separate from worker attempt time. For each
coordination request attached to an attempt, retain the UTC boundaries from
`coord.build.requested`, any actual `coord.build.approved` decision (never an
approval ask), the dev-loop's queued/building transition, and the terminal
published/no-op/failed event. Emit typed
millisecond durations for request-created-to-terminal, request-created-to-
approval, approval-to-queued, queued-to-building, building-to-attempt-start,
and accepted-request-to-terminal. The accepted-request clock begins at
approval; request-created-to-terminal also includes any approval wait. Read
the first `coord.build.updated` timestamps with status `queued` and `building`
from the coordinator event log to distinguish pre-queue delay from time spent
inside the dev-loop queue. Requests without an approval step mark that interval
`not_applicable`; missing event boundaries remain `unknown`, never zero. When
multiple request IDs share one build attempt, preserve one timing row per
request rather than collapsing different waits into one value. Use the
coordinator's UTC event timestamps across process boundaries; do not subtract
monotonic clocks from different processes.

The bounded dashboard history row shows request-created-to-terminal and
accepted-request-to-terminal beside attempt wall time, with approval-to-queue
delay and queued-to-building delay separately labeled. This distinguishes
approval delay, dev-loop queue delay, worker/setup time, and per-translation-
unit queue wait. A build with no coordination request ID reports request
timing as unavailable and still shows its attempt wall time.

The no-change warm-build objective is at most one second from worker start to
validated no-op result on the reference machine, with a separate request-to-
worker measurement. This is a performance objective to measure, not a promise
that a changed translation unit, full DLL link, or cold build completes in one
second. Optimize the largest measured wall-time component first while keeping
external dependency freshness (including Recast Navigation) correct.

A many-file changed-build target is deliberately outside this build contract.
It cannot be met by compiling 50 native C++ translation units and relinking the
239 MB game DLL; measured link and compile costs are recorded in
[`../hotreload/hot-layer-latency-and-language.md`](../hotreload/hot-layer-latency-and-language.md).
That deferred specification owns the hot-layer language/runtime design,
50-file save-to-active budget, and coarse native-module latency; this document
continues to own no-change and ordinary native build measurement.

### Warm no-change fast path

When the requested manifest revision already matches the published
`build/game/current.json`, the published artifact exists, the build mode,
flags identity, object cache, toolchain, PCH, and link-input stamps match, and
a lean dependency scan finds every object fresh, the worker completes as a
validated no-op. A no-op must not write a new `module-identity.h`, must not
compile, link, rename, or publish a DLL, and must not increment the published
generation. It reports success with the existing generation, DLL path, and
code hash plus `no_op: true`; the dev-loop journals that outcome and does not
treat it as a new artifact. The attempt still receives its own sortable attempt
ID, timing stream, summary, and evidence rows.

The lean scan may parse each depfile once and stat each unique dependency once.
It must retain per-object freshness and must include project, PCH, external
(including Recast Navigation), compiler, and link-input stamps. A source
snapshot stamp may be trusted only for the attempt whose snapshot produced it;
a stamp mismatch re-hashes the file before reporting coherence.

Persist per-attempt phase and per-source timing rows beneath
`.dev/build-timings/` in UTC ISO 8601 JSONL, with a final summary and stable
attempt ID. Include request acceptance, worker entry, toolchain/setup, changed-
source preflight, each dependency check, cache-scan wall time, each compile,
queue wait, progress-file write, worker output-handler time, link, coherence
validation, staging/publication, and terminal result. The GUI reads a bounded
live progress snapshot; it does not scan the full JSONL stream during refresh.

Each generation is presented with a large elapsed/total timer and its own
bounded history row. The history row must distinguish preflight, dependency
scan, compiler wall time, link, publication, total attempt time, changed input,
compiled/skipped counts, and attempt ID. While a phase has no honest
completion denominator, show its live elapsed time and subphase instead of a
blank progress card. A generation's live elapsed timer starts when the dev-loop
accepts the attempt and includes setup and scheduler delay; worker-only time is
shown separately.

Nested timings explain, rather than rename, a parent phase. Dependency-scan
subtimers separate dependency-index load/save, depfile parsing, dependency path
normalization (including filesystem resolve calls), external-path
classification/fan-out work, unique-file stat prewarm, and per-object freshness
checks. Report per-translation-unit check min/average/max and the slowest paths;
report why each stale object rebuilt (for example missing object, invalid
depfile, newer PCH, or the exact newer/missing dependency). Compilation reports
the wall interval separately from summed per-TU compiler time, min/max, and
slowest source paths. Link timing identifies the linker response-file entry
count, object count/size, and command duration. Publication is split into DLL
rename/hash, current metadata, generation metadata, external-dependency
collection, and cache-marker writing. Do not add nested durations to the parent
duration: the nested intervals are contained within it.

Show `published_generation` and `latest_live_activation` as separate values.
The latter is read from the current server process journal's most recent
`game.generation.activated` event, searching bounded chunks across its current
and recently rotated journal segments; it includes the run, instance, DLL, and
UTC time. A newer published generation without a matching activation event is
explicitly unproven; never infer runtime activation from `current.json`, a
successful link, or a publish result. Dashboard refresh reads only the tail of
the current journal and a bounded number of attempt summaries.

### Launch latency objective

The dashboard acknowledges a launch keypress in the next rendered frame
(target at most 50 ms) and sends the control request asynchronously so a slow
daemon socket response cannot freeze the view. Record correlated UTC and
monotonic stage boundaries for dashboard press, request enqueue/acceptance,
daemon dispatch, artifact validation/staging, server reuse or readiness,
client `Popen`, and configured launch readiness. Persist these stage records in
the run's `events.jsonl` and surface the same request ID in the dashboard.

When a valid artifact is already selected and a healthy matching server is
running, target at most 100 ms from dashboard keypress to client process
creation. Show server startup/replacement, build wait, map readiness, join
readiness, and other readiness checks as separate elapsed stages. The target
does not collapse these distinct operations into a single zero-second claim.

## Required lifecycle phases

Record start and end monotonic durations for every applicable phase. A phase
that does not apply is marked `not_applicable`; an unfinished phase remains
`running` and exposes its elapsed duration.

| Phase | Required measurements |
|---|---|
| Change detection and debounce | First observed input change, latest coalesced change, debounce start/end, source generation |
| Scheduler wait | Time waiting for the EXE slot; each wait reason and interval, including memory threshold waits; slot acquisition/release |
| Snapshot and setup | Snapshot/source-identity work, toolchain/cache discovery, build preparation |
| PCH | PCH cache decision and generation duration; inputs/hash when available |
| Compilation | Queue wait, start/end and outcome for each translation unit, aggregate compile wall interval, number of compiled/skipped units, and available cache hit/miss result |
| Link | Start/end, outcome, executable size when available |
| Validation and staging | Runtime-file staging, executable validation/hash, artifact metadata write, and each duration separately |
| Publication | Artifact copy/publish start and completion, result, artifact identity |
| Follow-up | Whether source changed during the attempt, queued generation, and when the follow-up was accepted |

Also record the first useful compiler output time and the last progress/output
time. Compiler output is useful progress only when it identifies a phase,
translation unit, or concrete error. Repeated generic status lines must not
make a stalled compile appear active.

For parallel compilation, report both the compilation wall interval and the
sum of per-translation-unit durations. The sum can exceed wall time and must
not be presented as elapsed build time. If process CPU time is available,
report it separately from wall time. Do not continuously sample processes at a
rate that materially slows builds.

## Live status and dashboard

While an attempt is pending or running, status must expose:

- attempt ID, lane/checkout, source generation, build mode, and latest
  successful artifact identity;
- overall state (`pending`, `waiting`, `building`, `linking`, `publishing`,
  `no_op`, `succeeded`, or `failed`);
- active phase, phase start time, phase elapsed time, total attempt elapsed
  time (request acceptance basis), worker-entry elapsed time, and known
  scheduler wait durations;
- current translation unit while compiling, plus bounded recent compiler
  output and the latest error;
- last progress timestamp and worker/daemon liveness or heartbeat sufficient
  to distinguish a live long-running phase from stale status;
- whether a newer source generation is waiting behind the current attempt.

The build worker must flush phase transitions and current-file updates as they
occur. Piped stdout must not leave the dashboard showing an obsolete message
while compilation continues. Status must not invent a percentage when the
compiler cannot provide a trustworthy denominator and completion estimate.

Keep full per-file timing in the attempt record, not in the bounded live status
tail. Status and dashboard remain responsive while the worker runs. Build
observability must not start another compiler, alter scheduler policy, change
the artifact being run, or interrupt a running game.

## Persisted timing record

Write an append-only event stream and a final summary owned by the build
system for every attempt, including failed attempts, at
`.dev/build-timings/<attempt-id>.jsonl` and
`.dev/build-timings/<attempt-id>.json` in that checkout. The stream holds full
per-file and phase timing; the JSON holds the bounded attempt summary and links
to the stream. Keep the active stream append-only and the final summary
immutable. Dev-loop status/history links to both by attempt ID. A successful
artifact's identity also links to the attempt ID. Do not put unbounded
per-file detail into the shared status file.

The summary contains:

- schema version, attempt ID, lane/checkout, build mode, source generation,
  source identity, compiler/toolchain identity, job limit, and cache location
  identity (not credentials or private environment values);
- canonical UTC timestamps and monotonic elapsed durations for lifecycle and
  phase boundaries;
- summary counts for compiled/skipped units, slowest sources, and phase totals;
- a bounded top-five slow-translation-unit view with exact source path,
  compile duration, per-file queue wait, and compiler-internal profile rows
  when the compiler emitted a parsed report; the full per-file stream remains
  authoritative in JSONL;
- phase results, exit code/error, compiled/skipped counts, link output size,
  publish validation/hash result, and final artifact ID/hash when successful;
- source-change/follow-up facts and whether the output belongs to the latest
  source generation.

## Existing owners / reuse map

- `devscripts/game_build_worker.py::Progress` owns worker phase and
  translation-unit events; `scan_entries` owns cache freshness decisions and
  emits terminal cache-skip records.
- `devscripts/dev_loop/game_build.py::_attempt_timeline_metrics` consumes one
  attempt's event stream and `_worker_metrics_summary` attaches bounded
  metrics to the build result.
- `devscripts/build-report.py` reads persisted attempt JSON and JSONL for
  cross-attempt summaries, trace coverage, exclusive phase accounting, and
  optional per-translation-unit output.
- `devscripts/quality/test_agent_coord.py` covers worker event production;
  `devscripts/quality/test_game_build_time_report.py` covers report math and
  legacy record interpretation.

Extend these owners before adding another timing store or reporter.

## Persisted event contract

The JSONL stream contains one start and one completion row per applicable
phase and translation unit, including queue delay and cache result when known.
Each translation-unit row identifies both the normalized source path and the
exact object output path selected for that attempt. It records submitted,
compile-start, and compile-end UTC timestamps; monotonic `duration_ms` and
`queue_wait_ms`; result; attempt/revision/generation identity; compiler/toolchain
identity; and output path on failure. The live progress snapshot shows the
active source and object destination together. Object paths are rooted in the
immutable generation/object-cache location actually used, not reconstructed
from a later generation.

Every translation-unit terminal record, including a cache skip, MUST include
`source_path`, `object_path`, `status`, `queue_wait_ms`, `compile_duration_ms`,
`started_utc`, `ended_utc`, `started_elapsed_ms`, and `ended_elapsed_ms`. A
cache skip records `compile_duration_ms=0`, `compile_invoked=false`, and its
dependency-check interval separately; its object path is the exact object
whose freshness was checked. A started compiler row records `submitted_utc`,
`started_utc`, `started_elapsed_ms`, and queue wait. Its terminal row records
the same identity, actual compiler duration, end UTC, and end elapsed offset.
Elapsed offsets are monotonic milliseconds from that attempt's worker start;
UTC timestamps are for cross-process ordering and display, not duration math.

Phase durations are inclusive wall intervals. A phase may contain translation-
unit work, and translation-unit wall durations may run concurrently. Therefore
phase durations and the sum of translation-unit durations MUST be labeled as
different accounting views and MUST NOT be added together as total build time.
Each phase completion records its attempt-relative `elapsed_ms` endpoint as
well as `duration_ms`. Reports MUST show the attempt wall time once, the sum of
phase interval durations, phase coverage (the union of those intervals),
overlap among phase intervals, and wall time outside phase coverage when the
event stream supports those calculations. Per-phase exclusive wall time counts
only intervals where exactly one phase is active; multiply-covered intervals
are reported as shared phase time, not assigned twice. TU durations remain a
separate parallel-work view. Legacy attempts without enough boundaries are
labeled `unavailable`, never treated as zero overlap.

Every emitted structured build-log line carries a UTC ISO 8601 timestamp and
attempt-relative monotonic `elapsed_ms`. The file event is authoritative for
translation-unit boundaries; compiler diagnostic lines retain their original
content and source/line/column when supplied by the compiler. Do not fabricate
line-level progress for compilers that emit none. Keep timestamps and durations
at millisecond precision or better when available, while batching writes where
per-line persistence would materially slow the build. Report telemetry-write
cost separately so logging overhead remains measurable.
Cache-skip rows may be appended in bounded batches; the live snapshot remains
bounded and no journal event is required for each skip. Every terminal attempt
also writes `build/game/last-attempt.json` with its attempt ID, revision,
generation, status, failed phase, and bounded actionable error, so a failure
remains attributable after the live progress file is replaced. Do not overwrite
prior attempt records when a retry starts. Retention follows the existing
managed artifact policy.

## Diagnosis and use of results

Each completed attempt should produce a concise summary with total elapsed
time, time in scheduler waits, time in build phases, compiled/skipped unit
counts, the slowest translation units, cache outcomes, and publication time.
Where the evidence is available, compare with recent attempts that match build
mode, toolchain, and cache state. Clearly label a comparison as unavailable
when those conditions differ or history is insufficient.

`python devscripts/build-report.py --limit 100` summarizes the latest 100 DLL
attempts. Add `--json --include-translation-units` to include one terminal
source/object timing row per TU for machine analysis. The report distinguishes
attempt wall time, phase interval sum/coverage/overlap, phase-exclusive wall
intervals, unphased wall time, and cumulative TU compile work. Phase wall
intervals may contain TU work, and TU work may execute concurrently; these
views MUST NOT be summed together. Legacy attempts are reported with field
coverage and unavailable timing boundaries instead of inferred values.

Use the measured breakdown to direct investigation:

| Evidence | Investigation direction |
|---|---|
| Scheduler wait dominates | Check competing EXE builds, slot ownership, and wait intervals |
| Memory wait dominates | Check free-memory observations and configured threshold; do not infer compiler slowness |
| Many translation units compile after a header edit | Inspect dependency fan-out and whether the header belongs at the cold-build boundary |
| One or a few translation units dominate | Inspect those units, included headers, compiler cache outcomes, and toolchain behavior |
| PCH dominates or repeatedly rebuilds | Compare PCH inputs and invalidation causes |
| Link dominates | Measure linker wall/CPU time and linked object/executable size |
| Validation or publication dominates | Separate hashing, copying/staging, runtime-file work, and artifact metadata costs |
| Long phase has no recent progress | Check worker and daemon liveness before deciding it is stuck |

Reports may suggest a next investigation, but must label a cause as confirmed
only when the recorded evidence isolates it. Do not automatically change job
counts, scheduler policy, build mode, source ownership, cache configuration,
or hardware assumptions from one timing sample.

## Acceptance evidence

Validate the instrumentation using the existing dev-loop and its normal
compiler pipeline. Capture at least:

1. A no-op or unchanged-input build, showing skip behavior and any fixed
   setup/link/publish cost.
2. A small `.cpp` change, showing the affected translation unit, cache result,
   link, and publication.
3. A header change with multiple dependents, showing the compile fan-out and
   aggregate phase time.
4. A scheduler or memory wait when one occurs, showing that wait separately
   from compiler time.
5. A compiled source row and a failed compiler row, confirming source path,
   exact object destination, UTC start/end, integer duration/queue milliseconds,
   and compiler diagnostic source line when present.
6. A cache-skip terminal row with source/object identity and freshness-check
   boundaries, marked as no compiler invocation.

For each run, reconcile phase durations with total monotonic elapsed time,
confirm the final result belongs to the recorded source generation, and verify
the dashboard updates during the active phase. These are build-process claims;
they do not prove runtime behavior or gameplay acceptance.

The report must keep inclusive phase intervals, exclusive phase intervals,
overlap, uncovered wall time, and cumulative translation-unit work as separate
quantities at millisecond precision.


## Header fan-out and incremental build budget (2026-11-15)

The build worker already has a source+hash object cache and `.d` dependency
files. The missing operational view is header fan-out.

Required reporting:

- top headers by dependent translation-unit count;
- PCH dependents and whether a PCH rebuild invalidated all objects;
- exact objects affected by a header edit;
- whether a build was incremental or forced a cold object set;
- any `cold-link-trial` object deletion, with the deleted count and requester.

Rules:

- No automatic object deletion during ordinary live work. A cold-link trial
  must be explicit and recorded.
- A header edit may rebuild its dependents; record the fan-out before treating
  the build as unexpectedly slow.
- Do not infer a hang from one slow translation unit; use live phase progress.
- Store persisted timing in the per-attempt `.jsonl` stream and `.json`
  summary specified above. Aggregate history must not be committed to git.
- The goal is not "one header changes one file". The goal is one header with
  one owner and a measured, shrinking dependent set.

See `docs/architecture/live-development/incremental-build-and-header-fanout.md`.

## Whole-game DLL generation trace

The root dev-loop builds one immutable whole-game generation at a time. Saved
source notifications that arrive during a build coalesce into the next
generation; they are not one DLL per save or per request ID. The queue view
shows one active generation and at most one next coalesced generation, with
request counts shown as triggers rather than DLL counts.

The trace begins when the dev-loop accepts a game-DLL build request and covers
code-generation checks, source-manifest snapshot and validation, source
coherence hashing, toolchain resolution, generation identity and object-cache
setup, dependency freshness checks for every source, compiler queue wait and
compile per source, optional GLAD compile, link, final coherence check, hash,
and publication. Each phase has UTC start/end times plus monotonic elapsed
milliseconds. A build attempt has one stable attempt ID, source generation,
manifest revision, and output generation.

The current worker selects manifest sources with owner `game`, then excludes
`src/game/probe/npc-target-probe-module.cpp` from the whole-game artifact. It
generates `build/game/identity/module-identity.h`; module wrapper translation
units include it and receive the module-entry symbol mapping. Debug builds use
`-Og -g1`, release builds use `-O2 -g`, both use C++17, project/vendor include
paths, the game-DLL defines, dependency-file output, and optional forced PCH.
Every stale source becomes an object in the persistent flags-keyed object
cache. The linker response file includes all selected object paths, the
optional diagnostic `src/glad.c` object, `libmanifold.a`, GLFW search path,
and the Windows/system libraries in `game_build_worker.py`. The resulting
staging DLL is source-coherence checked, renamed to `game-g<N>.dll`, hashed,
and published via `current.json`.

The generation number and source revision are written into
`module-identity.h`. Since that generated header is an included dependency of
the module wrappers, changing it can invalidate those wrapper objects on each
generation even when their own C++ files are unchanged. Treat the repeated
wrappers as a concrete fan-out candidate; moving generation identity out of
compile-time inputs could reduce rebuilds, but only after verifying the module
identity/ABI contract.

A successful build also writes `build/game/objects/<flags>/complete.json`,
which records the revision, generation, object stat stamps, external
dependency paths, compiler/link identity, and published code hash. The warm
no-op path may validate that marker, the published artifact, and the identity
header without rereading every depfile; any mismatch falls back to the full
per-object dependency scan.

For each translation unit, record dependency-check start/end and duration,
whether a fresh object was reused or compilation was needed, executor queue
wait, compiler start/end, compiler duration, per-event progress-file write
time, and dev-loop output-handler time. Keep all per-source rows in the
attempt's JSONL timing stream; keep only a bounded tail in the live
`progress.json`. The status/dashboard may refresh from the bounded progress
file but must not parse the full timing stream on every refresh.

`total_seconds` measures the entire attempt from accepted build request to
publication. It is not the sum of compile and link alone. Display compile,
link, cache scan, validation, and publication separately. A percentage may
describe source units resolved during the dependency scan or compilation,
using the source count as its denominator. Link, validation, and publication
show elapsed time without a percentage.

Agents may attach a short explanation to the next whole-game DLL generation
with:

```text
python devscripts/build-note.py --changes "NPC behavior fix" --files src/npc/npc-behavior.cpp
```

Before the first compiler-input edit for a DLL change, the agent must queue its
note. Queue a separate note for each independent agent contribution before
those edits are saved. If one coalesced DLL attempt contains changes from
several agents, it consumes and preserves every pending note; it must not
select only the newest note or merge away a contribution. The attempt's live
progress, `[GAME_NOTE]` event, final JSON summary, and final dev-loop journal
event all carry the complete note list. Do not wait for a build to start before
queuing a note.

The script writes a bounded note in the repository's ignored `.dev` state.
The note is explanatory metadata, not proof of which source files compiled.
Changed paths come from the source-manifest diff. Include an author label only
when it is explicitly supplied to the script.

Each terminal whole-game DLL result must be appended to the active dev-loop
`logs/<date>/<run-id>/dev-loop/events.jsonl` as
`dev-loop.game-generation.ready` or `dev-loop.game-build.failed`. The result
record includes the build-attempt ID, source generation, revision, success,
duration, DLL generation/path, code hash when available, request IDs, all
attached change notes, changed compiler inputs, and relative paths to the
attempt `.dev/build-timings/*.jsonl` stream and final `.json` summary. These
run-journal events are the searchable outcome; the attempt JSONL and summary
remain the detailed per-build phase and timing record. A missing note list is
recorded as empty and visible as missing metadata; build success does not
retroactively supply an agent explanation.

### Observed generation 346 trace (2026-11-19)

The live journal for run `20261119_012255` shows generation 346 resolving 642
game translation units: 628 dependency-clean object reuses, 13 compiled
objects, and one failed compile. The worker had reached roughly 194 seconds of
attempt elapsed time before the last cached-unit checks completed; its
compile phase then ended at 231.6 seconds. Summed compiler time is not wall
time because source compilation runs concurrently. The failure occurred in
`src/network/server-npcs.cpp`; the captured GCC output reports an
`rtmintrin.h` include failure and `stdout: Bad file descriptor`. The cause is
not established; do not treat this as a Juggernaut runtime failure.

The 13 compile inputs were the 11 module wrappers
`src/navigation/navigation-policy-module.cpp`,
`src/network/network-policy-module.cpp`,
`src/render/world-rendering-module.cpp`,
`src/npc/npc-perception-module.cpp`, `src/map/map-geometry-module.cpp`,
`src/mapeditor/map-editor-module.cpp`,
`src/physics/movement/actor-contact-policy-module.cpp`,
`src/world/chunk-collision-module.cpp`, `src/npc/npc-behavior-module.cpp`,
`src/render/actor-rendering-module.cpp`, `src/worldgen/infinite-worldgen-module.cpp`,
plus `src/npc/npc-combat.cpp` and `src/network/multiplayer-shots.cpp` (the
change report listed the latter as changed). `src/network/server-npcs.cpp` was
the other changed source and its compile failed. The reason
`src/npc/npc-combat.cpp` was rebuilt is not established by the retained
change report. Thus, 11 of 13 successful object compiles were wrapper fan-out
from the generated identity header, not direct edits to those wrapper files.

In the 244 per-file rows still present in the run journal, the median delay
between the worker's file-completion timestamp and the dev-loop's journal
timestamp was 14 ms, but the maximum reached 25,057 ms. This tail indicates
that output handling or process scheduling also stalled during the scan; it is
not yet attributable to one owner. Progress-file writes were usually in the
tens of milliseconds, with some spikes, and do not alone explain the long
cache-scan phase. The exact contribution of dependency checks, progress
writes, dev-loop journal handling, and machine contention is unavailable
because this daemon did not write the attempt timing stream. The next trace
should compare `dependency_check_ms`, progress-write duration, and
`dev_loop.file_output_handled` duration per source. If handler time dominates,
batch status persistence while keeping journal events live; if dependency
checks dominate, reduce depfile filesystem work. Do not tune compiler jobs
from the overlapping per-file durations.

### Observed generation 351 trace (2026-11-19)

Generation 351 published successfully but took 2016.97 s of worker-elapsed
time. Its measured phases were: changed-source preflight 201.23 s for three
directly changed sources, object/dependency scan 1716.38 s for 628 cache
skips, compile 61.42 s, link 29.91 s, coherence validation 5.48 s, and publish
2.50 s. The scan rows summed only 58.13 s of dependency checks, while the
measured per-skip progress/record overhead summed 1658.10 s. That isolates
synchronous per-skip progress persistence and reporting-wait as the dominant
measured scan component; it does not yet separate worker file writes, heartbeat
lock contention, atomic-replace retries, pipe backpressure, and daemon journal
handling. The retained last 100 rows had small overhead (about 24 ms average),
so the cost concentrated earlier in the scan and was not preserved by the
bounded live tail. Bulk skip reporting and per-source JSONL rows are required
before the next trace can reconcile the remainder.

### Verified generation 353 warm no-op (2026-11-19)

Generation 353 was published by a changed build and wrote
`build/game/objects/b10e3a31b3ae8637/complete.json`. The following
auto-coalesced attempt (`game-dll-20261119T150618864547Z-0fb052`) validated the
marker and finished as a no-op:

- worker entry to completion: 0.403 s;
- object scan: 0.096 s, 642 skipped, 0 stale, `parse_ms=0`, 43 external
  dependency stamps;
- toolchain_setup 73.6 ms, identity_and_cache 19.6 ms, object_cache_scan
  99.2 ms, no_op 9.2 ms;
- no identity write, compile, link, publish, or generation increment;
- complete request-to-result: 36.346 s (codegen 8.5 s, manifest snapshot
  16.6 s, validation 0.04 s, worker-start queue ~3.9 s, worker 0.4 s, result
  handling ~3.2 s).

The run journal carried `no_op: true`, the same generation and code hash, and
`worker_total_seconds: 0.403`. This verifies the batched scan and the separated
worker clock live. The pre-worker codegen and manifest stages remain the
dominant complete-interval cost.

A second live no-op (`game-dll-20261119T151310460091Z-d7eef1`, generation 355,
source generation 28) repeated the result: 0.290 s worker time, 0.052 s scan,
642 skips, 9.927 s complete request-to-result (codegen 3.69 s, manifest
snapshot 5.28 s, validation 0.014 s, worker 0.29 s). Repeated no-op validation
is expected to stay under one second at the worker boundary while pre-worker
codegen and manifest work remain separate measured stages.

## Change-to-evidence and build-friction (2026-11-20)

This specification measures build stages; it does not by itself measure whether
an agent proved the change works. The end-to-end metric is defined in
[change-to-evidence-latency](change-to-evidence-latency.md):
intent/edit → build request → queue → worker → publish/activate → required
`events.jsonl` observation.

For every request record the agent, task/issue, request ID, class, queue wait,
and wait reason. For every build record the artifact/build ID, game generation,
`build_cause`, changed paths/headers, source snapshot, source-changed-during-
build flag, and phase durations. For every pinned test record the EXE and game
DLL identity, run ID, activation stage, and decisive event time.

Create a `build-friction` issue when:

- an EXE rebuild is required;
- `cold_change_guard` classifies a change as `COLD`, `COLD_ABI`,
  `HEADER_REVIEW`, or `UNKNOWN`;
- `build_cause` is `header_fanout`, `rebuild`, or `identity`;
- a compile, link, scan, queue, or activation stage exceeds its measured class
  budget;
- a test proof exceeds its class budget;
- an agent waits for a build/test and the wait is avoidable or above budget.

Record every wait even when it is below budget. An agent may open a
build-friction issue for any wait it considers unnecessary. Auto-created issues
start in `needs_triage` and carry the exact evidence. The original observation
is append-only; a human makes the final decision on the resolution.

No budget is lowered to make a result pass. A build success is not runtime
evidence; build time and event-proof time are reported separately.

## Batch-mode and resource-pressure evidence

Mode 3's batch policy is specified in [`dev-loop.md`](dev-loop.md). Its
measurements must include the complete oldest-edit-to-runtime-evidence interval,
including time waiting for participants to become ready and for the batch to
seal. Do not report only the worker duration as the batch's edit-to-live time.

For each Mode 3 attempt, record a resource sidecar under the attempt's
`.dev/build-timings/` directory (or an equivalent canonical per-attempt
location), keyed to the build ID, source generation, root dev-loop run ID, and
any pinned runtime run IDs. Keep append-only UTC samples with monotonic
timestamps at approximately one-second intervals from baseline through the
build burst and return to baseline. Capture:

- host logical CPU count, whole-machine CPU utilization, available/committed
  memory, paging/pagefile activity, and disk activity;
- each relevant process's PID, parent PID, role, executable/command identity,
  CPU time/utilization normalized both to one logical CPU and to total machine
  capacity, resident/private memory, and lifetime;
- MiMITA server/client process identity, exact live mode and workload from the
  runtime journal, player/NPC counts, FPS or server tick data when available;
- active build stage, compiler/linker child processes, concurrent attempts,
  and the top competing processes during each sample.

Take a baseline with the same game workload before the build; sample while the
build is active; record the owned compiler/linker process-tree exit boundary;
and continue sampling until host and game resource use return to the matched
baseline window. This distinguishes game cost, build burst, and unrelated
processes. Missing samples or unavailable counters are explicit unknowns, not
zero. Do not attribute a slow build to CPU or memory pressure without
time-aligned resource samples covering the slow phase.

Compare Mode 1 and Mode 3 using the same source edit class, cached/uncached
condition, live game mode and workload, process set, and proof target. Alternate
trial order to reduce warm-cache bias. Start with at least five paired
screening trials for a small one-translation-unit edit, a multi-source edit,
and a header-fanout edit; require at least twenty paired trials per mode before
making p95 claims. Add multi-client/resource-pressure trials only when the
available-memory guard says the test can run safely. Report all failed,
superseded, and timed-out attempts, not only successful fast samples.

The root whole-game DLL attempt wrapper starts and stops this sampler for every
attempt, including failed and no-op attempts. Its append-only resource JSONL and
summary live beside the attempt timing record and are linked from the attempt
summary. Telemetry failures never fail a build; they produce an explicit
`unavailable` or `partial` status with a reason. The shared coordination
`brain_check` surfaces an active attempt with no sidecar and completed attempts
with missing or partial telemetry as stable `build_resource_gaps`. Agents
record each new gap once in the relevant issue and coordinate the next check;
they must not infer that pressure caused a slow stage without aligned samples.

The comparison reports p50/p95 and sample counts for oldest edit to batch
seal, seal to worker, preflight/scan, each changed and skipped compile unit,
link, publish, activation, and activation to decisive owner-level runtime
event. Also report complete edit-to-evidence time, attempt count per batch,
compiler-present duty cycle, peak and average host/process CPU and memory,
pagefile activity, and time to return to baseline. A Mode 3 acceptance sample
must show no native build request between save and seal, one attempt for the
sealed revision, no owned compiler/linker child at proof start, the exact
published DLL generation active in the intended same-PID runtime (when the
target is a DLL), and the expected behavior event in that run's journal. Report
the <=10-second target against the complete interval and its declared change
class; a faster worker does not pass if readiness wait or runtime proof exceeds
the target.
## Revision-gated queue and dependency cache

The whole-game queue is keyed by source revision, not by request ID. Requests
for one revision attach to the same attempt. A newer revision supersedes older
pending requests and produces at most one follow-up build after the active
attempt ends. A failed revision is latched: it is not automatically retried
until the source changes or an explicit retry is requested. Transient
permission/publish failures may retry once after the environment clears;
compile failures do not.

The worker stores parsed dependency lists in
`build/game/objects/<flags>/dependency-index.json`, keyed by source path,
source hash, depfile size, and depfile mtime. Unchanged depfiles are not parsed
again. Header fan-out and freshness checks reuse the cached lists; changed
sources or depfiles invalidate only their entries. The index is bounded to the
current source set and written atomically.

Before a build, the loop prunes dated logs, old snapshots, and unreferenced
generations. If disk remains below the configured reserve after pruning, the
attempt fails with `disk_low` before compile. Progress, timing, and summary
writes use unique temporary names and bounded atomic-replace retries so one
writer cannot block another.

## Decision log

| Date | Decision | Rationale | Context | Agreed by |
|---|---|---|---|---|
| 2026-12-20 | Use reported monotonic durations and freeze dashboard clocks when snapshots are older than five seconds. | An advancing wall clock can suggest ongoing work after the worker stops reporting. | issue-2791810bc8df / ctx-8ab021102b79 | agent proposal |
| 2026-12-20 | Display attempt elapsed, phase elapsed, last completed file/duration, time since completion, worker heartbeat age, request/attempt IDs, published generation, and unknown/stale status as separate values. | Generation 1417 had a fresh progress-file heartbeat while no compile completions were recorded; combining clocks hid which signal was stale. | issue-2791810bc8df / ctx-871d244ed309 | agent proposal |
| 2026-12-20 | Show the age of the last recorded compile completion separately from phase wall time. | Generation 1417 kept updating its heartbeat while its last recorded completion remained at 17:00:19Z. A live heartbeat cannot establish useful progress. | issue-7d3dcfd7433b / ctx-d85c7723d1e5 | agent proposal |
| 2026-12-13 | Record normalized compiler/cache identity inputs, compare them to the previous published build, inventory the selected cache before compilation, aggregate typed invalidation reasons, and report external dependency caches separately | Attempt `game-dll-20261213T184928955535Z-8876c5` reported 739 `missing or invalid dependency file` invalidations under a new cache identity, but its record did not explain the changed setting. Review of the active worker diff verified the cause: RocketSim include directories changed from `-I` to `-idirafter` so Bullet's `VERSION` file could not shadow the standard C++ `<version>` header. This intentional global compile-input change required a new object identity. The attempt separately reported the RocketSim archive as a cache hit, so external-dependency reuse and game-object reuse must be visible independently. Never bypass compile-flag identity because stale objects can create invalid DLLs. | issue-1d8c82e7b1ee / ctx-642c53b3a129 | agent proposal |
| 2026-12-10 | Normalize every depfile dependency through any `.dev/build-snapshots/<id>/source/` prefix to its live-tree path, and make the cache-marker fast path reject a set whose newest object is older than any project `src/`/`include/` header or source | Generation-1192 linked a `server-packets.o` compiled against a pre-growth `ServerGamemodeState` for over an hour. Its depfile named the 17:50 snapshot, so `relative_to(SOURCE_ROOT)` failed, the live header was never stat'ed, and the object stayed "fresh" while `server-gamemode.o` used the new layout. `matchMode` was read 0x68 bytes early, over the empty `std::vector<KillRewardRecord>`, and the json log copied `{data=nullptr,size=0}` as a std::string -> four ACCESS_VIOLATION reads at 0x0 in run 20261210_223230. The fast no-op marker additionally validated only the PCH and external deps, so a project edit could not invalidate it | User report; issue-91d829eed477 | agent proposal |
| 2026-12-09 | Persist and display per-request creation, approval, dev-loop queue, and terminal timing separately from attempt wall time; use the ready artifact's `published_utc` as successful non-no-op request terminal | Natural attempt 5e50dd spent 195.258 s from request creation to approval, 6.933 s approval-to-queued, 0.038 s queued-to-building, 0.028 s building-to-attempt, and 966.302 s approval-to-ready. The attempt summary completion precedes `ready.json` by 27 ms, while the dashboard history exposed attempt timing only. The acceptance clock alone hides approval delay; the request-created clock alone hides which queue owned it | User's active build-observability goal; issue-136d4553ff92 | agent proposal |
| 2026-12-08 | Include per-file queue wait and available compiler-profile details beside compile duration for the bounded top five slow TUs in the postmortem | The attempt JSONL already has these typed rows, while the summary kept only compile durations and aggregate queue statistics; the extra view makes the dominant compilation cost directly actionable without rescanning logs | User's active build-observability goal; issue-136d4553ff92 | human |
| 2026-12-07 | Persist the exact output object path and millisecond UTC/monotonic boundaries for every translation unit; timestamp structured build-log rows | Makes each compiler action and its destination traceable while keeping per-line telemetry cost observable | User clarification in this session; issue-136d4553ff92 | human |
| 2026-12-08 | Require source/object identity and explicit start/end boundaries on every TU terminal row, including cache skips; label phase wall intervals separately from exclusive attempt accounting and parallel TU work | Prevents missing object destinations and prevents overlapping or nested durations from being mistaken for additive build time | User request; issue-136d4553ff92 | human |

Decision 2026-12-26, context `ctx-fc41dabfbadb`,
issue-136d4553ff92. Coalesce dev-loop build-state persistence instead of
writing full dev-loop state for every stage or raw child stdout line. The
game-build output handler (`_record_game_build_output`) updates in-memory
build detail/message and appends bounded stage/result journal events only; it
does not call `save_state`. The main loop persists state at its bounded
cadence, and terminal completion (`drain_game_build_completions`) still
performs the synchronous terminal save. Start the worker before the single
admission state write. Measure the formerly unexplained gaps with
`pre_manifest_*` driver subphase timings and `stage.handler.completed`
progress-write/on-output durations. Rejected: unbounded async state writer
(terminal durability/race risk), skipping terminal or failure state (status
loss), and disabling validation/tests (correctness gate). Falsifiable check:
an approved build attempt shows no per-line `save_state` in the output path,
stage handler timings stay sub-10 ms on idle hosts, terminal state and journal
records are present after success/failure, and no-op/one-cpp pre-worker gaps
drop materially versus the pinned 042d2e/785185 baselines.

Measured 2026-12-26, generation 1614 (`game-dll-20261226T213216686964Z-45f8a6`,
one-game-cpp after T1): stage handler progress writes 2-4 ms and on_output
0.04-0.12 ms with no per-line save-state stalls; pre-manifest prune logs
703 ms and prune snapshots 3625 ms under host pressure. Generation 1618
(`game-dll-20261226T230150723587Z-4fef84`) completed with terminal state and
journal intact; its 1054.919 s wall was dominated by host contention
(100% peak CPU, 711 MB min free RAM, 986.401 s max queue wait). Matched
no-op/private-header and clean uncontended before/after total measurements
remain open in issue-136d4553ff92.

Decision 2026-12-27, context `ctx-cba7acfccc39`, issue-136d4553ff92. Remove
duplicate fixed work from the pre-worker and worker critical paths without
changing validation policy or build authority:

- Run the independent correctness gates (`resident_state_codegen.py`,
  `packet_registry_codegen.py`, `test_network_trace.py`,
  `test_packet_registry_codegen.py`) concurrently in one bounded pool. Every
  gate still runs under its existing timeout and failure semantics; no path
  filter or cache bypass is added.
- For a strictly source-only change report, the object-cache marker project
  mtime walk ignores only the explicitly changed source paths, which are
  compiled and freshness-checked separately. Any other newer source/header,
  unsupported delta, header change, or stale changed object still falls back
  to the full dependency scan.
- Compile the generated `module-identity-provider` TU in the same bounded
  compile batch as the changed-source preflight or stale dependency work, so
  its startup/compile overlaps real work instead of serializing a second
  compiler start. Its actual TU duration is recorded as an overlapped
  subphase.
- Start the admission CPU/RAM sample on a background thread at worker entry
  so its 0.4 s measurement window overlaps manifest read and source coherence.
  Share a fresh host-resource sample for clustered capacity decisions for up
  to 1 s; live compile-batch capacity resampling every 5 s is unchanged.
- Cache pinned RocketSim/RocketGPU source-tree hashes and tool probe results
  (`version`, `dumpmachine`) by exact file set, size, mtime, pinned revision,
  and executable stat. The git clean/revision check still runs every build; a
  mismatch, missing file, 24 h age limit, or
  `MIMITA_DEPENDENCY_FORCE_REHASH=1` forces a full content rehash. Cache files
  are derived data under `build/dependencies/`.
- When the source-only marker proves exact size/mtime for every unchanged
  published object, verify COFF link inputs only for new/changed objects plus
  the generated identity object; otherwise run the full verification.
- Compute the manifest change report against the last published generation
  snapshot/revision, falling back to the manifest sidecar only when no
  published snapshot is available. A failed attempt must not poison the diff
  base and force a full scan on the next retry.
- On source-only marker reuse, still emit explicit skipped translation-unit
  timing rows for every unchanged source so the attempt JSONL preserves
  per-TU reasons and the canonical dependency graph mapping.

Rejected: disabling or skipping gates or link verification (correctness),
path filters (can miss network/schema coupling), unbounded async telemetry
(terminal durability), persistent workers (lifecycle/isolation risk), and
toolchain/profile/link-flag changes (owner decision).

Falsifiable check: an approved single-gameplay-cpp attempt records
`scan.source_only_cache_marker` outcome `reused`, overlapped
`compile.module_identity_provider`, admission phase without the 0.4 s serial
window, dependency `cache_hit` subphases without full content rehash on the
second attempt, `link.input_verify` mode `marker_verified_unchanged` with only
changed/generated objects opened, all four gates passing, and a runtime
journal proof after `game.generation.activated`.

Measured 2026-12-27: generation 1622 baseline
(`game-dll-20261226T234404136301Z-3303bc`, `player-render.cpp`) had object scan
1.252 s (marker fallback), admission 0.404 s, generation/cache setup 0.222 s,
identity-provider compile 0.434 s serialized, sequential gates 0.756 s, and
dependency setup 0.610 s idle. Generation 1623
(`game-dll-20261227T005913114470Z-429946`, `physics-friction.cpp`, host mean
CPU 55.98%, peak 80.9%, min free RAM 2.68 GB) recorded marker `reused`, object
scan 0.011 s, overlapping gates 0.538 s wall, identity provider overlapped
inside the 13.49 s preflight (1.99 s), admission 1.8 ms, generation/cache
setup 10.9 ms, link input verify 0.620 s (still full), live client/server
activation, but dependency hashing rose to 4.50 s under load and the
one-shot probe was placed in an unused legacy friction function. Generation
1624 (`game-dll-20261227T010734894303Z-874c47`, `actor-pair-collision.cpp`,
host mean CPU 87.13%, peak 99.3%, min free RAM 2.03 GB, and an unrelated
background analysis process competing for CPU) recorded marker `reused`
(0.158 s), link input verify 14.3 ms (`marker_verified_unchanged`, 3 checked /
794 reused), overlapping gates 0.675 s wall, dependency first-run cache fill
rocketsim 0.912 s / rocketgpu 0.591 s, and live proof
`diagnostic.cpp.reload_probe` (`actor-pair-reload-probe-v1`) in server-01,
client-01, and server-gui journals after `game.generation.activated` for
generation 1624. Generation 1626
(`game-dll-20261227T012254220048Z-0d0af3`) measured the failed-attempt diff
base defect: after failed attempt `cdc209` wrote a stale manifest sidecar, the
retry diffed against itself (empty changed set), ran a 12.6 s full scan and
7.6 s full link verify. Pinning the diff base to the published snapshot fixed
this; generation 1627 (`game-dll-20261227T012751224904Z-7f1f55`, private
header `npckillfeed-log.h`, fanout 1) recorded `diff_base_source:
published_snapshot`, `changed_header_count: 1`, a 4.43 s header full scan and
one owner TU compile (13.16 s) under 91% host CPU / 767 MB free RAM. Total
wall time is still dominated by TU compile and monolithic link under host
load, not the removed fixed stages; a widely shared header rebuild was not
executed under that unsafe resource pressure. Generation 1629
(`game-dll-20261227T013733726041Z-4bf357`, pure game source-only
`npckillfeed-log.cpp`) recorded marker `reused` (0.280 s including explicit
skip-row emission), object scan 0.055 s, 797 completed TU rows (2 compiled /
795 skipped), marker-aware link verify 13.6 ms (2 checked / 795 reused),
published-snapshot diff base, and live activation in client/server; total
24.217 s with compile 7.663 s and monolithic link 6.722 s under 88% host CPU.

### R-BUILD-LINK-DEADLINE-01 — Bound linker execution

The game DLL worker bounds the linker subprocess tree independently of the
whole-attempt deadline. The default is 600 seconds, configurable with
`MIMITA_LINK_TIMEOUT_SECONDS` within 30 to 1800 seconds. On expiry the worker
terminates its own linker tree, records a link timeout with the configured
duration and captured output, and fails without publishing the staging DLL.
A completed link retains its normal result. The whole-attempt deadline still
applies when it expires first.

Good events include a normal link completion or an explicit link timeout.
Bad events include an unbounded linker wait or publication after a timeout.
A timeout establishes elapsed time, and does not establish a deadlock cause.

Decision 2026-12-23, context ctx-04da3e31e768, issue-a1ae485b0002. Attempt
game-dll-20261223T201749908876Z-109854 reached the 3600-second attempt limit
after the linker stopped making observable progress. A separate link deadline
limits wasted time. A phase warning alone cannot establish a stall. Verify
with a short-lived and a deliberately sleeping subprocess without compiling.
