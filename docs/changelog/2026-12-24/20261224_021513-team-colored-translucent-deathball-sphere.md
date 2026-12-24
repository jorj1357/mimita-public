// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Team-colored translucent Deathball sphere

# Task

- Task ID: session-97688f4dc96a
- Session ID: session-97688f4dc96a
- Owner: deathball-team-visuals
- Focus: issue-8e70cf883b42
- Summary: Implemented owner/team-resolved blue and red Deathball sphere presentation with texture and 0.5 opacity. The shared Mode 3 batch is pending; build and visual proof remain open.
- Status: in_progress
- Date, time, timezone: 2026-12-24T02:15:12+00:00
- Branch: codex/creative-studio
- Base commit: b53b37526c4640f34a74efaaa99eb24f473a2747
- Final commit: b53b37526c4640f34a74efaaa99eb24f473a2747

# Pre-existing changes

- The checkout already contained unrelated ClipForge, map editor, animation proof, and Boolean editor changes when this task began. Those files remain untouched by this task.
- `docs/issues/README.md` was already modified before this issue was added. The new Deathball issue file is scoped to this task.

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Render Deathball as a textured team-colored sphere
- Problem and observed evidence (run/issue link): `issue-8e70cf883b42`; the existing sphere path drew a flat `DebugVis::drawFilledSphere` and skipped texture sampling. The config used alpha 1.0 and an age fade. No live Deathball visual run was verified.
- Options considered:
  1. Keep the flat debug sphere and only change its color - rejected because color-only rendering cannot display the requested texture or double-sided surface.
  2. Use the `mimita-deathball-v.glb` model - rejected because the existing model path is the launcher visual and does not provide a sphere surface.
  3. Build a cached UV sphere mesh and render the existing texture with owner/team tint and alpha - chosen because it reuses the current shader, texture store, projectile owner ID, and match roster.
- Why this option: It changes only the Deathball presentation path and preserves projectile physics and packet behavior.
- Falsifiable check (event or metric that proves it worked): `deathball.presentation.resolve` carries friendly/hostile relation, RGB, texture path, and opacity 0.5 for exact pinned projectile IDs; framebuffer review confirms both sphere sides and both colors.
- Rollback: Revert only this task's Deathball presentation hunks. Preserve unrelated changes in the shared checkout.

# Specification alignment

- Current specification paths: `docs/specs/weapons/projectile/deathball.md`, rule `R-DEATHBALL-PRESENTATION-TEAM-01`.
- Exact requirements: textured double-sided sphere, blue same-team tint, red hostile tint, fixed 0.5 opacity, local and remote presentation.
- Why the change follows the specification: config owns team colors and alpha; network presentation resolves the owner's team; the projectile renderer draws a UV sphere and applies texture/tint/opacity.
- Conflicts or decisions: NPC projectile packets carry `ownerPlayerId=0` and do not expose `ownerNpcId` to clients. NPC-fired Deathballs therefore use the unresolved-owner fallback and may appear red even for a teammate. Fixing NPC ownership needs a separate network identity contract and is not claimed here.

# Exact implementation changes

## File: `src/combat/projectile-render.cpp`

- Lines/functions: `projectileVisualConfigForWeapon`, `getProjectileSphereMesh`, `bindShaderAndMesh`, `renderProjectile`, `clearProjectileMeshes`.
- Old content or behavior: Deathball's sphere flag called a flat debug sphere renderer.
- New content or behavior: cached UV sphere geometry, texture sampling, two-sided rasterization, configured tint and alpha, and shader opacity reset for model draws.
- Reason: provide a genuinely textured 3D sphere while reusing the shared projectile shader and texture store.
- Why unrelated behavior is preserved: the sphere path only runs when `cfg.sphere` is enabled; other projectile geometry remains unchanged.

## File: `src/network/multiplayer-projectiles.cpp`

- Lines/functions: `mpRenderNetworkProjectiles`.
- Old content or behavior: Deathball used the common cyan fade and had no owner-relative team tint.
- New content or behavior: resolve owner and local teams, apply configured blue/red tint and alpha, disable glow/outline, and emit one `deathball.presentation.resolve` event per projectile.
- Reason: distinguish teammates from opponents in live network play and make the resolved presentation observable.
- Why unrelated behavior is preserved: only weapon definition ID `deathball` enters this branch.

## File: `config/weapons/deathball/config.json`

- Old content or behavior: opaque fill and cyan-to-dark age fade.
- New content or behavior: fixed alpha 0.5, blue/red tint values, fade disabled.
- Reason: keep requested colors and opacity under JSON configuration.
- Why unrelated behavior is preserved: all values are Deathball custom parameters.

## File: `docs/specs/weapons/projectile/deathball.md`

