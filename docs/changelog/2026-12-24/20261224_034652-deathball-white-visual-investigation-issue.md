// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Deathball white visual investigation issue

# Task

- Task ID: session-deathball-white-issue
- Session ID: session-deathball-white-issue
- Owner: deathball-white-render-intake
- Focus: issue-b4af805e9cee
- Summary: Created unowned, ready issue issue-b4af805e9cee for another agent to trace why Deathball visuals are white, implement the correct fix, and prove it in the exact live build.
- Status: issue_created
- Date, time, timezone: 2026-12-24T03:46:51+00:00
- Branch: codex/creative-studio
- Base commit: b53b37526c4640f34a74efaaa99eb24f473a2747
- Final commit: b53b37526c4640f34a74efaaa99eb24f473a2747

# Pre-existing changes

- Shared checkout already had source/config edits from other work. This session did not edit those files.
- Files created by this session: `docs/issues/bug/20261224-investigate-and-fix-white-deathball-visuals-in-t-issue-b4af805e9cee.md` and this changelog. `docs/issues/README.md` was already dirty before this session; the issue tool added this issue to its generated index.

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Create an unowned white-Deathball investigation issue
- Problem and observed evidence (run/issue link): The user reports that all Deathball visuals are white. The latest available run record uses build `2026-12-23T23:23:29.341033Z:bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b`, while dev-loop reports source changed and a pending batch. Run liveness is unverified, so this does not identify the root cause.
- Options considered:
  1. Change renderer code immediately - rejected because immediate source edits would skip the requested investigation, and the reported live build does not match current source.
  2. Create a complete, unowned, ready issue with exact build/runtime checks and implementation acceptance - chosen because the next agent can claim it and trace the live path before editing.
- Why this option: It preserves the user's request for an investigation-first implementation and avoids attributing white visuals to unbuilt source.
- Falsifiable check (event or metric that proves it worked): `issue-b4af805e9cee` is unowned, reports ready, preserves the exact user quote, links `issue-8e70cf883b42`, and specifies pinned runtime plus visual acceptance.
- Rollback: Remove only this newly created issue record and its generated index entry if the user cancels it.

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
| `config/weapons/deathball/config.json` |  |  |  | git checkout -- config/weapons/deathball/config.json |
| `content/videoeditorcmd/README.md` |  |  |  | git checkout -- content/videoeditorcmd/README.md |
| `content/videoeditorcmd/editing/marker_ui.py` |  |  |  | git checkout -- content/videoeditorcmd/editing/marker_ui.py |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/changelog/2026-12-23/20261223_234433-saved-music-picker-in-clipforge.md` |  |  |  | git checkout -- docs/changelog/2026-12-23/20261223_234433-saved-music-picker-in-clipforge.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/capability/20261223-map-editor-boolean-union-and-subtraction-for-cus-issue-20f3784f85bc.md` |  |  |  | git checkout -- docs/issues/capability/20261223-map-editor-boolean-union-and-subtraction-for-cus-issue-20f3784f85bc.md |
| `docs/issues/capability/20261223-saved-background-music-picker-for-clipforge-issue-a1a8d04c7fd5.md` |  |  |  | git checkout -- docs/issues/capability/20261223-saved-background-music-picker-for-clipforge-issue-a1a8d04c7fd5.md |
| `docs/specs/creator-tools/video-editor.md` |  |  |  | git checkout -- docs/specs/creator-tools/video-editor.md |
| `docs/specs/entity-editor/entity-editor.md` |  |  |  | git checkout -- docs/specs/entity-editor/entity-editor.md |
| `docs/specs/weapons/projectile/deathball.md` |  |  |  | git checkout -- docs/specs/weapons/projectile/deathball.md |
| `src/combat/projectile-render.cpp` |  |  |  | git checkout -- src/combat/projectile-render.cpp |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/luau/luau-script-host.h` |  |  |  | git checkout -- src/luau/luau-script-host.h |
| `src/mapeditor/map-editor-projects.cpp` |  |  |  | git checkout -- src/mapeditor/map-editor-projects.cpp |
| `src/mapeditor/map-editor-projects.h` |  |  |  | git checkout -- src/mapeditor/map-editor-projects.h |
| `src/mapeditor/map-editor.cpp` |  |  |  | git checkout -- src/mapeditor/map-editor.cpp |
| `src/network/multiplayer-projectiles.cpp` |  |  |  | git checkout -- src/network/multiplayer-projectiles.cpp |
| `config/world-projects/templates/animation-proof-lab/` |  |  |  | Remove-Item -LiteralPath 'config/world-projects/templates/animation-proof-lab/' |
| `"content/videoeditorcmd/output/Replay 2026-12-23 18-01-11_short_20261223_204641_plan.json"` |  |  |  | Remove-Item -LiteralPath '"content/videoeditorcmd/output/Replay 2026-12-23 18-01-11_short_20261223_204641_plan.json"' |
| `docs/changelog/2026-12-23/20261223_205900-map-editor-script-attachments.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-23/20261223_205900-map-editor-script-attachments.md' |
| `docs/changelog/2026-12-24/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-24/' |
| `docs/issues/bug/20261224-investigate-and-fix-white-deathball-visuals-in-t-issue-b4af805e9cee.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261224-investigate-and-fix-white-deathball-visuals-in-t-issue-b4af805e9cee.md' |
| `docs/issues/bug/20261224-open-and-edit-map-editor-script-attachments-from-issue-e3ffc99a9dd8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261224-open-and-edit-map-editor-script-attachments-from-issue-e3ffc99a9dd8.md' |
| `docs/issues/capability/20261224-create-a-staged-in-game-animation-proof-lab-proj-issue-9f9ee451928f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261224-create-a-staged-in-game-animation-proof-lab-proj-issue-9f9ee451928f.md' |
| `docs/issues/capability/20261224-render-deathball-projectiles-as-translucent-team-issue-8e70cf883b42.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261224-render-deathball-projectiles-as-translucent-team-issue-8e70cf883b42.md' |
| `docs/specs/animations/animation-proof-project.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/animations/animation-proof-project.md' |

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

