// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Remote sounds and Lua NPC weapon rotation issue intake

# Task

- Task ID: work-179f1b52662a
- Session ID: work-179f1b52662a
- Owner: sound-and-npc-issue-intake
- Focus: issue-intake
- Summary: Updated the existing remote sound issue for JSON-controlled shotgun sound variation, appended NPC weapon-rotation concerns to the Lua NPC behavior issue, and linked the dedicated random-weapon TDM slice.
- Status: Issues updated; implementation and runtime proof remain open
- Date, time, timezone: 2026-12-14T15:23:45+00:00
- Branch: codex/creative-studio
- Base commit: ae2ed3e15d20cb6e64c750df87e0dfb8847ea341
- Final commit: ae2ed3e15d20cb6e64c750df87e0dfb8847ea341

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record

- Problem and observed evidence: Existing issue-5497c63600c2 already tracks remote actors repeating the same shotgun audio and identifies that its configuration currently exposes one sound. Existing issue-b3d7a9a0efb8 tracks Lua-authored NPC behavior; issue-2b0780a4d20c is the dedicated randomized-weapon TDM slice.
- Options considered:
  1. Create new issues for both topics - rejected because matching open issues already hold the source evidence and acceptance plans.
  2. Append the sound requirement and route weapon rotation to the Lua behavior issue, cross-linking the TDM slice - chosen.
- Why this option: It preserves one canonical thread per behavior and keeps the general NPC policy concern attached to Lua NPC behavior while retaining the mode-specific task.
- Falsifiable check: The sound issue records editable JSON sound variation for remote actors; the Lua issue records weapon-choice variety and runtime measurement; the TDM issue links the repeated-shotgun observation. Confirmed by issue quotes and discussion entries for all three IDs.
- Rollback: No code/config behavior changed. If issue routing is later judged incorrect, append a correction to the relevant issue discussions without deleting the immutable user report.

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
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/playervisuals.json` |  |  |  | git checkout -- config/playervisuals.json |
| `config/video-settings.json` |  |  |  | git checkout -- config/video-settings.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md` |  |  |  | git checkout -- docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md |
| `docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md` |  |  |  | git checkout -- docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md |
| `docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md` |  |  |  | git checkout -- docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md` |  |  |  | git checkout -- docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md` |  |  |  | git checkout -- docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md |
| `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md` |  |  |  | git checkout -- docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` |  |  |  | git checkout -- docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md |
| `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md` |  |  |  | git checkout -- docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md |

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

- Owner: sound-and-npc-issue-intake
- Focus: issue-intake
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / ae2ed3e15d20cb6e64c750df87e0dfb8847ea341 / ae2ed3e15d20cb6e64c750df87e0dfb8847ea341
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-14T02:38:11.339880Z", "latest_successful_build_id": "2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7", "latest_successful_source_generation": 0}, "game_current": {"build_mode": "debug", "code_hash": "824953ed7253fb6e6b2d8974c6521c7b5680a78deb488cb5811ac6a04a2cb658", "dll": "build\\game\\generation-1234\\game-g1234.dll", "generation": 1234, "revision": "869986bf088deaad6687fddc3680e8347c3ceb0e35a3be7d720732e09a2e128f", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1234\\game-g1234.dll", "generation": 1234, "published_utc": "2026-12-14T02:34:41.210Z", "revision": "869986bf088deaad6687fddc3680e8347c3ceb0e35a3be7d720732e09a2e128f", "status": "ready"}, "progress": {"compiled": 1, "elapsed_s": 20.858, "phase": "build_complete", "result": "success", "skipped": 86, "updated_utc": "2026-12-14T02:38:08.980Z"}}
- Generation: 1234
- Artifact: build\game\generation-1234\game-g1234.dll
- Journal path: C:\mimita-v9\logs\2026-12-14\20261214_023816\client-01\events.jsonl
- Session ID: work-179f1b52662a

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
M config/accounts/default.json
 M config/analytics.json
 M config/audio/music-settings.json
 M config/playervisuals.json
 M config/video-settings.json
 m devscripts/blender-ai
 M docs/issues/README.md
 M docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
 M docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md
 M docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md
 M docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
 M docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md
```

## Captured diff stat

```text
config/accounts/default.json                       |   6 +-
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/playervisuals.json                          |   6 +-
 config/video-settings.json                         |   2 +-
 devscripts/blender-ai                              |   0
 docs/issues/README.md                              |  18 +--
 ...lobal-crouch-tick-advance-issue-2d4032ac8044.md |  12 ++
 ...e-same-shotgun-sound-with-issue-5497c63600c2.md |  44 +++++++
 ...ilds-auto-prune-fails-on--issue-1198a47be544.md |  14 ++
 ...e-dll-build-at-game-build-issue-a795acab839e.md | 101 +++++++++++++++
 ...e-dll-build-at-game-build-issue-f5bc06a07c0e.md | 143 +++++++++++++++++++++
 ...ith-per-npc-random-weapon-issue-2b0780a4d20c.md |   6 +
 ...authored-npc-combat-behav-issue-b3d7a9a0efb8.md |  38 ++++++
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |  19 +++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md |  30 +++++
 ...r-journal-consumes-1-48-g-issue-c182417b64c2.md |  32 +++++
 17 files changed, 458 insertions(+), 19 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/playervisuals.json
M	config/video-settings.json
M	devscripts/blender-ai
M	docs/issues/README.md
M	docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
M	docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md
M	docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md
M	docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
M	docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-14T02:38:11.339880Z",
    "latest_successful_build_id": "2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7",
    "latest_successful_source_generation": 0
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "824953ed7253fb6e6b2d8974c6521c7b5680a78deb488cb5811ac6a04a2cb658",
    "dll": "build\\game\\generation-1234\\game-g1234.dll",
    "generation": 1234,
    "revision": "869986bf088deaad6687fddc3680e8347c3ceb0e35a3be7d720732e09a2e128f",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1234\\game-g1234.dll",
    "generation": 1234,
    "published_utc": "2026-12-14T02:34:41.210Z",
    "revision": "869986bf088deaad6687fddc3680e8347c3ceb0e35a3be7d720732e09a2e128f",
    "status": "ready"
  },
  "progress": {
    "compiled": 1,
    "elapsed_s": 20.858,
    "phase": "build_complete",
    "result": "success",
    "skipped": 86,
    "updated_utc": "2026-12-14T02:38:08.980Z"
  }
}
```