- Old content or behavior: cyan-to-dark fade requirement.
- New content or behavior: active team-colored textured sphere rule and decision log entry.
- Reason: make the user request durable and define event and visual falsifiers.
- Why unrelated behavior is preserved: simulation, contact, damage, and scale contracts remain intact.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/combat/projectile-render.cpp` | Debug sphere | Cached textured UV sphere | Requested 3D visual | Revert only this task's hunks |
| `src/network/multiplayer-projectiles.cpp` | No team tint | Owner/team tint and presentation event | Blue friend, red enemy | Revert only this task's hunks |
| `config/weapons/deathball/config.json` | Alpha 1.0 and fade | Alpha 0.5, blue/red values, fade off | Requested appearance | Revert only this task's hunks |
| `docs/specs/weapons/projectile/deathball.md` | Cyan fade rule | Team sphere rule and decision | Durable contract | Revert only this task's hunks |
| `docs/issues/capability/20261224-render-deathball-projectiles-as-translucent-team-issue-8e70cf883b42.md` | Absent | User report record | Trace and proof tracking | Remove this new issue file only |
| `docs/issues/README.md` | Pre-existing dirty generated index | Includes new issue | Issue discovery | Restore only this task's index delta if safe |
| `docs/changelog/2026-12-24/20261224_021513-team-colored-translucent-deathball-sphere.md` | Absent | This record | Session evidence | Remove this record only |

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

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md` and `docs/workflows/runtime-scenario-validation.md` read. `python devscripts/spec-lint.py --changed --json` returned 0 errors and 0 pending rules; it also reported the pre-existing `R-MAP-EDITOR-TRANSFORM-01` missing-event warning in `docs/specs/entity-editor/entity-editor.md`.
- Tests and exact commands: no tests run or added. The task is waiting for its shared build and real runtime visual proof.
- Build status: no build was started. Approved integration request `build-request-f57f8aecaff6` was released as `superseded` because the checkout already has a pending Mode 3 batch and integration builds must use a shared train; this environment exposes no train join/ready CLI. `dev-loop --status --json` reported `batch_pending=true`, generation 84, with both `src/combat/projectile-render.cpp` and `src/network/multiplayer-projectiles.cpp` included. Latest successful DLL generation 1548 and EXE are stale for these edits.
- Runtime or hot-reload evidence: none. Live run `20261224_013036` is active on the stale executable in launch mode 45; it is not a Deathball visual proof run.
- Output files: this changelog, issue `issue-8e70cf883b42`, and spec/config/source paths listed below.

# Measured evidence

- Before values:
- After values:
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: the mismatch was directly present in source/config, but no updated runtime was available to confirm a visible regression or the fix.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: source logic only; no updated run.
- Still unverified: compilation, texture load, tint appearance, 0.5 alpha appearance, inside-surface visibility, and correct friendly/enemy visual classification.

# Agent handoff context

- Owner: deathball-team-visuals
- Focus: issue-8e70cf883b42
- Files to check: `src/combat/projectile-render.cpp`, `src/network/multiplayer-projectiles.cpp`, `config/weapons/deathball/config.json`, `docs/specs/weapons/projectile/deathball.md`.
- What another agent should not redo: the UV sphere mesh and owner/team tint/event path are already implemented in source.
- Next exact step: join the existing shared integration train/batch, publish a build, run a pinned team match with same-team and opposing player Deathballs, inspect the emitted event and framebuffer, and separately route NPC owner ID presentation if it is required.

# Automatic evidence

- Branch/base/final: codex/creative-studio / b53b37526c4640f34a74efaaa99eb24f473a2747 / b53b37526c4640f34a74efaaa99eb24f473a2747
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-23T23:23:29.341033Z", "latest_successful_build_id": "2026-12-23T23:23:29.341033Z:bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b", "latest_successful_source_generation": 9}, "game_current": {"build_mode": "debug", "code_hash": "3b4d28e417659b0f6eb0876c832c87c85ff014fc0c9a65da551e7a305db9ca0c", "dll": "build\\game\\generation-1548\\game-g1548.dll", "generation": 1548, "revision": "c275d17df7c53194226375c5a013336778aad002043ff8336b090beff7f6a96d", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1548\\game-g1548.dll", "generation": 1548, "published_utc": "2026-12-24T00:08:28.814Z", "revision": "c275d17df7c53194226375c5a013336778aad002043ff8336b090beff7f6a96d", "status": "ready"}, "progress": {"compiled": 13, "elapsed_s": 157.532, "phase": "build_complete", "result": "success", "skipped": 74, "updated_utc": "2026-12-23T23:23:23.529Z"}}
- Generation: 1548
- Artifact: build\game\generation-1548\game-g1548.dll
- Journal path: C:\mimita-v9\logs\2026-12-24\20261224_013036\client-01\events.jsonl
- Session ID: session-97688f4dc96a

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
 docs/issues/README.md                              |  3 +
 ...n-and-subtraction-for-cus-issue-20f3784f85bc.md | 10 +++
 ...usic-picker-for-clipforge-issue-a1a8d04c7fd5.md | 18 +++++
 docs/specs/creator-tools/video-editor.md           | 12 ++-
 docs/specs/entity-editor/entity-editor.md          | 30 ++++++++
 docs/specs/weapons/projectile/deathball.md         | 64 ++++++++++++++--
 src/combat/projectile-render.cpp                   | 88 +++++++++++++++++++++-
 src/luau/luau-script-host.cpp                      |  9 ++-
 src/luau/luau-script-host.h                        |  1 +
 src/mapeditor/map-editor-projects.cpp              | 78 +++++++++++++++++++
 src/mapeditor/map-editor-projects.h                |  4 +
 src/mapeditor/map-editor.cpp                       | 34 +++++++++
 src/network/multiplayer-projectiles.cpp            | 39 ++++++++++
 19 files changed, 412 insertions(+), 17 deletions(-)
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
