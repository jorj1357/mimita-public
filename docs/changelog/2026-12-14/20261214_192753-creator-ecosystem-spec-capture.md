// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Creator ecosystem spec capture

# Task

- Task ID: session-0e98f630751f
- Session ID: session-0e98f630751f
- Owner: spec-capture-2026-12-14
- Focus: docs/specs/entity-editor/entity-editor.md; docs/specs/world-projects/world-projects.md; docs/specs/live-collaboration/live-collaboration.md; docs/specs/creator-tools/mimita-daw.md; docs/specs/creator-tools/video-editor.md; docs/specs/gui/guiv2.md; docs/specs/distribution/distribution.md
- Summary: Integrated current design requirements into map/entity authoring, project history, live collaboration, DAW, video, Lua GUI, and distribution owner specs. No source changes or runtime proof.
- Status: spec changes complete; implementation unverified
- Date, time, timezone: 2026-12-14T19:27:52+00:00
- Branch: codex/creative-studio
- Base commit: ae2ed3e15d20cb6e64c750df87e0dfb8847ea341
- Final commit: ae2ed3e15d20cb6e64c750df87e0dfb8847ea341

# Pre-existing changes

- Exact status output: full checkout status and diff were captured by
  `devscripts/changelog.py`; the checkout had extensive unrelated source,
  config, Rocket League, NPC, portfolio, issue, and changelog changes before
  this documentation task. This task did not edit source or runtime config.
- Files not created or modified by this session: every path outside the seven
  named specification files, this changelog, and the existing umbrella issue
  discussion. The generated changed-files table reflects the whole dirty
  checkout and is not an attribution list for this task.

# Requested behavior

Capture the user's full creator ecosystem direction in the right current
specifications and existing tracker issues, including world/map/monster
authoring, stable object IDs and reusable tags, live project history and
collaboration, audio/video workflows, Lua-authored UI/gameplay, and installation
and revision distribution. Preserve existing owner boundaries and mark all
implementation/runtime states as unverified.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Record the creator ecosystem design in owner specifications
- Problem and observed evidence (run/issue link): The user's 2026-12-14
  request spans existing editor, project, collaboration, Lua, and distribution
  owners. Existing umbrella issues `issue-495b31431059` and
  `issue-421c5be1669f` already cover related creator/Lua and collaborative
  editing goals.
- Options considered:
  1. Create a new umbrella spec - rejected because current specs and issues
     already own these areas; another top-level authority would duplicate them.
  2. Add dated target requirements to each current owner and append linked
     details to the existing umbrella issue - chosen.
- Why this option: It preserves canonical ownership while making the target
  behavior durable and reviewable without claiming implementation.
- Falsifiable check (event or metric that proves it worked):
  `python devscripts/spec-lint.py --changed` reports zero errors; spec headings,
  links, decision logs, and the issue discussion contain the requested design.
- Rollback: revert only this changelog and the seven listed specification
  changes; preserve all pre-existing checkout changes.

# Specification alignment

- Current specification paths: entity-editor, world-projects, live-collaboration,
  mimita-daw, video-editor, gui/guiv2, distribution, plus existing Luau/live
  editing/effects/weapon/Rocket League specs linked from issue `issue-495b31431059`.
- Exact requirements: precise world viewport and ID/tag authoring; whole-project
  hashes, recovery and assets; cursors/presence/conflict flows; DAW host-ordered
  edits and sample hash transfer; a one-million-participant scale target marked
  unverified; tick-measured video transport and reusable clips; Luau-owned game
  GUI; versioned install and explicit native revision negotiation.
- Why the change follows the specification: changes record intended behavior,
  proof events, acceptance, and ownership at the current feature authorities.
