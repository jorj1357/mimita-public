# Build why and postmortem

- **Status:** active policy
- **Recorded:** 2026-11-27
- **Owner:** root dev-loop / build coordination
- **Related:** `AGENTS.md` gate 6,
  `docs/specs/dev-loop/build-time-observability.md`,
  `docs/specs/dev-loop/change-to-evidence-latency.md`

## Purpose

Every whole-game DLL build must answer three questions without asking the
agent:

1. **Why did this build exist now?** — the note's `why`.
2. **Where did the time go?** — phase seconds, queue wait, slowest TUs, cache,
   resource pressure.
3. **What should we change to make the next one faster?** — concrete
   suggestions with the measured cause.

A build result without these is incomplete, even if it compiles.

## Build note (required)

Before saving compiler inputs:

```
python devscripts/build-note.py --changes "short change summary" \
  --why "why this build exists now" \
  --files path/to/file [--files ...] \
  [--header-fanout N] [--expected-seconds S] \
  [--risk "resource/cache/runtime risk"] \
  [--proof "runtime evidence this build must produce"]
```

Rules:

- `--why` is required by policy. The tool accepts a missing value so a build
  never blocks, but records `why="missing"` and the postmortem flags it as
  build friction.
- `--header-fanout` is required when a header changed. Get it with
  `python devscripts/dependency_graph.py --affected <header>`.
- `--expected-seconds` is the agent's honest estimate; it lets the next agent
  compare actual versus expected.
