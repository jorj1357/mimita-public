// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Dashboard session control event journal

# Task

- Task ID: work-2b39a0ab0e0e
- Session ID: work-2b39a0ab0e0e
- Owner: dashboard-event-trace
- Focus: issue-a5ca672b6628; ctx-df5089b36ef5
- Summary: Added per-session durable JSONL for dashboard controls, terminal streaming, and daemon correlation; opened the dashboard in a terminal. The desktop bridge timed out before a launch click, so no GUI launch behavior is claimed.
- Status: Event journal implementation complete; UI click blocked by desktop bridge timeout; issue remains open
- Date, time, timezone: 2026-12-12T22:53:20+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: 0a323033c75859ac50b73a7f9282f7a4371ac076

# Pre-existing changes

- This checkout already contained many unrelated user and agent changes before this activation, including the listed config, database, and source edits. They were preserved and not attributed to this work.
- This activation changed only the dashboard control journal implementation, its routed specs/name registry, and the existing launch issue discussion. No build inputs or gameplay source files were edited.

# Requested behavior

“what do we do? how to get it so like u press buttons and it logs to like its own events.jsonkl like we need debug logs i think for it
like open in temrinal? and then it lists events like

can u do that, run gui in a terminal then it has liek events like 
or cehck events.jsonl to see where whats gogin on
where exactlt the failure is

and once we figure it out we need to preserve smoehow”

User context: `ctx-df5089b36ef5`; existing issue: `issue-a5ca672b6628`; issue list: `docs/issues/README.md`.

# Decision record (required for every source or config change)

## Change: Persist dashboard control lifecycles per session and stream them to the attached terminal
- Problem and observed evidence (run/issue link): The GUI previously had no saved button lifecycle trail. The current session began at `2026-12-12T22:30:30.251Z`; its journal currently contains only `dashboard.session.started`, because no UI action was sent. The daemon was restarting during startup; see issue `issue-a5ca672b6628` and context `ctx-df5089b36ef5`.
- Options considered:
  1. Write button records only to the active game run journal - rejected because failures before daemon admission may have no game run or journal.
  2. Add a session-scoped append-only JSONL journal and print each event to the attached console, with action IDs passed through to the daemon - chosen.
- Why this option: It preserves the click and RPC outcome even when launch never creates a run, while correlating admitted requests to the canonical daemon and launch journals.
- Falsifiable check (event or metric that proves it worked): In a later interactive run, one click must produce ordered `dashboard.control.requested`, `.sent`, `.acknowledged`, and either a correlated launch terminal event or an explicit RPC/rejection failure in `.dev/dashboard-sessions/<session-id>/events.jsonl`; daemon `dev-loop.control` must carry the same action ID when admitted.
- Rollback: Revert only this session-journal change in `gui.py`, daemon action-ID propagation in `dev-loop.py`, and the linked spec/name rows. Preserve existing journals and issue history.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`; `docs/specs/dev-loop/launch-feedback.md`; `docs/specs/debug-logging/canonical-jsonl.md`.
- Exact requirements: `R-DASHBOARD-CONTROL-EVIDENCE-01` records a unique action ID before queueing, reports control transitions to terminal and session JSONL, separates lossless control events from bounded diagnostics, and carries action identity into daemon records.
- Why the change follows the specification: It uses the existing dev-loop control endpoint and canonical launch timeline; it adds no competing game journal or database.
- Conflicts or decisions: The GUI click and game launch are not verified. The desktop-control bridge timed out before interaction.

# Exact implementation changes

## File: `devscripts/dev_loop/gui.py`
- Functions/sections: `_launch_timing_from_journal`; `run`; `log_dashboard_event`; `dashboard_event_writer`; `control_worker`; `apply_control_results`; `refresh`; `close_view`; dashboard event status label.
- Old behavior: Dashboard diagnostics streamed to stdout, while control button presses had no session-scoped persistent event trail.
- New behavior: Each window session creates `.dev/dashboard-sessions/<session-id>/events.jsonl`; session/control records use a lossless queue, terminal output streams JSONL, unique action IDs correlate request, RPC response, and launch outcome, and journal write failures are surfaced.
- Reason: Preserve exact pre-launch failures even when there is no game run journal.
- Unrelated behavior preserved: Game launch implementation and bounded periodic diagnostics are unchanged.

## File: `devscripts/dev-loop.py`
- Function: `DevLoop.record_control_event`.
- Old behavior: Daemon `dev-loop.control` records omitted dashboard action identity.
- New behavior: `dashboard_action_id` is retained in last-control state and the canonical daemon event.
- Reason: Correlate GUI press to daemon receipt.
- Unrelated behavior preserved: Existing control actions and daemon journal path are unchanged.

## Files: dashboard/launch-feedback specs and canonical names
- Added rule `R-DASHBOARD-CONTROL-EVIDENCE-01`, its decision record, failure-layer boundary, and canonical event names.
- Decision references user context `ctx-df5089b36ef5` and issue `issue-a5ca672b6628`.

## Issue: `issue-a5ca672b6628`
- Appended the terminal startup and daemon restart observations. The issue retains earlier reports; the new observation explicitly says no UI click occurred and does not claim a reproduced launch failure.

# Changed files and reverse steps

| File | Change | Reverse |
|---|---|---|
| `devscripts/dev_loop/gui.py` | Per-session dashboard control journal and terminal event stream | Revert this task's diff only; retain `.dev/dashboard-sessions/` records |
| `devscripts/dev-loop.py` | Carry dashboard action ID into daemon control event | Revert this task's diff only |
| `docs/specs/dev-loop/dashboard.md` | Add control evidence rule and decision | Revert this task's section only |
| `docs/specs/dev-loop/launch-feedback.md` | Define pre-launch control failure boundary | Revert this task's section only |
| `docs/architecture/naming/canonical-names.md` | Register dashboard control events | Revert this task's rows only |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` | Append evidence to existing issue | Do not erase issue history; append a correction if needed |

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

