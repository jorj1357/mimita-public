// 2026-11-27
/* purpose
* define the cheap checks that MUST pass before a whole-game build may run
* make compile errors, fan-out, and resource pressure visible before a build slot
* tie a passing check to the exact frozen source revision that will be built
* this file DOES NOT grant compiler authority to agents
* this file DOES NOT replace the root dev-loop as the only build authority
* this file DOES NOT claim a static check can prove a link
*/

# Build preflight and admission

**Status:** Desired behavior contract.

## Why

A build is expensive and single-flight. Today the first time a syntax error or
a 300-file header fan-out is discovered is inside the build. That wastes the
slot and blocks every other agent.

The build request must become the **seal** of work that is already known to be
healthy, not the first compile.

## Authority

The root dev-loop owns every check and every build. Agents request a check or a
build; they never invoke a compiler, a worker, or a second loop directly.

A check is not a build:

- it does not link, publish, activate, or change `current.json`;
- it does not consume a build slot;
- it may use the compiler at low priority with bounded jobs;
- it produces a durable `check` record and events.

## Definitions

```text
revision       SHA-256 of the frozen source snapshot
snapshot       the exact bytes a build would compile
check record   durable proof that one revision passed the ladder
build slot     the single whole-game build permit
admission      the resource gate before a check or build may start
```

A build MUST compile the same frozen snapshot that the check validated. If the
snapshot hash differs, the check is invalid.

## Check ladder

Run cheapest first. Stop at the first failure and report the owner.

### C0 — snapshot and revision

- Freeze the source tree exactly as a build would.
- Compute the revision SHA-256.
- Record changed paths and the previous revision.
- Cost: milliseconds.
- Failure: unreadable or changing source tree.

#### Source inventory exclusions

The source manifest and its change watcher cover build inputs only. Excluded
root directories are not source files, compiler inputs, or revision inputs.
The root inventory stamp must be based on eligible root entries so adding,
removing, or changing files beneath an excluded root does not invalidate or
rescan the source inventory.

`.tmp.driveupload/` is an excluded, local-only staging directory for Drive
uploads. It is Git-ignored and excluded from the manifest's C++ inventory and
source-change watcher. Upload contents must never affect a build revision,
manifest retry, compiler input, or object-cache identity. If a file is meant to
be built, move it into a tracked source/config path before requesting a build.

This exclusion applies to files under the directory and to creating/removing
the directory itself. Keep the rule aligned in `.gitignore` and
`devscripts/source_manifest.py` (`EXCLUDE_DIRS` and root inventory stamps).

### C1 — dependency and fan-out

- Read compiler `.d` files for the snapshot.
- Report the exact affected translation units for every changed header.
- Compare each changed header against its budget.
- Reject when a header exceeds its budget and the diff adds a dependent.
- Cost: 0.1–0.3 s for the current graph.
- Output: affected count, top headers, estimated compile seconds.
- Failure: over-budget fan-out, unresolved include, dependency cycle.

### C2 — include lint

- A new include of an over-budget header from a leaf `.cpp` is rejected unless
  the file is already an allowlisted owner.
- A hot header including a cold or aggregate header is rejected.
- A new public header without a single owner is rejected.
- Cost: milliseconds.
- Failure: ownership or dependency-direction violation.

### C3 — syntax check

- Compile **changed translation units only** with `-fsyntax-only`.
- Use the same compiler, include paths, defines, PCH, and C++ standard as the
  real build.
- Use memory-aware jobs and below-normal priority.
- Cache by source hash plus flags identity.
- Cost: roughly 30–60% of a normal compile for the same TU.
- Failure: syntax, type, include, or template error, routed to the owning file.
- Known limit: a TU that takes 100 s to compile still costs tens of seconds to
  syntax-check. Such a TU is a build-performance defect and MUST be split.

### C4 — symbol and link preflight

- Maintain a persistent symbol index per object cache: defined and undefined
  symbols.
- Update the index only for objects rebuilt by this revision.
- Compare undefined references against defined symbols across the link input.
- Detect duplicate strong definitions and missing definitions.
- Cost: 0.2–1 s for the current object set.
- Failure: missing definition, duplicate definition, obviously incompatible
  object set.
- Honest limit: inline functions, template instantiations, weak symbols, and
  archive ordering mean this is a strong filter, not a proof.

### C5 — estimate and admission

- Estimate compile and link seconds from per-path history.
- Evaluate admission.
- Produce the top three actions that would reduce the estimate, with seconds.
- Cost: milliseconds.

## Admission

Admission has hard blockers and advisory pressure.

Hard blockers (the build does not start):

```text
halt or freeze active
another whole-game build active/queued/approved
a requested path is under another agent's edit lease
free disk below the configured minimum
```

Host CPU and free RAM are **advisory**. A saturated host MUST NOT block a
build. Instead:

- record `cpu_percent`, `available_ram_mb`, logical CPU count, and the chosen
  job count;
- choose memory-aware compiler concurrency using a 1,024 MB host reserve and
  384 MB per compile job, capped at 10 jobs and one fewer than the logical CPU
  count when the host has more than one logical CPU;
- always keep at least one compile job. If free RAM is below 512 MB, continue
  with one job and report the critical low-memory fallback instead of blocking;
- if both host resource samplers fail, use one conservative compile job and
  keep the job capacity labeled unknown until a RAM sample is available;
- mark host pressure at CPU >=85% or free RAM <2,048 MB; mark it critical at
  CPU >=95% or free RAM <512 MB;
- do not halve the job count merely because host CPU is high; CPU pressure is
  expected during a build;
- lower compiler priority only under critical pressure (host CPU near 100% or
  free RAM below the critical floor);
- emit `admission.pressure` with the measured values;
- show the job count and a pressure tip in the dev-loop dashboard;
- continue the build until it finishes, fails, or is explicitly cancelled.

The target is steady-state headroom (`free >= 4 GB`, host CPU < 40%), but it is
not a gate. The one-job fallback below the 1 GB reserve deliberately favors
forward progress and can still exhaust host memory; the dashboard must keep the
pressure visible. If the check or build cannot start for a hard blocker, it
emits `admission.blocked`
with the top blocker and the exact event that clears it. It does not sleep and
retry.

## Disk cleanup and rollback retention

When game-DLL build preflight finds less than its configured minimum free
space, run the checkout-local disk cleanup and recheck space once. Remove
inactive files under logs, retaining journals belonging to live processes and
recent unclassified logs while MiMITA is running. The script supports a dry run
and an explicit execute flag. Deletion is permanent.

At build preflight, trim .dev/hotswap-rollback oldest-first to at most
2,500,000,000 bytes. Skip locked or linked entries and report any remaining
excess. Never traverse outside the two configured directories. Emit the
cleanup result and the free-space recheck in build timing evidence. If space
remains below the minimum, retain the existing build blocker.

Decision 2026-12-27, user request in ctx-57005aa25fe9.
The user authorized deleting old logs and rollback files to recover build space.

## Check record

```json
{
  "check_id": "check-...",
  "revision": "<sha256>",
  "snapshot_path": ".dev/build-source/<revision>",
  "created_utc": "...",
  "changed_paths": ["..."],
  "affected_tu_count": 42,
  "syntax": { "checked": 7, "passed": 7, "failed": 0 },
  "symbols": { "missing": 0, "duplicate": 0 },
  "estimate": { "p50_seconds": 30, "p90_seconds": 120, "link_seconds": 12 },
  "admission": { "status": "pass", "free_mb": 6200, "host_cpu_percent": 22 },
  "result": "passed"
}
```

A build request MUST name a `check_id` whose `revision` equals the build
snapshot revision and whose `result` is `passed`. The dev-loop rejects any
other build request.

## Commands

```text
dev-loop.py --request check [--kind agent-check] [--why <text>]
dev-loop.py --request check --changed-only
dev-loop.py --check-status <check_id>
dev-loop.py --request agent-build --build-request <id> --check <check_id>
```

## Events

```text
check.requested     check id, revision, changed paths, requester
check.started       check id, revision, ladder stage
check.stage         check id, stage, status, seconds, detail
check.failed        check id, revision, stage, owner path, exact error
check.passed        check id, revision, estimate, admission evidence
check.invalidated   check id, old revision, new revision, reason
admission.blocked   check/build id, blocker, clearing event
```

Every event is appended to the coordination event stream and is durable.

## Failure routing

- A compile error names the source file and line and the owning agent from the
  most recent edit lease.
- A fan-out violation names the header and the dependent count.
- An admission failure names the process or build consuming the resource.
- A stale check names the revision and the files that changed after it.

The failure output is short enough to paste into an issue.

## Invalidation

The check is invalidated when any of these change after it passed:

- a source or header byte in the snapshot;
- the compiler, linker, or flags identity;
- the PCH;
- the code-generated identity inputs.

Invalidation emits `check.invalidated`. A build refuses an invalidated check.

## Honest limit

No static check can prove that a link will succeed. The design therefore has
two layers:

1. The ladder catches essentially every compile error and the common link
   errors cheaply.
2. The build itself becomes fast enough that the residual risk is cheap to
   resolve.

The long-term target is not "predict the build perfectly"; it is "the build is
so cheap that prediction matters less than doing it".

## Acceptance

- A syntax error is reported by `check` without consuming a build slot.
- A header edit reports the exact affected TU count before compiling.
- A build request without a matching passed check is rejected.
- Changing a source file after a check invalidates that check.
- Admission failure names a process and an event, never a sleep.
- A passed check for a one-file leaf change estimates within 25% of the
  measured build time on the same machine.