- Conflicts or decisions: Luau GUI target supersedes JSON as the authoring
  source for game-specific UI, while preserving native rendering/input owners.
  DAW file was already dirty; its existing work was retained and the new
  requirements were added through a lease.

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
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/game_build_worker.py` |  |  |  | git checkout -- devscripts/game_build_worker.py |
| `docs/architecture/player-npc-systems/npc-movement.md` |  |  |  | git checkout -- docs/architecture/player-npc-systems/npc-movement.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md` |  |  |  | git checkout -- docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md |
| `docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md` |  |  |  | git checkout -- docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md |
| `docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md` |  |  |  | git checkout -- docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md` |  |  |  | git checkout -- docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md |
| `docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md` |  |  |  | git checkout -- docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-283f4fccc0d6.md` |  |  |  | git checkout -- docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-283f4fccc0d6.md |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md` |  |  |  | git checkout -- docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md` |  |  |  | git checkout -- docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md |
| `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2a98208545a5.md` |  |  |  | git checkout -- docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2a98208545a5.md |
| `docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md |
| `docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md` |  |  |  | git checkout -- docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md` |  |  |  | git checkout -- docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md |
| `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md` |  |  |  | git checkout -- docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` |  |  |  | git checkout -- docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md |
| `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md` |  |  |  | git checkout -- docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md |
| `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md |
| `docs/specs/creator-tools/mimita-daw.md` |  |  |  | git checkout -- docs/specs/creator-tools/mimita-daw.md |
| `docs/specs/creator-tools/video-editor.md` |  |  |  | git checkout -- docs/specs/creator-tools/video-editor.md |
| `docs/specs/distribution/distribution.md` |  |  |  | git checkout -- docs/specs/distribution/distribution.md |
| `docs/specs/entity-editor/entity-editor.md` |  |  |  | git checkout -- docs/specs/entity-editor/entity-editor.md |
| `docs/specs/gui/guiv2.md` |  |  |  | git checkout -- docs/specs/gui/guiv2.md |
| `docs/specs/live-collaboration/live-collaboration.md` |  |  |  | git checkout -- docs/specs/live-collaboration/live-collaboration.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/npc-behavior/npc-tuning-inventory.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-tuning-inventory.md |
| `docs/specs/world-projects/world-projects.md` |  |  |  | git checkout -- docs/specs/world-projects/world-projects.md |
| `src/vehicles/rocketsim-backend.cpp` |  |  |  | git checkout -- src/vehicles/rocketsim-backend.cpp |
| `src/vehicles/rocketsim-backend.h` |  |  |  | git checkout -- src/vehicles/rocketsim-backend.h |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `website/src/main.jsx` |  |  |  | git checkout -- website/src/main.jsx |
| `assets/maps/rl/arena2.glb` |  |  |  | Remove-Item -LiteralPath 'assets/maps/rl/arena2.glb' |
| `assets/maps/rl/arena2_normalized.glb` |  |  |  | Remove-Item -LiteralPath 'assets/maps/rl/arena2_normalized.glb' |
| `config/reference/arena2-collision-policy.json` |  |  |  | Remove-Item -LiteralPath 'config/reference/arena2-collision-policy.json' |
| `config/reference/rocketgpu-official-planes.json` |  |  |  | Remove-Item -LiteralPath 'config/reference/rocketgpu-official-planes.json' |
| `devscripts/quality/test_rl_physics_target.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_rl_physics_target.py' |
| `devscripts/quality/test_rl_physics_verify.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_rl_physics_verify.py' |
| `devscripts/rl-arena-audit.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-arena-audit.py' |
| `devscripts/rl-arena-compare.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-arena-compare.py' |
| `devscripts/rl-arena-mesh.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-arena-mesh.py' |
| `devscripts/rl-arena-normalize.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-arena-normalize.py' |
| `devscripts/rl-arena-raycast-check.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-arena-raycast-check.py' |
| `devscripts/rl-fullstate-faults.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-fullstate-faults.py' |
| `devscripts/rl-fullstate-suite.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-fullstate-suite.py' |
| `devscripts/rl-fullstate-verify.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-fullstate-verify.py' |
| `devscripts/rl_arena_geometry.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl_arena_geometry.py' |
| `devscripts/rl_physics_target.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl_physics_target.py' |
| `devscripts/rocketgpu-fullstate-verify.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rocketgpu-fullstate-verify.py' |
| `devscripts/rocketgpu_dependency.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rocketgpu_dependency.py' |
| `devscripts/rocketgpu_fullstate_worker.cpp` |  |  |  | Remove-Item -LiteralPath 'devscripts/rocketgpu_fullstate_worker.cpp' |
| `docs/changelog/2026-12-14-build-wait-review-game-dll-00-33.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14-build-wait-review-game-dll-00-33.md' |
| `docs/changelog/2026-12-14/20261214_1200-creator-to-rpg-six-step-tracker.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_1200-creator-to-rpg-six-step-tracker.md' |
| `docs/changelog/2026-12-14/20261214_152346-remote-sounds-and-lua-npc-weapon-rotation-issue-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_152346-remote-sounds-and-lua-npc-weapon-rotation-issue-intake.md' |
| `docs/changelog/2026-12-14/20261214_152500-npc-luau-cold-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_152500-npc-luau-cold-handoff.md' |
| `docs/changelog/2026-12-14/20261214_153156-clarify-remote-shotgun-json-audio-behavior-for-cold-agent-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_153156-clarify-remote-shotgun-json-audio-behavior-for-cold-agent-handoff.md' |
| `docs/changelog/2026-12-14/20261214_1605-rl-physics-gate1-isolation-verification.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_1605-rl-physics-gate1-isolation-verification.md' |
| `docs/changelog/2026-12-14/20261214_1635-rl-physics-divergence-tracking.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_1635-rl-physics-divergence-tracking.md' |
| `docs/changelog/2026-12-14/20261214_1640-rl-arena2-zero-tolerance.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_1640-rl-arena2-zero-tolerance.md' |
| `docs/changelog/2026-12-14/20261214_172220-add-solved-outcome-and-sound-creation-workflow-to-remote-audio-issue.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_172220-add-solved-outcome-and-sound-creation-workflow-to-remote-audio-issue.md' |
| `docs/changelog/2026-12-14/20261214_173251-npc-luau-decision-ownership-map.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_173251-npc-luau-decision-ownership-map.md' |
| `docs/changelog/2026-12-14/20261214_1755-rocketgpu-official-planes-arena.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-14/20261214_1755-rocketgpu-official-planes-arena.md' |
| `docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md' |
| `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-10b612775844.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-10b612775844.md' |
| `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2fe4dd3ed46a.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2fe4dd3ed46a.md' |
| `docs/issues/improvement/20261214-build-visual-hiring-portfolio-at-jorj1357-portfo-issue-26f37e25bb69.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261214-build-visual-hiring-portfolio-at-jorj1357-portfo-issue-26f37e25bb69.md' |
| `docs/specs/portfolio/` |  |  |  | Remove-Item -LiteralPath 'docs/specs/portfolio/' |
| `docs/specs/vehicles/rl-physics-gate1.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/vehicles/rl-physics-gate1.md' |
| `src/rl_physics/` |  |  |  | Remove-Item -LiteralPath 'src/rl_physics/' |
| `website/src/pages/Portfolio.jsx` |  |  |  | Remove-Item -LiteralPath 'website/src/pages/Portfolio.jsx' |
| `website/src/styles/portfolio.css` |  |  |  | Remove-Item -LiteralPath 'website/src/styles/portfolio.css' |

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