- `--risk` names resource, cache, or runtime risk (for example "full rebuild
  after object-cache quarantine" or "CPU saturated").
- `--proof` names the runtime command/event that must appear before the change
  is considered proven.

## Postmortem (automatic)

The dev-loop writes a `postmortem` object into:

- `.dev/build-timings/<attempt>.json`
- `dev-loop.game-generation.ready.postmortem` in the run `events.jsonl`
- the build result returned to the caller

Schema:

| Field | Meaning |
|---|---|
| `why` | build-note reason; `why_missing=true` if absent |
| `agent` | note agent label |
| `attempt_id`, `generation` | build identity |
| `changed_paths`, `headers` | what was built |
| `header_fanout` | affected source count, if the note recorded it |
| `seconds.total` | attempt wall time |
| `seconds.worker_total` | worker time |
| `seconds.compile` | compile wall time |
| `seconds.link` | link wall time |
| `seconds.publish` | publish time |
| `seconds.object_scan` | cache/object scan time |
| `seconds.queue_wait_max` / `queue_wait_mean` | per-TU worker queue wait |
| `cache.compiled`, `cache.skipped`, `cache.invalidations` | cache behavior |
| `cache.identity.current` / `cache.identity.previous` | normalized compile-input identities and prior published identity |
| `cache.identity.diff` | bounded field-level explanation for identity changes, or explicit unknown with reason |
| `cache.inventory_before` | selected object-cache path, object/depfile counts, invalid/empty counts, new-directory and seed status |
| `cache.invalidation_reasons` | typed per-cause counts and at most ten example source paths per cause |
| `external_dependencies` | independent external archive cache key, hit/miss, result, and measured duration (for example RocketSim) |
| `slowest_compiles` | top 5 TUs by compile seconds |
| `slowest_translation_units` | top 5 typed rows by compile duration, each with `path`, `compile_seconds`, `compile_duration_ms`, and `queue_wait_ms`; optional `compiler_timing` carries parsed, explicitly non-additive compiler phases |
| `slowest_translation_units_source` | `postmortem` when rows are saved in the attempt summary, or `attempt_timeline_reconstructed` when recent history derives missing rows from that attempt's JSONL; `null` when no rows are available |
| `stage_durations_seconds` | typed map of measured bounded driver stages; `manifest_snapshot` may come from the matching attempt's `stage.completed` or `stage.failed` event. If a stage has no terminal event, leave its exact duration unavailable rather than infer it from the whole-build failure time |
| `stage_durations_source` | `postmortem` when stage timings are saved, or `attempt_timeline_reconstructed` when recent history derives missing stage values from that attempt's JSONL; `null` when no values are available |
| `resource.mean_host_cpu_percent`, `peak_host_cpu_percent`, `minimum_available_memory_mb` | pressure |
| `suggestions` | ordered, measured next actions |
| `metrics_to_watch` | stable list of fields to extend |

## How to act

Read the postmortem immediately after the build:

1. **Why missing?** Add `--why` before the next build.
2. **Compile dominates** → inspect `slowest_compiles[0]`; reduce includes,
   split the TU, or move types out of a shared header.
3. **Header fanout > 50** → split the header or batch dependent changes.
4. **Queue wait high / CPU > 90% / memory < 256 MB** → resource contention;
   move concurrent tests/builds off the critical path, reduce jobs, or schedule
   off-peak.
5. **Object scan high** → cache/index freshness; follow the build self-repair
   runbook before quarantining.
6. **Full rebuild (`compiled > 500`)** → batch related changes; check cache
   invalidations.
7. **Link high** → inspect link input count/bytes; split objects or use a
   targeted link path.

## Adding more useful information

Agents may extend the note and postmortem, provided the fields are stable,
typed, and recorded in this spec. Useful additions:

- per-header fanout and the exact dependent source count;
- expected seconds and actual delta;
- test/run dependency (which proof needs this build);
- cache miss reason from `cache_invalidations`;
- top competing processes and host logical CPU count during the build;
- compile command/cache flags;
- user-visible asset or config reload cost;
- whether the change invalidated the PCH or a generated packet table.

Do not add free-form-only notes. If a metric matters, add it to the
postmortem schema, the build-note fields, and this table.

## Acceptance

- Every published or failed build has `why` (or `why_missing=true`) and a
  postmortem in the timing summary and `game-generation.ready`.
- Postmortem suggestions name a measured cause, not a generic guess.
- A build with a changed header records `header_fanout`.
- Agents can compare expected versus actual seconds and see the top 5 slow TUs.
- Recent build history shows those typed per-TU rows; when an older successful summary lacks the field, it reconstructs them from that attempt's timeline, sets `slowest_translation_units_source=attempt_timeline_reconstructed`, and labels the values as reconstructed.
- Recent build history shows the measured `manifest_snapshot` stage duration for successful and failed attempts; when a summary lacks it, it reconstructs the value from that attempt's `stage.completed` or `stage.failed` timeline row and labels it as reconstructed.
- A started stage without a matching terminal stage event remains unavailable; the dashboard does not present the whole-build terminal time as an exact stage duration.
- Resource pressure is visible as mean/peak CPU and minimum free memory.
- Every full compile explains whether it followed a deliberate compile-input/cache-identity change, an explicit cold build, or unexpected cache loss. Unknown comparisons are labeled `unknown` with a reason.
- RocketSim static-library cache results and duration are separate from game-object reuse, so an external dependency hit cannot conceal a game-DLL object-cache miss.

## Decision log

| Date | Decision | Rationale | Context | Owner |
|---|---|---|---|---|
| 2026-12-13 | Require postmortems to explain object-cache identity changes, initial cache inventory, typed invalidation totals, and external dependency-cache results separately | The 739-file compile in `game-dll-20261213T184928955535Z-8876c5` followed a verified RocketSim include-search change (`-I` to `-idirafter`) that correctly changed compile identity, but its attempt record did not explain that cause. The RocketSim archive itself was a cache hit. | issue-1d8c82e7b1ee / ctx-642c53b3a129 | agent proposal |
| 2026-12-08 | Keep per-TU compile and queue timings as typed `slowest_translation_units` rows in the postmortem, and let recent build history reconstruct the same rows from the attempt timeline when an older successful summary lacks them | Natural G1123 recorded the timings in its JSONL but its saved postmortem omitted the typed list; G1124 had the list. A timeline fallback keeps the dashboard explainable across both summary shapes without changing build behavior | issue-136d4553ff92 | agent implementation |
| 2026-12-08 | Include `manifest_snapshot` seconds in the postmortem and recent build history, reconstructing the value from the attempt timeline for older summaries | The natural G1109 no-op took 3.733s; its largest named stage was manifest snapshot at 1.214s, but only the raw timeline exposed it. Showing the duration makes the largest no-op stage auditable without changing build behavior | issue-136d4553ff92 | agent implementation |
| 2026-12-08 | Preserve typed driver-stage durations for failed attempts and show them in recent history; reconstruct only from a matching `stage.completed` or `stage.failed` event | Natural attempt 899026 failed after a completed 20.858s manifest snapshot, but its saved summary omitted stage durations and the recent-history fallback excludes failed attempts. Earlier attempt 8e50d9 began the same stage and failed without a terminal stage event, so its exact stage time must remain unavailable until the owner emits one | issue-136d4553ff92 | agent implementation |
