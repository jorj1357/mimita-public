// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Dashboard launch recovery and GUI regression check

# Task

- Task ID: work-6b7010900957
- Session ID: work-6b7010900957
- Owner: dashboard-launch-investigation
- Focus: Dev-loop dashboard launch control path
- Summary: Traced a dashboard launch timeout to an unresponsive stale dev-loop daemon, verified watcher recovery and a successful visible launch, and recorded a repeatable GUI launch check.
- Status: Operational recovery verified once; daemon RPC trigger unresolved
- Date, time, timezone: 2026-12-06T18:22:34+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1

# Pre-existing changes

- Exact status output: `git status --short` could not complete because Git could not enter `C:/mimita-v9/.git/modules/external/libjuice` (Permission denied); do not infer a clean worktree or a complete pre-existing-file list.
- Files not created or modified by this session: not reliably enumerable for the same Git submodule permission error.

# Requested behavior

Use the on-screen MiMITA Coordinator Dashboard to launch MiMITA, identify why
the first launch failed, record the exact cause and recovery in accumulated
knowledge, and define a repeatable check to run after GUI tests.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Investigation decision: document the verified recovery and add a GUI launch check
- Problem and observed evidence (run/issue link): Dashboard returned `client not started` while daemon PID 28496 repeatedly failed authenticated status RPCs; see issue `issue-601b415c9ecc` and run `20261206_181335_01`.
- Options considered:
  1. Rebuild MiMITA or modify game code - rejected because artifact validation succeeded and no game-code failure was observed on the first failed request.
  2. Stop processes manually to force recovery - rejected because the watcher reported an active run/build and preserved it; no process was manually killed.
  3. Record the daemon-control failure, let the existing watcher recover the daemon, and document a same-button live GUI check - chosen because the identical dashboard action then completed successfully without changing game source or build settings.
- Why this option: It matches the evidence and preserves the shared dev-loop and process-ownership rules. The underlying trigger remains open rather than being guessed.
- Falsifiable check (event or metric that proves it worked): the dashboard launch attempt must reach a fresh `dev-loop.launch.stage` `complete/succeeded`, show the live matching server/client pair, record `network.client.snapshot.applied`, and render the game window; the observed post-recovery launch completed in 16,057.8 ms.
- Rollback: Revert the spec acceptance addition and regression index/detail documentation. Keep the generated issue and changelog append-only; correct their interpretation in a follow-up entry if later evidence changes the diagnosis.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/launch-feedback.md`; `docs/specs/dev-loop/dashboard.md`; `docs/workflows/runtime-scenario-validation.md`.
- Exact requirements: a launch succeeds only after artifact identity, server/client readiness, connection, map, mode, first frame, and required runtime events are verified; a live process alone is not success.
- Why the change follows the specification: the repeat check requires a new terminal launch stage, a current matching pair, journal evidence, and visible rendered gameplay; it rejects stale reports and process rows.
- Conflicts or decisions: none. The RPC failure is kept distinct from executable startup failure; the low-level daemon cause remains unresolved.

# Exact implementation changes

## File: `docs/specs/dev-loop/launch-feedback.md`

- Lines/functions/headings: `GUI launch regression check`; `Decision log`.
- Old content or behavior: successful launch criteria existed, but no single post-GUI-test dashboard launch check was required.
- New content or behavior: every GUI test that exercises MiMITA is followed by the linked fresh launch check; RPC timeouts cannot be treated as game startup failures.
- Reason: preserve the user's requested repeatable proof in the governing launch contract.
- Why unrelated behavior is preserved: this adds an acceptance workflow only; it changes no runtime or build behavior.

## File: `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`

- Lines/functions/headings: incident, cause/recovery, successful run evidence, repeat GUI check, remaining gap.
- Old content or behavior: the launch timeout and recovery evidence were not captured in this incident record.
- New content or behavior: records exact daemon health messages, source-hash mismatch, verified recovery, run/build/journal IDs, and repeatable pass/fail steps.
- Reason: leave cold agents a useful failure signature and test.
- Why unrelated behavior is preserved: the note separates confirmed observations from the unproven trigger and unrelated DLL coherence failure.

## File: `docs/regressions/dev-loop/README.md`

- Lines/functions/headings: Entry 33.
- Old content or behavior: the new dashboard RPC incident was absent from the index.
- New content or behavior: links to the incident detail file and states its unresolved status.
- Reason: make the accumulated knowledge discoverable.
- Why unrelated behavior is preserved: prior entries were not changed.

## File: `docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md`

- Lines/functions/headings: new complete issue with the exact user quote, observed evidence, acceptance, risk, and proof expectation.
- Old content or behavior: no issue tracked this launch-control failure.
- New content or behavior: records the report and leaves the underlying daemon RPC trigger open.
- Reason: preserve the user report and track the unresolved recovery failure.
- Why unrelated behavior is preserved: the issue remains unassigned and no shared authority was changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/dev-loop/launch-feedback.md` | acceptance text | dashboard regression check + decision log | make the post-GUI check durable | `git checkout -- docs/specs/dev-loop/launch-feedback.md` |
| `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md` | absent | new incident/test record | preserve cause, recovery, and proof | `Remove-Item -LiteralPath 'docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md'` |
| `docs/regressions/dev-loop/README.md` | 32 entries | Entry 33 | index the incident | `git checkout -- docs/regressions/dev-loop/README.md` |
| `docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md` | absent | complete issue | append-only issue intake | do not delete; supersede through issue discussion |
| `docs/changelog/2026-12-06/20261206_182235-dashboard-launch-recovery-and-gui-regression-check.md` | absent | this record | session history | do not delete; append a correction if needed |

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