- Owner: spec-capture-2026-12-14
- Focus: docs/specs/entity-editor/entity-editor.md; docs/specs/world-projects/world-projects.md; docs/specs/live-collaboration/live-collaboration.md; docs/specs/creator-tools/mimita-daw.md; docs/specs/creator-tools/video-editor.md; docs/specs/gui/guiv2.md; docs/specs/distribution/distribution.md
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / ae2ed3e15d20cb6e64c750df87e0dfb8847ea341 / ae2ed3e15d20cb6e64c750df87e0dfb8847ea341
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-14T02:38:11.339880Z", "latest_successful_build_id": "2026-12-14T02:38:11.339880Z:fe20729322fd69c1435ef730ffac2577a8b9db2ec3ffa525a49d86dec3ba60b7", "latest_successful_source_generation": 0}, "game_current": {"build_mode": "debug", "code_hash": "902b1d08af7f0e07aa4bcd13d6bda4247cf60ce22ee327639ed7a289b067d18f", "dll": "build\\game\\generation-1242\\game-g1242.dll", "generation": 1242, "revision": "4f5d8fd4af2e0887d3571e03ba8dd121364697c087161a93cddf4b8ec11427fb", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1242\\game-g1242.dll", "generation": 1242, "published_utc": "2026-12-14T17:49:44.179Z", "revision": "4f5d8fd4af2e0887d3571e03ba8dd121364697c087161a93cddf4b8ec11427fb", "status": "ready"}, "progress": {"compiled": 1, "elapsed_s": 20.858, "phase": "build_complete", "result": "success", "skipped": 86, "updated_utc": "2026-12-14T02:38:08.980Z"}}
- Generation: 1242
- Artifact: build\game\generation-1242\game-g1242.dll
- Journal path: C:\mimita-v9\logs\2026-12-14\20261214_192338\client-01\events.jsonl
- Session ID: session-0e98f630751f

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
 m devscripts/blender-ai
 M devscripts/game_build_worker.py
 M docs/architecture/player-npc-systems/npc-movement.md
 M docs/issues/README.md
 M docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
 M docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
 M docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md
 M docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-283f4fccc0d6.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md
 M docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2a98208545a5.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
 M docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
 M docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md
 M docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
 M docs/specs/creator-tools/mimita-daw.md
 M docs/specs/creator-tools/video-editor.md
 M docs/specs/distribution/distribution.md
 M docs/specs/entity-editor/entity-editor.md
 M docs/specs/gui/guiv2.md
 M docs/specs/live-collaboration/live-collaboration.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/npc-behavior/npc-tuning-inventory.md
 M docs/specs/world-projects/world-projects.md
 M src/vehicles/rocketsim-backend.cpp
 M src/vehicles/rocketsim-backend.h
 M src/vehicles/vehicle-system.cpp
 M website/src/main.jsx