- Owner: deathball-white-render-intake
- Focus: issue-b4af805e9cee
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / b53b37526c4640f34a74efaaa99eb24f473a2747 / b53b37526c4640f34a74efaaa99eb24f473a2747
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-23T23:23:29.341033Z", "latest_successful_build_id": "2026-12-23T23:23:29.341033Z:bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b", "latest_successful_source_generation": 9}, "game_current": {"build_mode": "debug", "code_hash": "3b4d28e417659b0f6eb0876c832c87c85ff014fc0c9a65da551e7a305db9ca0c", "dll": "build\\game\\generation-1548\\game-g1548.dll", "generation": 1548, "revision": "c275d17df7c53194226375c5a013336778aad002043ff8336b090beff7f6a96d", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1548\\game-g1548.dll", "generation": 1548, "published_utc": "2026-12-24T00:08:28.814Z", "revision": "c275d17df7c53194226375c5a013336778aad002043ff8336b090beff7f6a96d", "status": "ready"}, "progress": {"compiled": 13, "elapsed_s": 157.532, "phase": "build_complete", "result": "success", "skipped": 74, "updated_utc": "2026-12-23T23:23:23.529Z"}}
- Generation: 1548
- Artifact: build\game\generation-1548\game-g1548.dll
- Journal path: C:\mimita-v9\logs\2026-12-24\20261224_013036\server-gui-196867127\events.jsonl
- Session ID: session-deathball-white-issue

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
M config/weapons/deathball/config.json
 M content/videoeditorcmd/README.md
 M content/videoeditorcmd/editing/marker_ui.py
 m devscripts/blender-ai
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-23/20261223_234433-saved-music-picker-in-clipforge.md
 M docs/issues/README.md
 M docs/issues/capability/20261223-map-editor-boolean-union-and-subtraction-for-cus-issue-20f3784f85bc.md
 M docs/issues/capability/20261223-saved-background-music-picker-for-clipforge-issue-a1a8d04c7fd5.md
 M docs/specs/creator-tools/video-editor.md
 M docs/specs/entity-editor/entity-editor.md
 M docs/specs/weapons/projectile/deathball.md
 M src/combat/projectile-render.cpp
 M src/luau/luau-script-host.cpp
 M src/luau/luau-script-host.h
 M src/mapeditor/map-editor-projects.cpp
 M src/mapeditor/map-editor-projects.h
 M src/mapeditor/map-editor.cpp
 M src/network/multiplayer-projectiles.cpp
