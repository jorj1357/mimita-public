// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Hard-cap dashboard CPU and bound queues

# Task

- Task ID: session-2f5bd3b5e91a
- Session ID: session-2f5bd3b5e91a
- Owner: Codex
- Focus: issue-acf28dc22c85
- Summary: Configured a Windows Job Object hard cap of 0.9% whole-host CPU (maximum 1.0%) for the dashboard process, coalesced stale status refresh requests, and bounded dashboard diagnostic output by dropping oldest diagnostics on overflow while preserving user commands and canonical game journals. The policy config and dashboard spec rule are updated. The isolated cap was applied, but measured samples were 1.03% and 1.04% at a nominal 1.0%; a 0.9% default is now set. Live dashboard cap and CPU measurements remain unverified.
- Status: implemented; isolated cap measured; live dashboard proof pending
- Date, time, timezone: 2026-12-08T18:07:44+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Pre-existing changes

- Exact status output: `git status` is unreliable in this checkout because the
  configured `external/libjuice` submodule denies access. The dashboard source
  and spec also contained pre-existing dashboard-panel/build-history work; it
  was preserved.
- Files not created or modified by this session: unrelated pre-existing work.

# Requested behavior

“can u put it to be like max 1% cpu usage for the entire process and then just
queue twhat its tring to do and then oldest events get deleted”

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Enforce process-wide dashboard CPU budget and bounded queues
- Problem and observed evidence (run/issue link): `issue-acf28dc22c85` targets
  dashboard CPU below 1% of whole-host capacity. Earlier 2-second polling
  evidence was confounded and did not establish a process-wide limit.
- Options considered:
  1. Reduce refresh frequency only — rejected because lowering poll frequency
     does not cap other dashboard threads or startup and cannot bound total CPU.
  2. Apply a Windows Job Object hard cap to the dashboard process, coalesce
     refresh intent, and bound diagnostic events — chosen because the OS
     scheduler enforces the whole-process CPU limit.
- Why this option: user commands remain FIFO and canonical runtime journals stay
  append-only; only stale status refresh intent and oldest in-memory dashboard
  diagnostics can be coalesced or evicted.
- Falsifiable check (event or metric that proves it worked): observe
  `dashboard.cpu_cap.applied` at 0.9% by default (never above 1.0%), then measure the dashboard PID
  over five minutes at <=1.0% whole-host CPU; induce a bounded diagnostic queue
  overflow and observe `dashboard.events.dropped_oldest`, with queue size never
  exceeding its configured capacity and no accepted command lost. Live proof is
  pending.
- Rollback: restore the prior `gui.py`, `dashboard.md`, and remove
  `config/dev-loop/dashboard-resource-policy.json`; preserve all unrelated
  existing changes.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`,
  `docs/specs/dev-loop/system-resource-measurement.md`,
  `docs/specs/debug-logging/canonical-jsonl.md`.
- Exact requirements: `R-DASHBOARD-CPU-01` caps the Windows dashboard process at
  1% whole-host CPU; commands stay FIFO; status requests coalesce; oldest
  dashboard-only diagnostic records are dropped only on bounded queue overflow;
  canonical runtime journals remain append-only.
- Why the change follows the specification: implementation installs a hard-cap
  Job Object before creating Tk or worker threads and uses a max-size diagnostic
  queue that evicts its oldest record when full.
- Conflicts or decisions:

# Exact implementation changes

## File: `devscripts/dev_loop/gui.py`

- Lines/functions/headings: `_dashboard_resource_policy`,
  `_apply_dashboard_cpu_cap`, `run`, `log_dashboard_event`,
  `dashboard_event_writer`, `request_status_refresh`.
- Old content or behavior: no OS CPU cap; event diagnostics printed
  synchronously; status refreshes were rate-limited without explicit
  coalescing evidence.
- New content or behavior: enforce Windows hard cap <=1%; use one latest pending
  status refresh intent; asynchronously queue diagnostics with bounded oldest
  eviction and a dropped-count event.
- Reason: meet CPU budget and prevent diagnostic backlog growth.
- Why unrelated behavior is preserved: control requests remain on the existing
  FIFO queue, and canonical gameplay journals are not modified.

## File: `config/dev-loop/dashboard-resource-policy.json`

- Lines/functions/headings: dashboard CPU, refresh quiet interval, and
  diagnostic queue capacity.
- Old content or behavior: no dashboard resource policy.
- New content or behavior: defaults to 0.9% CPU, 2 seconds between status
  refreshes, and a 256-record diagnostic queue.
- Reason: one owned source for the bounded policy values.
- Why unrelated behavior is preserved: the file is read only by the dashboard.

## File: `docs/specs/dev-loop/dashboard.md`

- Lines/functions/headings: `R-DASHBOARD-CPU-01`, refresh contract, decision log.
- Old content or behavior: only a two-second refresh hypothesis.
- New content or behavior: normative hard cap, queue rules, evidence events,
  failure behavior, and updated decision.
- Reason: make the requested limit and event eviction boundary precise.
- Why unrelated behavior is preserved: existing dashboard behavior remains
  under its prior sections.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/dev_loop/gui.py` | 2-second status throttle, synchronous event print | CPU hard cap; coalesced refresh intent; bounded diagnostic queue | enforce 1% cap and bound stale events | reverse changes listed above |
