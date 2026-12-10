// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Add dashboard resource budget regression

# Task

- Task ID: session-20261209-014342
- Session ID: session-20261209-014342
- Owner: dashboard-resource-regression
- Focus: Dashboard resource and queue regression
- Summary: Added a five-minute live Windows dashboard resource regression runner for <=2% mean whole-host CPU and <=100 MiB working set/private bytes. Added tests for policy budgets, 20,000 FIFO lossless control items, and oldest-first eviction only in bounded diagnostics. Updated dashboard spec and policy. Invoked dev-loop --ensure-dashboard (reported PID 6460); desktop inventory still shows a separate minimized dashboard PID 264270, so visual opening and live resource measurement remain unverified.
- Status: completed; live runtime evidence pending
- Date, time, timezone: 2026-12-09T01:43:44+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

- Open or restore the dashboard so it can be used.
- Keep the dashboard at or below 100 MiB RAM and 2% CPU while preserving a
  long lossless FIFO for user commands and dropping only oldest expendable
  dashboard diagnostics when their bounded queue fills.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Add a live resource budget runner and test queue guarantees
- Problem and observed evidence (run/issue link): issue `issue-acf28dc22c85`
  had historical dashboard samples over 100 MiB private bytes and CPU above
  2% whole-host; the latest Job Object experiment measured 0.8984% for an
  isolated busy process, not the live dashboard.
- Options considered:
  1. Treat the isolated CPU cap sample as dashboard proof - rejected because
     isolated measurements do not cover the dashboard's memory or activity.
  2. Add a five-minute sampler for the live PID plus functional queue tests -
     chosen because it measures the actual process while testing FIFO retention.
- Why this option: it directly measures peak working set/private bytes and mean
  whole-host CPU, with no test-only worker or synthetic GUI process.
- Falsifiable check (event or metric that proves it worked): run
  `python devscripts/quality/dashboard-resource-regression.py --pid <PID>`;
  it passes only at <=2% mean whole-host CPU and <=100 MiB for both memory
  counters across 300 seconds. Unit tests verify 20,000 commands remain FIFO
  and all oldest-first diagnostic evictions retain the newest records.
- Rollback: remove the new regression files and `memory_limit_mb` policy entry;
  revert the specification decision block.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`
- Exact requirements: `R-DASHBOARD-CPU-01`; whole-process CPU cap; 100 MiB
  working set/private budgets; long lossless user-command FIFO; discard oldest
  only from bounded dashboard-only diagnostics; never alter run journals.
- Why the change follows the specification: adds repeatable measurements and
  tests for the existing contract, and records the user-requested RAM ceiling.
- Conflicts or decisions: a 300-second live sample and visible desktop access
  could not be completed from this workspace; no runtime pass is claimed.

# Exact implementation changes

## File: `config/dev-loop/dashboard-resource-policy.json`

- Lines/functions/headings: `memory_limit_mb`
- Old content or behavior: no dashboard memory regression threshold.
- New content or behavior: sets memory budget to 100 MiB.
- Reason: single numeric target shared by spec and live measurement script.
- Why unrelated behavior is preserved: only the resource check reads this new
  setting; CPU cap, queue policy, and daemon/game processes remain unchanged.

## File: `docs/specs/dev-loop/dashboard.md`

- Lines/functions/headings: `R-DASHBOARD-CPU-01`, Decision log
- Old content or behavior: only CPU cap and queue semantics were specified.
- New content or behavior: adds 100 MiB memory budget and five-minute live
  CPU/memory evidence contract.
- Reason: make user resource targets falsifiable.
- Why unrelated behavior is preserved: explicitly keeps command FIFO and
  diagnostic-only oldest-first eviction.

## File: `devscripts/quality/dashboard-resource-regression.py`

- Lines/functions/headings: Windows PID sampling CLI
- Old content or behavior: no live process resource budget checker.
- New content or behavior: samples CPU, working set, and private bytes at 1s
  intervals for 300 seconds by default and returns failure if a limit is missed.
- Reason: measure the actual dashboard process without substituting an isolated
  load generator.
- Why unrelated behavior is preserved: read-only sampler; does not manage or
  stop the dashboard.

## File: `devscripts/quality/test_dashboard_resource_budget.py`

- Lines/functions/headings: policy, FIFO, diagnostic overflow tests
- Old content or behavior: no regression test for the CPU/memory policy or queue
  retention boundary.
- New content or behavior: asserts configured budgets, drains 20,000 FIFO items,
  and verifies bounded diagnostic eviction retains newer entries.
- Reason: guard the requested queue and budget contracts.
- Why unrelated behavior is preserved: tests in-memory queue semantics only.

- Lines/functions/headings:
- Old content or behavior:
- New content or behavior:
- Reason:
- Why unrelated behavior is preserved:

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/dev-loop/dashboard-resource-policy.json` | No memory threshold | `memory_limit_mb: 100` | Resource target | Remove field |
| `docs/specs/dev-loop/dashboard.md` | CPU/queue only | CPU, memory, measurement contract | Acceptance | Revert the added decision |
| `devscripts/quality/dashboard-resource-regression.py` | Missing | Live resource sampler | Runtime measurement | Delete file |
| `devscripts/quality/test_dashboard_resource_budget.py` | Missing | Queue/resource regression tests | Regression safety | Delete file |