- Owner/category: dev-loop launch coordinator and watcher; dashboard launch diagnostics.
- Input: dashboard request, daemon authenticated status response, run/build identity, watcher health.
- Decision: report a successful launch only after the complete launch stage; distinguish daemon RPC failure from client launch failure.
- Output: dashboard launch result, watcher recovery status, stage timeline, run manifest, and per-process journals.
- Failure or rejection reason: authenticated status request failure; watcher recovery was blocked while it preserved an active run/build.
- Rate limiting: existing watcher status cadence; no diagnostic code was changed.

# Validation

- Focused skill paths and results: `docs/skills/documentation-checker-v1.md` reviewed; links and scope checked. `docs/workflows/runtime-scenario-validation.md` followed for the real-executable launch.
- Tests and exact commands: clicked **Launch latest stable MiMITA.exe** in the visible Coordinator Dashboard; `python devscripts/dev-loop.py --last-launch-report` returned `result=succeeded`; inspected the dashboard run panel, run manifest, launch timeline, and client journal. A later CUA window inventory no longer listed a MiMITA window; `evidence-watch list/show` returned no process and PowerShell CIM/tasklist access was denied. The exact startup and visible render passed once, but sustained process liveness is not verified.
- Build status: no build requested or started for this documentation-only investigation. A separate game-DLL attempt failed source-coherence validation when `src/physics/physical-entity.cpp` changed during that build; it is unrelated to the launch failure.
- Runtime or hot-reload evidence: run `20261206_181335_01`; build ID `2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4`; dashboard stage `complete/succeeded`; client event `network.client.snapshot.applied`; visible `rl_arena` Rocket League Free Play scene.
- Output files: regression detail and `docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md`.

# Measured evidence

- Before values: dashboard showed `ack 2042 ms`, `client not started`, readiness `2.04s`; watcher logged 45 failed authenticated status requests for PID `28496` while recovery was blocked to preserve an active run/build.
- After values: daemon PID `22996`; dashboard request accepted in `68.9 ms`; launch completed successfully in `16,057.8 ms`; server/client build identities matched.
- Timestamps: failure window 2026-12-06T18:10:53Z–18:12:14Z; successful request 2026-12-06T18:13:35.719Z; completion 2026-12-06T18:13:51Z.
- Tick/frame/network measurements: the client applied an authoritative snapshot after connection. No FPS, long-duration stability, or gameplay-quality claim was measured.

# Regression review

- Regression entry appended: yes.
- Why this is or is not a confirmed regression: the reported dashboard launch failure and one operational recovery were observed directly. The daemon's internal RPC failure trigger is unknown, so the incident remains open and the successful recovery is not presented as a durable code fix.
- Related regression paths: `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`; `docs/regressions/dev-loop/visible-game-window-REG-2026-11-08.md`; `docs/regressions/dev-loop/dev-loop-status-REG-2026-10-21.md`.

# Human acceptance

- Visual review: observed the game window in the foreground, rendering the selected `rl_arena` scene and driver-seat prompt.
- Gameplay review: not assessed beyond connection, snapshot application, and rendered scene.
- Multiplayer review: local matching server/client identities were recorded; no remote peer was tested.
- Still unverified: low-level daemon RPC failure cause and durable recovery across repeated GUI checks. A later current window inventory had no MiMITA window while `.dev/state.json` retained the old run PIDs, so the present live state is unknown and must not be called running.

# Agent handoff context

- Owner: dashboard-launch-investigation
- Focus: Dev-loop dashboard launch control path
- Files to check: `docs/specs/dev-loop/launch-feedback.md`; `docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md`; `devscripts/dev-loop-watch.py`; daemon status/RPC owner.
- What another agent should not redo: the on-screen launch reproduction and successful recovery run `20261206_181335_01`.
- Next exact step: reproduce any fresh authenticated status failure, inspect the daemon RPC failure at its owner, and make a reviewed fix that preserves active same-checkout game runs; repeat the documented GUI check.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1 / 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Git status: captured below
- Diff stat: captured below
- Build identity: `2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4` (EXE artifact `2026-12-06T14:16:35.666221Z`; game DLL generation `1067`).
- Generation: source `28`; game DLL `1067`.
- Artifact: `.dev/builds/2026-12-06T14-16-35.666221Z/mimita.exe`.
- Journal path: `logs/2026-12-06/20261206_181335_01/client-01/events.jsonl` and `logs/2026-12-06/20261206_181335_01/server-01/events.jsonl`.
- Session ID: work-6b7010900957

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
`git status` failed: fatal chdir to `C:/mimita-v9/.git/modules/external/libjuice`: Permission denied; no clean-worktree claim is made.
```

## Captured diff stat

```text
Tracked diff summary unavailable because the Git status scan aborted in `external/libjuice`.
```

## Captured changed paths

```text
This session changed the launch-feedback spec, the dev-loop regression index/detail, the generated issue record, and this changelog. Exact full status is unavailable because of the submodule permission error.
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T14:16:35.666221Z",
    "latest_successful_build_id": "2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4",
    "latest_successful_source_generation": 28
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "4b5974f947f55c00e7771136bc1ef03f9d9d38e64e80d414bd41f3b6add6a11a",
    "dll": "build\\game\\generation-1067\\game-g1067.dll",
    "generation": 1067,
    "revision": "787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1067\\game-g1067.dll",
    "generation": 1067,
    "published_utc": "2026-12-06T17:48:42.312Z",
    "revision": "787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50",
    "status": "ready"
  },
  "progress": {
    "compiled": 5,
    "elapsed_s": 43.038,
    "phase": "build_complete",
    "result": "success",
    "skipped": 82,
    "updated_utc": "2026-12-06T14:16:33.960Z"
  }
}
```