| `config/dev-loop/dashboard-resource-policy.json` | absent | resource limits | own numeric policy | remove file |
| `docs/specs/dev-loop/dashboard.md` | poll optimization | R-DASHBOARD-CPU-01 | durable behavior contract | restore prior text |
| `docs/architecture/naming/canonical-names.md` | no dashboard resource event rows | four dashboard event names | canonicalize logged names | remove those rows |

# Contract / ABI changes

- Contract: dashboard status/events and process scheduling only; no game ABI.
- Version bump:
- Compatibility:
- Reverse:

# State / schema changes

- Domain:
- Old schema:
- New schema:
- Migration:
- Reverse:

# Deleted paths

- Path:
- Before:
- Why:
- Reverse:

# Diagnostics

- Owner/category: dashboard Python process / `DASHBOARD`.
- Input: policy JSON, current dashboard status refresh requests, dashboard log
  diagnostics.
- Decision: hard-cap current job at <=1%; retain user commands; coalesce status;
  evict oldest diagnostics when the bounded queue is full.
- Output: cap applied/failed, refresh coalesced, and dropped-oldest events.
- Failure or rejection reason: if the OS refuses the cap, dashboard exits
  nonzero before opening Tk; invalid values fall back to safe defaults.
- Rate limiting: event queue capacity configured as 256 by default.

# Validation

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md`
  reviewed; requested 1% scope made explicit and failure semantics specified.
- Tests and exact commands: `python -m py_compile devscripts/dev_loop/gui.py`
  passed; policy JSON parsed successfully; targeted `git diff --check` passed.
  No automated tests were added or run.
- Build status: no C++ inputs changed; no build requested.
- Runtime or hot-reload evidence: isolated Windows Job Object verification
  applied the configured rate to the current test process successfully.
  `dev-loop.py --ensure-dashboard` returned
  PID 7152, but the shell could not inspect that PID and no new
  `dashboard.cpu_cap.applied` record appeared in the visible dashboard log.
  A direct dashboard invocation returned 0 without a new cap record. Runtime
  cap application remains unverified.
- Output files:

# Measured evidence

- Before values: no process-wide OS cap; historical samples are confounded.
- After values: isolated 1.0% Job Object setting measured 1.0335% whole-host
  over 5.166 seconds and 1.0401% over 30.295 seconds. At 0.9%, the same 30-second
  busy-process measurement read 0.8984% whole-host (12 logical CPUs). The live
  dashboard's five-minute result is unmeasured.
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: this is an improvement request;
  no regression was reproduced.
- Related regression paths: none.

# Human acceptance

- Visual review:
- Gameplay review:
- Multiplayer review:
- Still unverified: Job Object applied to the live dashboard, measured CPU
  staying within cap, queue-overflow evidence, and interactive responsiveness
  under the cap.

# Agent handoff context

- Owner: Codex
- Focus: issue-acf28dc22c85
- Files to check: `devscripts/dev_loop/gui.py`,
  `config/dev-loop/dashboard-resource-policy.json`,
  `docs/specs/dev-loop/dashboard.md`.
- What another agent should not redo: the hard-cap and queue policy code is
  present; do not claim runtime proof until `dashboard.cpu_cap.applied` is seen.
- Next exact step: establish the exact dashboard PID, verify the cap event, and
  collect matched five-minute CPU and responsiveness evidence.

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "4852808c5cbd015cdce157edfe4b8a08af40f49d46632d6cfd4ab6b946170761", "dll": "build\\game\\generation-1124\\game-g1124.dll", "generation": 1124, "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1124\\game-g1124.dll", "generation": 1124, "published_utc": "2026-12-08T17:05:03.722Z", "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1124
- Artifact: build\game\generation-1124\game-g1124.dll
- Journal path: C:\mimita-v9\logs\2026-12-08\20261208_175044\client-01\events.jsonl
- Session ID: session-2f5bd3b5e91a

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
(clean)
```

## Captured diff stat

```text
(no unstaged diff)
```

## Captured changed paths

```text
(no unstaged diff)
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T19:03:00.569282Z",
    "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f",
    "latest_successful_source_generation": 5
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "4852808c5cbd015cdce157edfe4b8a08af40f49d46632d6cfd4ab6b946170761",
    "dll": "build\\game\\generation-1124\\game-g1124.dll",
    "generation": 1124,
    "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1124\\game-g1124.dll",
    "generation": 1124,
    "published_utc": "2026-12-08T17:05:03.722Z",
    "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2",
    "status": "ready"
  },
  "progress": {
    "compiled": 20,
    "elapsed_s": 262.01,
    "phase": "build_complete",
    "result": "success",
    "skipped": 67,
    "updated_utc": "2026-12-06T19:02:57.551Z"
  }
}
```