?? config/world-projects/templates/animation-proof-lab/
?? "content/videoeditorcmd/output/Replay 2026-12-23 18-01-11_short_20261223_204641_plan.json"
?? docs/changelog/2026-12-23/20261223_205900-map-editor-script-attachments.md
?? docs/changelog/2026-12-24/
?? docs/issues/bug/20261224-investigate-and-fix-white-deathball-visuals-in-t-issue-b4af805e9cee.md
?? docs/issues/bug/20261224-open-and-edit-map-editor-script-attachments-from-issue-e3ffc99a9dd8.md
?? docs/issues/capability/20261224-create-a-staged-in-game-animation-proof-lab-proj-issue-9f9ee451928f.md
?? docs/issues/capability/20261224-render-deathball-projectiles-as-translucent-team-issue-8e70cf883b42.md
?? docs/specs/animations/animation-proof-project.md
```

## Captured diff stat

```text
config/weapons/deathball/config.json               | 10 ++-
 content/videoeditorcmd/README.md                   |  3 +
 content/videoeditorcmd/editing/marker_ui.py        | 15 ++++
 devscripts/blender-ai                              |  0
 docs/architecture/naming/canonical-names.md        |  1 +
 ...61223_234433-saved-music-picker-in-clipforge.md | 10 +++
 docs/issues/README.md                              |  4 +
 ...n-and-subtraction-for-cus-issue-20f3784f85bc.md | 10 +++
 ...usic-picker-for-clipforge-issue-a1a8d04c7fd5.md | 18 +++++
 docs/specs/creator-tools/video-editor.md           | 12 ++-
 docs/specs/entity-editor/entity-editor.md          | 30 ++++++++
 docs/specs/weapons/projectile/deathball.md         | 63 ++++++++++++++--
 src/combat/projectile-render.cpp                   | 88 +++++++++++++++++++++-
 src/luau/luau-script-host.cpp                      |  9 ++-
 src/luau/luau-script-host.h                        |  1 +
 src/mapeditor/map-editor-projects.cpp              | 78 +++++++++++++++++++
 src/mapeditor/map-editor-projects.h                |  4 +
 src/mapeditor/map-editor.cpp                       | 34 +++++++++
 src/network/multiplayer-projectiles.cpp            | 41 ++++++++++
 19 files changed, 414 insertions(+), 17 deletions(-)
```

## Captured changed paths

```text
M	config/weapons/deathball/config.json
M	content/videoeditorcmd/README.md
M	content/videoeditorcmd/editing/marker_ui.py
M	devscripts/blender-ai
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-23/20261223_234433-saved-music-picker-in-clipforge.md
M	docs/issues/README.md
M	docs/issues/capability/20261223-map-editor-boolean-union-and-subtraction-for-cus-issue-20f3784f85bc.md
M	docs/issues/capability/20261223-saved-background-music-picker-for-clipforge-issue-a1a8d04c7fd5.md
M	docs/specs/creator-tools/video-editor.md
M	docs/specs/entity-editor/entity-editor.md
M	docs/specs/weapons/projectile/deathball.md
M	src/combat/projectile-render.cpp
M	src/luau/luau-script-host.cpp
M	src/luau/luau-script-host.h
M	src/mapeditor/map-editor-projects.cpp
M	src/mapeditor/map-editor-projects.h
M	src/mapeditor/map-editor.cpp
M	src/network/multiplayer-projectiles.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-23T23:23:29.341033Z",
    "latest_successful_build_id": "2026-12-23T23:23:29.341033Z:bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b",
    "latest_successful_source_generation": 9
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "3b4d28e417659b0f6eb0876c832c87c85ff014fc0c9a65da551e7a305db9ca0c",
    "dll": "build\\game\\generation-1548\\game-g1548.dll",
    "generation": 1548,
    "revision": "c275d17df7c53194226375c5a013336778aad002043ff8336b090beff7f6a96d",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1548\\game-g1548.dll",
    "generation": 1548,
    "published_utc": "2026-12-24T00:08:28.814Z",
    "revision": "c275d17df7c53194226375c5a013336778aad002043ff8336b090beff7f6a96d",
    "status": "ready"
  },
  "progress": {
    "compiled": 13,
    "elapsed_s": 157.532,
    "phase": "build_complete",
    "result": "success",
    "skipped": 74,
    "updated_utc": "2026-12-23T23:23:23.529Z"
  }
}
```