?? assets/maps/rl/arena2.glb
?? assets/maps/rl/arena2_normalized.glb
?? config/reference/arena2-collision-policy.json
?? config/reference/rocketgpu-official-planes.json
?? devscripts/quality/test_rl_physics_target.py
?? devscripts/quality/test_rl_physics_verify.py
?? devscripts/rl-arena-audit.py
?? devscripts/rl-arena-compare.py
?? devscripts/rl-arena-mesh.py
?? devscripts/rl-arena-normalize.py
?? devscripts/rl-arena-raycast-check.py
?? devscripts/rl-fullstate-faults.py
?? devscripts/rl-fullstate-suite.py
?? devscripts/rl-fullstate-verify.py
?? devscripts/rl_arena_geometry.py
?? devscripts/rl_physics_target.py
?? devscripts/rocketgpu-fullstate-verify.py
?? devscripts/rocketgpu_dependency.py
?? devscripts/rocketgpu_fullstate_worker.cpp
?? docs/changelog/2026-12-14-build-wait-review-game-dll-00-33.md
?? docs/changelog/2026-12-14/20261214_1200-creator-to-rpg-six-step-tracker.md
?? docs/changelog/2026-12-14/20261214_152346-remote-sounds-and-lua-npc-weapon-rotation-issue-intake.md
?? docs/changelog/2026-12-14/20261214_152500-npc-luau-cold-handoff.md
?? docs/changelog/2026-12-14/20261214_153156-clarify-remote-shotgun-json-audio-behavior-for-cold-agent-handoff.md
?? docs/changelog/2026-12-14/20261214_1605-rl-physics-gate1-isolation-verification.md
?? docs/changelog/2026-12-14/20261214_1635-rl-physics-divergence-tracking.md
?? docs/changelog/2026-12-14/20261214_1640-rl-arena2-zero-tolerance.md
?? docs/changelog/2026-12-14/20261214_172220-add-solved-outcome-and-sound-creation-workflow-to-remote-audio-issue.md
?? docs/changelog/2026-12-14/20261214_173251-npc-luau-decision-ownership-map.md
?? docs/changelog/2026-12-14/20261214_1755-rocketgpu-official-planes-arena.md
?? docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md
?? docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-10b612775844.md
?? docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2fe4dd3ed46a.md
?? docs/issues/improvement/20261214-build-visual-hiring-portfolio-at-jorj1357-portfo-issue-26f37e25bb69.md
?? docs/specs/portfolio/
?? docs/specs/vehicles/rl-physics-gate1.md
?? src/rl_physics/
?? website/src/pages/Portfolio.jsx
?? website/src/styles/portfolio.css
```

## Captured diff stat

```text
config/accounts/default.json                       |   4 +-
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   4 +-
 config/playervisuals.json                          |   6 +-
 devscripts/blender-ai                              |   0
 devscripts/game_build_worker.py                    | 111 +++++-
 .../player-npc-systems/npc-movement.md             |  57 ++-
 docs/issues/README.md                              |  37 +-
 ...time-journal-events-wait--issue-6e2d7b91e7d9.md |  10 +
 ...lobal-crouch-tick-advance-issue-2d4032ac8044.md |  36 ++
 ...e-same-shotgun-sound-with-issue-5497c63600c2.md |  68 ++++
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  30 ++
 ...ilds-auto-prune-fails-on--issue-1198a47be544.md |  14 +
 ...ain-every-cache-miss-and--issue-1d8c82e7b1ee.md |  26 ++
 ...e-dll-build-at-game-build-issue-283f4fccc0d6.md | 103 ++++++
 ...e-dll-build-at-game-build-issue-a795acab839e.md | 101 +++++
 ...e-dll-build-at-game-build-issue-f5bc06a07c0e.md | 143 +++++++
 ...e-dll-build-at-game-build-issue-2a98208545a5.md |  77 ++++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 280 ++++++++++++++
 ...latform-live-creator-and--issue-5534074d9309.md |  12 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  14 +
 ...ture-rocket-league-creato-issue-495b31431059.md |   6 +
 ...ith-per-npc-random-weapon-issue-2b0780a4d20c.md |   6 +
 ...authored-npc-combat-behav-issue-b3d7a9a0efb8.md | 156 ++++++++
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |  34 ++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md |  30 ++
 ...r-journal-consumes-1-48-g-issue-c182417b64c2.md |  32 ++
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |  23 ++
 docs/specs/creator-tools/mimita-daw.md             |  67 ++++
 docs/specs/creator-tools/video-editor.md           |  38 ++
 docs/specs/distribution/distribution.md            |  43 +++
 docs/specs/entity-editor/entity-editor.md          |  47 +++
 docs/specs/gui/guiv2.md                            |  38 +-
 .../specs/live-collaboration/live-collaboration.md |  42 +++
 docs/specs/npc-behavior/npc-behavior.md            | 182 ++++++---
 docs/specs/npc-behavior/npc-tuning-inventory.md    |  91 ++---
 docs/specs/world-projects/world-projects.md        |  48 +++
 src/vehicles/rocketsim-backend.cpp                 | 409 +++++++++------------
 src/vehicles/rocketsim-backend.h                   |  23 +-
 src/vehicles/vehicle-system.cpp                    |   4 +-
 website/src/main.jsx                               |   2 +
 41 files changed, 2049 insertions(+), 409 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/playervisuals.json