- Focused routed specs reviewed: `docs/specs/dev-loop/dashboard.md`; `docs/specs/dev-loop/launch-feedback.md`; `docs/specs/debug-logging/canonical-jsonl.md`.
- `python -m py_compile devscripts/dev_loop/gui.py devscripts/dev-loop.py` — passed before the final small sequence-ordering adjustment; rerun after that adjustment.
- Build: none requested or started; the existing batch remains pending.
- Runtime: GUI opened in attached terminal PID 24672 and printed its journal path. Journal currently contains `dashboard.session.started` only. `dev-loop-watch.log` recorded PID 12668 absent, PID 20612 started, then restarted at 22:30:32Z after detecting a source hash change. At 22:52Z the watcher detected another hash transition and restarted PID 14344 as PID 19056; current state remains `starting`, with no run/journal/process. Desktop-control bridge timed out twice before click. No game launch proof.

# Measured evidence

- Before values:
- After values:
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review:
- Gameplay review:
- Multiplayer review:
- Still unverified:

# Agent handoff context

- Owner: dashboard-event-trace
- Focus: issue-a5ca672b6628; ctx-df5089b36ef5
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 0a323033c75859ac50b73a7f9282f7a4371ac076 / 0a323033c75859ac50b73a7f9282f7a4371ac076
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "0794cf21299dadc40e7d3e494b5bdc30678c1fe7514b741e69d858ae632a5d6e", "dll": "build\\game\\generation-1200\\game-g1200.dll", "generation": 1200, "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1200\\game-g1200.dll", "generation": 1200, "published_utc": "2026-12-11T02:41:16.719Z", "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1200
- Artifact: build\game\generation-1200\game-g1200.dll
- Journal path: C:\mimita-v9\logs\2026-12-12\20261212_174123_01\dev-loop\events.jsonl
- Session ID: work-2b39a0ab0e0e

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
D brain.db-shm
 D brain.db-wal
 M config/analytics.json
 M config/audio/music-settings.json
 M config/gamemodes/tdm.json
 M config/hitfx.json
 M config/impact_decals.json
 M config/movement/movement-source.json
 M config/networkingconfig.json
 M config/playervisuals.json
 M config/serverdisagree.json
 M config/video-settings.json
 M config/weapon-tracers.json
 M config/weapons/revolver/config.json
 M config/weapons/shotgun/config.json
 m devscripts/blender-ai
 M devscripts/dev-loop.py
 M devscripts/dev_loop/gui.py
 M docs/architecture/naming/canonical-names.md
 M docs/issues/README.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/dev-loop/launch-feedback.md
?? .tmp.drivedownload/
?? docs/changelog/2026-12-12-github-issues-agent-brain-sync-intake.md
?? docs/changelog/2026-12-12-scenario-runner-capability-audit.md
?? docs/changelog/2026-12-12-survive-the-disasters-capability-investigation.md
?? docs/changelog/2026-12-12/
?? docs/investigations/
?? docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md
?? docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md
?? docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md
```

## Captured diff stat

```text
brain.db-shm                                       | Bin 32768 -> 0 bytes
 brain.db-wal                                       |   0
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   3 +-
 config/hitfx.json                                  |  32 +++-
 config/impact_decals.json                          |  37 +++-
 config/movement/movement-source.json               |  15 +-
 config/networkingconfig.json                       |   4 +-
 config/playervisuals.json                          |   4 +-
 config/serverdisagree.json                         |   3 +-
 config/video-settings.json                         |   2 +-
 config/weapon-tracers.json                         |  36 +++-
 config/weapons/revolver/config.json                |  10 +-
 config/weapons/shotgun/config.json                 |  11 +-
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |   2 +
 devscripts/dev_loop/gui.py                         | 189 ++++++++++++++++++++-
 docs/architecture/naming/canonical-names.md        |   7 +
 docs/issues/README.md                              |  11 +-
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  18 ++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  12 ++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md |  56 ++++++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |   6 +
 docs/specs/dev-loop/dashboard.md                   |  58 +++++++
 docs/specs/dev-loop/launch-feedback.md             |  23 +++
 26 files changed, 484 insertions(+), 61 deletions(-)
```

## Captured changed paths

```text
D	brain.db-shm
D	brain.db-wal
M	config/analytics.json
M	config/audio/music-settings.json
M	config/gamemodes/tdm.json
M	config/hitfx.json
M	config/impact_decals.json
M	config/movement/movement-source.json
M	config/networkingconfig.json
M	config/playervisuals.json
M	config/serverdisagree.json
M	config/video-settings.json
M	config/weapon-tracers.json
M	config/weapons/revolver/config.json
M	config/weapons/shotgun/config.json
M	devscripts/blender-ai
M	devscripts/dev-loop.py
M	devscripts/dev_loop/gui.py
M	docs/architecture/naming/canonical-names.md
M	docs/issues/README.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/dev-loop/launch-feedback.md
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-10T19:09:50.806543Z",
    "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f",
    "latest_successful_source_generation": 20
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "0794cf21299dadc40e7d3e494b5bdc30678c1fe7514b741e69d858ae632a5d6e",
    "dll": "build\\game\\generation-1200\\game-g1200.dll",
    "generation": 1200,
    "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1200\\game-g1200.dll",
    "generation": 1200,
    "published_utc": "2026-12-11T02:41:16.719Z",
    "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006",
    "status": "ready"
  },
  "progress": {
    "elapsed_s": 265.015,
    "phase": "failed",
    "result": "failed",
    "updated_utc": "2026-12-11T01:22:39.881Z"
  }
}
```