# Contract / ABI changes

- Contract:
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

- Owner/category:
- Input:
- Decision:
- Output:
- Failure or rejection reason:
- Rate limiting:

# Validation

- Focused skill paths and results:
- Tests and exact commands:
  `python -m unittest devscripts.quality.test_dashboard_resource_budget -v`
  (3 passed); `python -m unittest devscripts.quality.test_dashboard_build_state
  -v` (7 passed); `python -m py_compile
  devscripts/quality/dashboard-resource-regression.py
  devscripts/quality/test_dashboard_resource_budget.py` (passed).
- Build status:
- Runtime or hot-reload evidence:
- Output files:

# Measured evidence

- Before values: live dashboard resource values unavailable. Prior Nov 27 sample
  in `issue-acf28dc22c85` recorded 114.30 MiB mean and 159.92 MiB peak private
  bytes; a Dec 6 dashboard sample recorded 5.38% whole-host CPU.
- After values: live measurement not captured. Queue test processed 20,000
  FIFO controls with no loss; diagnostic queue remained at configured capacity.
- Timestamps: static tests 2026-12-09; live 300s sample pending.
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review: root dev-loop `--ensure-dashboard` returned
  `required=true pid=6460`; CUA still showed dashboard PID 264270 minimized.
  Shell could not inspect the desktop PID, so visible restoration is unverified.
- Gameplay review:
- Multiplayer review:
- Still unverified: whether PID 6460 is visible to the user's desktop, whether
  the minimized desktop PID was restored, and five-minute live CPU/memory limits.

# Agent handoff context

- Owner: dashboard-resource-regression
- Focus: Dashboard resource and queue regression
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "c209740d6cb29dd64aa54b1be2eb9f768eaca43428a5dbe7d7cb8f877a980cf6", "dll": "build\\game\\generation-1128\\game-g1128.dll", "generation": 1128, "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1128\\game-g1128.dll", "generation": 1128, "published_utc": "2026-12-09T01:38:11.378Z", "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1128
- Artifact: build\game\generation-1128\game-g1128.dll
- Journal path: C:\mimita-v9\logs\2026-12-09\20261209_011345\client-01\events.jsonl
- Session ID: session-20261209-014342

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
    "code_hash": "c209740d6cb29dd64aa54b1be2eb9f768eaca43428a5dbe7d7cb8f877a980cf6",
    "dll": "build\\game\\generation-1128\\game-g1128.dll",
    "generation": 1128,
    "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1128\\game-g1128.dll",
    "generation": 1128,
    "published_utc": "2026-12-09T01:38:11.378Z",
    "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28",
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