M	devscripts/blender-ai
M	devscripts/game_build_worker.py
M	docs/architecture/player-npc-systems/npc-movement.md
M	docs/issues/README.md
M	docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
M	docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
M	docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261206-disk-gate-blocks-dll-builds-auto-prune-fails-on--issue-1198a47be544.md
M	docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-283f4fccc0d6.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-a795acab839e.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-f5bc06a07c0e.md
M	docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-2a98208545a5.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
M	docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
M	docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md
M	docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
M	docs/specs/creator-tools/mimita-daw.md
M	docs/specs/creator-tools/video-editor.md
M	docs/specs/distribution/distribution.md
M	docs/specs/entity-editor/entity-editor.md
M	docs/specs/gui/guiv2.md
M	docs/specs/live-collaboration/live-collaboration.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/npc-behavior/npc-tuning-inventory.md
M	docs/specs/world-projects/world-projects.md
M	src/vehicles/rocketsim-backend.cpp
M	src/vehicles/rocketsim-backend.h
M	src/vehicles/vehicle-system.cpp
M	website/src/main.jsx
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
    "code_hash": "902b1d08af7f0e07aa4bcd13d6bda4247cf60ce22ee327639ed7a289b067d18f",
    "dll": "build\\game\\generation-1242\\game-g1242.dll",
    "generation": 1242,
    "revision": "4f5d8fd4af2e0887d3571e03ba8dd121364697c087161a93cddf4b8ec11427fb",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1242\\game-g1242.dll",
    "generation": 1242,
    "published_utc": "2026-12-14T17:49:44.179Z",
    "revision": "4f5d8fd4af2e0887d3571e03ba8dd121364697c087161a93cddf4b8ec11427fb",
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
