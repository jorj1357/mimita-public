// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Dashboard font and stable launch staging fixes

# Task

- Task ID: session-20261212-235237
- Session ID: session-20261212-235237
- Owner: codex-dashboard-launch-font
- Focus: dashboard font; stable launch staging
- Summary: Select MingLiU when Tk exposes it, and fall back to a hash-verified EXE copy when Windows denies hard-link staging. Failed staging now closes the launch report with a stable failure code.
- Status: in-progress
- Date, time, timezone: 2026-12-12T23:52:39+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: 0a323033c75859ac50b73a7f9282f7a4371ac076

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

- User asked to restore MingLiU and use the attached screenshot to fix the launch failure.
- Screenshot evidence: stable launch staging failed on `os.link` with Windows `WinError 5: Access is denied`; the client never started.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Restore MingLiU when Tk already exposes the font
- Problem and observed evidence (run/issue link): the private font registration returned false even though Tk listed `MingLiU`, causing an incorrect fallback to Courier New. Related issue: `issue-6772ff949164`.
- Options considered:
  1. Require successful private registration - rejected because registration can fail even when Tk already exposes the font.
  2. Query Tk's available families and select `MingLiU` when present - chosen.
- Why this option: selects the requested font based on what the dashboard can actually use.
- Falsifiable check (event or metric that proves it worked): a fresh `dashboard.session.started` event records `font_family="MingLiU"` and the dashboard renders with that family.
- Rollback: revert the Tk family-selection change in `devscripts/dev_loop/gui.py` and its matching spec/event fields.

## Change: Recover stable launch staging after hard-link denial
- Problem and observed evidence (run/issue link): screenshot/run `20261212_232405_01` shows `os.link` failed with `WinError 5` while staging the published EXE; no client spawned. Related issue: `issue-a5ca672b6628`.
- Options considered:
  1. Stop on hard-link denial - rejected because copying the same file remains available and verifiable.
  2. Copy on Windows access-denied, then verify exact bytes and identity - chosen.
- Why this option: preserves the stable staged executable guarantee while handling filesystem policy that forbids hard links.
- Falsifiable check (event or metric that proves it worked): a future affected launch records `staging_strategy="verified_copy_fallback"`, a verified SHA-256 and byte count, then starts the intended executable; an unrecoverable stage failure must end its report with `stable_launch_path_failed`.
- Rollback: revert the fallback staging logic and terminal failure reporting in `devscripts/dev-loop.py` and `devscripts/dev_loop/launch_report.py`, plus the associated spec entries.

# Specification alignment

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `path/to/file`

- Lines/functions/headings:
- Old content or behavior:
- New content or behavior:
- Reason:
- Why unrelated behavior is preserved:

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `brain.db-shm` |  |  |  | git restore --source=HEAD -- brain.db-shm |
| `brain.db-wal` |  |  |  | git restore --source=HEAD -- brain.db-wal |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/gamemodes/tdm.json` |  |  |  | git checkout -- config/gamemodes/tdm.json |
| `config/hitfx.json` |  |  |  | git checkout -- config/hitfx.json |
| `config/impact_decals.json` |  |  |  | git checkout -- config/impact_decals.json |
| `config/movement/movement-source.json` |  |  |  | git checkout -- config/movement/movement-source.json |
| `config/networkingconfig.json` |  |  |  | git checkout -- config/networkingconfig.json |
| `config/playervisuals.json` |  |  |  | git checkout -- config/playervisuals.json |
| `config/serverdisagree.json` |  |  |  | git checkout -- config/serverdisagree.json |
| `config/video-settings.json` |  |  |  | git checkout -- config/video-settings.json |
| `config/weapon-tracers.json` |  |  |  | git checkout -- config/weapon-tracers.json |
| `config/weapons/revolver/config.json` |  |  |  | git checkout -- config/weapons/revolver/config.json |
| `config/weapons/shotgun/config.json` |  |  |  | git checkout -- config/weapons/shotgun/config.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/dev_loop/gui.py` |  |  |  | git checkout -- devscripts/dev_loop/gui.py |
| `devscripts/dev_loop/launch_report.py` |  |  |  | git checkout -- devscripts/dev_loop/launch_report.py |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md` |  |  |  | git checkout -- docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md` |  |  |  | git checkout -- docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/dev-loop/launch-feedback.md` |  |  |  | git checkout -- docs/specs/dev-loop/launch-feedback.md |
| `.tmp.drivedownload/` |  |  |  | Remove-Item -LiteralPath '.tmp.drivedownload/' |
| `docs/changelog/2026-12-12-github-issues-agent-brain-sync-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12-github-issues-agent-brain-sync-intake.md' |
| `docs/changelog/2026-12-12-scenario-runner-capability-audit.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12-scenario-runner-capability-audit.md' |
| `docs/changelog/2026-12-12-survive-the-disasters-capability-investigation.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12-survive-the-disasters-capability-investigation.md' |
| `docs/changelog/2026-12-12/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12/' |
| `docs/investigations/` |  |  |  | Remove-Item -LiteralPath 'docs/investigations/' |
| `docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md' |
| `docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md' |
| `docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md' |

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
- Build status:
- Runtime or hot-reload evidence:
- Output files:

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

- Owner: codex-dashboard-launch-font
- Focus: dashboard font; stable launch staging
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
- Journal path: C:\mimita-v9\logs\2026-12-12\20261212_233518\dev-loop\events.jsonl
- Session ID: session-20261212-235237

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
 M devscripts/dev_loop/launch_report.py
 M docs/architecture/naming/canonical-names.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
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
 devscripts/dev-loop.py                             |  62 ++++++-
 devscripts/dev_loop/gui.py                         | 198 ++++++++++++++++++++-
 devscripts/dev_loop/launch_report.py               |   3 +
 docs/architecture/naming/canonical-names.md        |  14 ++
 docs/issues/README.md                              |  15 +-
 ...-scrollbars-stable-increa-issue-6772ff949164.md |   6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  24 +++
 ...itives-runtime-avalanche--issue-18d36b1868bd.md |  14 ++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  12 ++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md | 160 +++++++++++++++++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |   6 +
 docs/specs/dev-loop/dashboard.md                   |  96 ++++++++++
 docs/specs/dev-loop/launch-feedback.md             |  73 ++++++++
 29 files changed, 774 insertions(+), 72 deletions(-)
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
M	devscripts/dev_loop/launch_report.py
M	docs/architecture/naming/canonical-names.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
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
