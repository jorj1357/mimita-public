// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Route and review high-priority build-cache explainability context

# Task

- Task ID: session-20261213-220919
- Session ID: session-20261213-220919
- Owner: luau-editor-spec
- Focus: coordination
- Summary: Reviewed ctx-642c53b3a129 and confirmed it is already correctly linked to issue-1d8c82e7b1ee, acknowledged the context, and appended an evidence-backed implementation-state review: the dev-loop specs already require cache identity diff, pre-compile cache inventory, typed invalidation reasons, and separate external-dependency records, but the current attempt summary still records only flags_identity/object_cache/cache_invalidations and postmortem cache counts. No source or config change was made and no build was started; the missing producer is assigned to the domain owner for the next check.
- Status: review
- Date, time, timezone: 2026-12-13T22:09:21+00:00
- Branch: codex/creative-studio
- Base commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Final commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8

# Pre-existing changes

- Exact status output: captured under "Captured git state" below.
- Files not created or modified by this session: every tracked source/config
  path in the captured diff belongs to other concurrent agents (for example
  `devscripts/game_build_worker.py`, `src/luau/luau-script-host.cpp`,
  `src/main.cpp`, `src/entities/player*.cpp`, the dev-loop specs, and the
  issue/changelog docs). This session edited only coordination state through
  `agent-coord.py` and wrote this changelog. It did not touch source or config
  files, ran no compiler or build, and started no runtime.

# Requested behavior

The wake asked the agent to review high-priority user context
`ctx-642c53b3a129` ("need to ensure that it alsaws knows like so we not in the
dark abt whhy happened") and acknowledge it after routing or repairing
ownership.

# Decision record (required for every source or config change)

## Change: none — routing/acknowledgement review only
- Problem and observed evidence (run/issue link): `ctx-642c53b3a129` was
  already primary-linked to `issue-1d8c82e7b1ee` (Build attempt must explain
  every cache miss and full rebuild). The 2026-12-13 decision rows in
  `docs/specs/dev-loop/build-time-observability.md` and
  `docs/specs/dev-loop/build-why-and-postmortem.md` already require the cache
  identity diff, pre-compile cache inventory, typed invalidation reasons, and
  separate external-dependency record. The latest attempt summary,
  `.dev/build-timings/game-dll-20261213T212813374976Z-14dde8.json`, still
  records only `flags_identity`, `object_cache`, `cache_invalidations: []`, and
  `postmortem.cache` counts.
- Options considered:
  1. Claim the issue and implement the missing producers in
     `devscripts/game_build_worker.py` — rejected for this wake because it is a
     multi-file build-tooling change that needs two controlled build attempts,
     the domain owner (`build-cache-explainability`) authored the spec, and
     adjacent build-wait agents are active; taking it would materially change
     shared scope and build authority without the owner's agreement.
  2. Route and acknowledge, append the exact field gap and the smallest next
     check to the issue, and ask the domain owner to confirm ownership —
     chosen.
- Why this option: the context was already correctly routed, so the remaining
  defect is an implementation gap with a known owner; recording that precisely
  is the useful action, while starting a competing build-tooling change during
  active build-wait review would risk shared authority and duplicate work.
- Falsifiable check (event or metric that proves it worked): the issue
  discussion contains this review, the context is acknowledged, and the domain
  owner replies with either the implementation owner or the agreed next check;
  a later attempt summary should then contain `cache.identity.*`,
  `cache.inventory_before`, `cache.invalidation_reasons`, and
  `external_dependencies`.
- Rollback: revert this changelog and the appended issue suggestion; no source
  or config was changed.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/build-time-observability.md`,
  `docs/specs/dev-loop/build-why-and-postmortem.md`.
- Exact requirements: per-build normalized current/previous cache identity with
  a field-level diff, pre-compile cache inventory, typed per-cause invalidation
  totals with bounded example paths, and a separate external-dependency cache
  record.
- Why the change follows the specification: no behavior changed; the review
  reports that the specification is satisfied on paper and not yet in the
  attempt producer.
- Conflicts or decisions: none.

# Exact implementation changes

None. No source or config file was created or modified by this session.

# Changed files and reverse steps

No file was created, modified, or deleted by this session except this
changelog. The tracked source/config paths listed under "Captured git state"
belong to other concurrent agents; reverse only files a session actually
touched. This session changed coordination state only.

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

- Focused skill paths and results: not applicable (coordination review).
- Tests and exact commands: `agent-coord context list --high`, `issue brief
  issue-1d8c82e7b1ee --cold`, `issue show issue-1d8c82e7b1ee`, `context ack
  ctx-642c53b3a129`, `issue suggest`, `ask --issue`, and a `rg` over the repo
  for `cache.identity.*`, `cache.inventory_before`,
  `cache.invalidation_reasons`, and `external_dependencies`.
- Build status: no build invoked by this session. Current published game
  generation is 1215 (from captured build identity).
- Runtime or hot-reload evidence: none; no runtime started.
- Output files: this changelog and the updated
  `docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md`.

# Measured evidence

- Before values: latest attempt `game-dll-20261213T212813374976Z-14dde8`
  (`total_seconds` 40.561) has no `cache.identity.*`, `cache.inventory_before`,
  `cache.invalidation_reasons`, or typed `external_dependencies` record; `rg`
  returns those names only in specs/docs.
- After values: unchanged; no implementation this session.
- Timestamps: issue review at 2026-12-13T22:08Z; context acknowledged same
  minute.
- Tick/frame/network measurements: not applicable.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: no behavior changed; the gap is
  a missing diagnostic producer already tracked by this issue.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: whether the cache-identity producers are added and proven
  by a warm no-op plus one controlled identity change.

# Agent handoff context

- Owner: luau-editor-spec
- Focus: coordination
- Files to check: `docs/specs/dev-loop/build-time-observability.md`,
  `docs/specs/dev-loop/build-why-and-postmortem.md`,
  `devscripts/game_build_worker.py`, `devscripts/dev_loop/game_build.py`.
- What another agent should not redo: do not re-route `ctx-642c53b3a129`; it is
  already correctly linked. Do not re-add the build-resource-sampling gap_keys;
  build-wait-reviewer recorded them at 21:53Z.
- Next exact step: `build-cache-explainability` confirms whether the missing
  producer stays in `devscripts/game_build_worker.py` or moves to
  `rocketsim-backend-integration`, then implements the five steps recorded in
  the issue suggestion and proves them with a warm no-op and one controlled
  identity change.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8 / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_current", "latest_build_stale": false, "latest_successful_build": "2026-12-13T22:06:25.736983Z", "latest_successful_build_id": "2026-12-13T22:06:25.736983Z:b15083441c1ef49413c8cbda0d9b3b7cdc4f8b4d3c9a5309ba79d81fed1b49db", "latest_successful_source_generation": 9}, "game_current": {"build_mode": "debug", "code_hash": "8c512cf8de852c02eed5e1fde1fc1597491cfddb74ef0d1430525aeedfd7f206", "dll": "build\\game\\generation-1215\\game-g1215.dll", "generation": 1215, "revision": "b8a40df832a44238ef8c65ebed8de52dec7f35e3a38481269f80488e5d3d673c", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1215\\game-g1215.dll", "generation": 1215, "published_utc": "2026-12-13T21:28:53.920Z", "revision": "b8a40df832a44238ef8c65ebed8de52dec7f35e3a38481269f80488e5d3d673c", "status": "ready"}, "progress": {"compiled": 1, "elapsed_s": 13.88, "phase": "build_complete", "result": "success", "skipped": 86, "updated_utc": "2026-12-13T22:06:23.803Z"}}
- Generation: 1215
- Artifact: build\game\generation-1215\game-g1215.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_220833\client-01\events.jsonl
- Session ID: session-20261213-220919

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
M CREDITS-AND-INSPIRATION.md
 M config/accounts/default.json
 M config/analytics.json
 M config/audio/music-settings.json
 M config/hot-reload/packet-ledger.json
 M config/video-settings.json
 M devscripts/agent-wake.py
 M devscripts/agent_coord.py
 m devscripts/blender-ai
 M devscripts/dev_loop/build_resource_sampler.py
 M devscripts/game_build_worker.py
 M devscripts/quality/test_agent_wake.py
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-13-titlebar-x-close.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
 M docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
 M docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
 M docs/issues/bug/20261213-whole-game-dll-builds-cannot-start-rocketsim-dep-issue-9b0d1593fdd1.md
 M docs/issues/build-friction/20261120-game-dll-build-408-times-out-after-rebuilding-64-issue-a6890271d414.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261129-concurrent-packet-edits-make-the-packet-codegen--issue-eb93e2a0f547.md
 M docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
 M docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
 M docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
 M docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
 M docs/regressions/README.md
 M docs/specs/animations/animations.md
 M docs/specs/dev-loop/agent-build-queue.md
 M docs/specs/dev-loop/agent-context-contract.md
 M docs/specs/dev-loop/agent-wake.md
 M docs/specs/dev-loop/build-time-observability.md
 M docs/specs/dev-loop/build-why-and-postmortem.md
 M docs/specs/gamemodes/disaster-luau-packages.md
 M docs/specs/input/host-window-capability.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/vehicles/rocketsim-backend-integration.md
 M docs/specs/world-projects/world-projects.md
 M src/entities/player-animation.cpp
 M src/entities/player-render.cpp
 M src/entities/player.cpp
 M src/gamemode/disaster-primitives.cpp
 M src/gamemode/mode-pack-registry.cpp
 M src/gamemode/mode-pack-registry.h
 M src/gamemode/mode-pack.h
 M src/host/host-runtime.cpp
 M src/luau/luau-script-host.cpp
 M src/main.cpp
 M src/network/multiplayer-interpolation.cpp
 M src/network/multiplayer-physical-entities.cpp
 M src/network/server.cpp
 M src/physics/physics-mini.cpp
 M src/renderer/renderer.cpp
 M src/vehicles/rocketsim-backend.cpp
 M src/vehicles/vehicle-types.h
?? config/dev-loop/agent-wake-policy.json
?? devscripts/dev-profiles/crouch-proof.json
?? devscripts/quality/test_animation_pose_assertions.py
?? devscripts/quality/titlebar-close-proof.ps1
?? devscripts/scenarios/animation_pose_smoothness_walk_v1.json
?? devscripts/scenarios/crouch_anchor_proof_v1.json
?? devscripts/scenarios/live_lua_disaster_crate_fall_v1.json
?? docs/changelog/2026-12-13-build-wait-review-game-dll-19-57.md
?? docs/changelog/2026-12-13-build-wait-review-game-dll-20-29.md
?? docs/changelog/2026-12-13-crouch-anchor-runtime-proof.md
?? docs/changelog/2026-12-13-window-titlebar-x-close-issue-c260b5d28396.md
?? docs/changelog/2026-12-13/20261213_143000-native-physics-parity-research.md
?? docs/changelog/2026-12-13/20261213_1845-titlebar-x-deconflict-and-exe-link-blocker.md
?? docs/changelog/2026-12-13/20261213_184500-animation-measurements-first.md
?? docs/changelog/2026-12-13/20261213_190000-animation-regression-auto-gate.md
?? docs/changelog/2026-12-13/20261213_191500-animation-smoothness-handoff.md
?? docs/changelog/2026-12-13/20261213_192124-wakes-queue-on-host-pressure-open-visible-tabs-and-yield-to-builds.md
?? docs/changelog/2026-12-13/20261213_193500-project-file-lua-disaster-lifecycle.md
?? docs/changelog/2026-12-13/20261213_2005-animation-pose-diagnostics.md
?? docs/changelog/2026-12-13/20261213_2038-window-close-x-proof.md
?? docs/changelog/2026-12-13/20261213_2040-titlebar-x-exit-primitive-unblock-and-independent-verification.md
?? docs/changelog/2026-12-13/20261213_204517-build-cache-diagnostics.md
?? docs/changelog/2026-12-13/20261213_205107-mimita-titlebar-x-closes-destroy-the-window-after-unload-reject-zombie-processes.md
?? docs/changelog/2026-12-13/20261213_211500-native-physics-differential-pass.md
?? docs/changelog/2026-12-13/20261213_214500-issue-6971cd1af6e8-exe-build-queue-wait-review.md
?? docs/changelog/2026-12-13/20261213_215519-issue-9c6e3b45fbc1-game-dll-build-wait-review.md
?? docs/changelog/2026-12-13/20261213_2205-issue-82ee75556a6f-exe-build-queue-wait-review.md
?? docs/handoffs/2026-12-13-animation-smoothness-handoff.md
?? docs/investigations/2026-12-13-animation-pose-event-owner-map.md
?? docs/issues/bug/20261213-cold-exe-link-fails-resident-server-cpp-calls-ga-issue-c385fb1dc165.md
?? docs/issues/bug/20261213-rejected-external-luau-edit-briefly-registers-a--issue-769961174e17.md
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185623.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185848.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185927.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_190031.json
?? docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md
?? docs/issues/build-friction/20261213-shared-dev-loop-launch-fails-on-terminated-clien-issue-4d84d987115b.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-at-compiling-issue-c3b92694c5fd.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-at-compiling-issue-d239bf4a4b6b.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-6971cd1af6e8.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-82ee75556a6f.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17bc3c1684ce.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-3f11b4b83ce7.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-6f71f315facb.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-9c6e3b45fbc1.md
?? docs/issues/improvement/20261213-wake-agents-launch-in-bursts-regardless-of-host--issue-2af0dca8021c.md
?? docs/regressions/animations/README.md
?? docs/research/
?? src/gamemode/disaster-script-registry.cpp
?? src/gamemode/disaster-script-registry.h
```

## Captured diff stat

```text
CREDITS-AND-INSPIRATION.md                         |   8 +
 config/accounts/default.json                       |  10 +-
 config/analytics.json                              |   2 +-
 config/audio/music-settings.json                   |   2 +-
 config/hot-reload/packet-ledger.json               |  10 +-
 config/video-settings.json                         |   2 +-
 devscripts/agent-wake.py                           | 535 +++++++++++++-
 devscripts/agent_coord.py                          |   4 +-
 devscripts/blender-ai                              |   0
 devscripts/dev_loop/build_resource_sampler.py      |  55 ++
 devscripts/game_build_worker.py                    |  44 +-
 devscripts/quality/test_agent_wake.py              | 224 ++++++
 docs/architecture/naming/canonical-names.md        |   4 +-
 docs/changelog/2026-12-13-titlebar-x-close.md      |  82 ++-
 docs/issues/README.md                              |  51 +-
 ...cy-no-frame-below-240-fps-issue-549680e53b26.md |   6 +
 ...time-journal-events-wait--issue-6e2d7b91e7d9.md |  28 +
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  89 +++
 ...-while-dev-loop-control-r-issue-601b415c9ecc.md |   6 +
 ...s-the-client-unresponsive-issue-c260b5d28396.md | 810 +++++++++++++++++++++
 ...annot-start-rocketsim-dep-issue-9b0d1593fdd1.md | 166 +++++
 ...s-out-after-rebuilding-64-issue-a6890271d414.md |   6 +
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |  44 ++
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  59 ++
 ...-make-the-packet-codegen--issue-eb93e2a0f547.md |   6 +
 ...ident-renderer-calls-game-issue-79cacd8c85d9.md |  16 +
 ...e-dll-build-at-game-build-issue-17965b2d87bb.md |  49 ++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 127 ++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  36 +
 ...saster-from-in-game-reque-issue-fc2dadbf5bd3.md |  87 +++
 ...nd-observe-context-bundle-issue-6907072bb155.md |  13 +
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |  67 ++
 ...uild-stage-and-investigat-issue-136d4553ff92.md |   6 +
 ...-anchor-modes-and-jump-cr-issue-ca8250fd4846.md | 302 ++++++++
 ...ject-name-input-and-categ-issue-277b35aae756.md |  51 ++
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |  35 +
 docs/regressions/README.md                         |   1 +
 docs/specs/animations/animations.md                |  40 +
 docs/specs/dev-loop/agent-build-queue.md           |   5 +
 docs/specs/dev-loop/agent-context-contract.md      |   6 +-
 docs/specs/dev-loop/agent-wake.md                  | 110 ++-
 docs/specs/dev-loop/build-time-observability.md    |  69 ++
 docs/specs/dev-loop/build-why-and-postmortem.md    |   8 +
 docs/specs/gamemodes/disaster-luau-packages.md     |  73 +-
 docs/specs/input/host-window-capability.md         | 122 +++-
 docs/specs/mods/luau-scripting.md                  |  23 +-
 .../vehicles/rocketsim-backend-integration.md      |  43 ++
 docs/specs/world-projects/world-projects.md        |  15 +
 src/entities/player-animation.cpp                  | 241 +++++-
 src/entities/player-render.cpp                     | 125 ++++
 src/entities/player.cpp                            | 118 +++
 src/gamemode/disaster-primitives.cpp               |  14 +-
 src/gamemode/mode-pack-registry.cpp                |  34 +-
 src/gamemode/mode-pack-registry.h                  |   7 +
 src/gamemode/mode-pack.h                           |   4 +
 src/host/host-runtime.cpp                          |  12 +-
 src/luau/luau-script-host.cpp                      | 716 ++++++++++++++++--
 src/main.cpp                                       |  56 +-
 src/network/multiplayer-interpolation.cpp          |  64 ++
 src/network/multiplayer-physical-entities.cpp      |  11 +-
 src/network/server.cpp                             |  13 +-
 src/physics/physics-mini.cpp                       |  63 ++
 src/renderer/renderer.cpp                          |  18 +-
 src/vehicles/rocketsim-backend.cpp                 |   4 +-
 src/vehicles/vehicle-types.h                       |   1 +
 65 files changed, 4831 insertions(+), 227 deletions(-)
```

## Captured changed paths

```text
M	CREDITS-AND-INSPIRATION.md
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/hot-reload/packet-ledger.json
M	config/video-settings.json
M	devscripts/agent-wake.py
M	devscripts/agent_coord.py
M	devscripts/blender-ai
M	devscripts/dev_loop/build_resource_sampler.py
M	devscripts/game_build_worker.py
M	devscripts/quality/test_agent_wake.py
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-13-titlebar-x-close.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
M	docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
M	docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
M	docs/issues/bug/20261213-whole-game-dll-builds-cannot-start-rocketsim-dep-issue-9b0d1593fdd1.md
M	docs/issues/build-friction/20261120-game-dll-build-408-times-out-after-rebuilding-64-issue-a6890271d414.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261129-concurrent-packet-edits-make-the-packet-codegen--issue-eb93e2a0f547.md
M	docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
M	docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
M	docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
M	docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
M	docs/regressions/README.md
M	docs/specs/animations/animations.md
M	docs/specs/dev-loop/agent-build-queue.md
M	docs/specs/dev-loop/agent-context-contract.md
M	docs/specs/dev-loop/agent-wake.md
M	docs/specs/dev-loop/build-time-observability.md
M	docs/specs/dev-loop/build-why-and-postmortem.md
M	docs/specs/gamemodes/disaster-luau-packages.md
M	docs/specs/input/host-window-capability.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/vehicles/rocketsim-backend-integration.md
M	docs/specs/world-projects/world-projects.md
M	src/entities/player-animation.cpp
M	src/entities/player-render.cpp
M	src/entities/player.cpp
M	src/gamemode/disaster-primitives.cpp
M	src/gamemode/mode-pack-registry.cpp
M	src/gamemode/mode-pack-registry.h
M	src/gamemode/mode-pack.h
M	src/host/host-runtime.cpp
M	src/luau/luau-script-host.cpp
M	src/main.cpp
M	src/network/multiplayer-interpolation.cpp
M	src/network/multiplayer-physical-entities.cpp
M	src/network/server.cpp
M	src/physics/physics-mini.cpp
M	src/renderer/renderer.cpp
M	src/vehicles/rocketsim-backend.cpp
M	src/vehicles/vehicle-types.h
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_current",
    "latest_build_stale": false,
    "latest_successful_build": "2026-12-13T22:06:25.736983Z",
    "latest_successful_build_id": "2026-12-13T22:06:25.736983Z:b15083441c1ef49413c8cbda0d9b3b7cdc4f8b4d3c9a5309ba79d81fed1b49db",
    "latest_successful_source_generation": 9
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "8c512cf8de852c02eed5e1fde1fc1597491cfddb74ef0d1430525aeedfd7f206",
    "dll": "build\\game\\generation-1215\\game-g1215.dll",
    "generation": 1215,
    "revision": "b8a40df832a44238ef8c65ebed8de52dec7f35e3a38481269f80488e5d3d673c",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1215\\game-g1215.dll",
    "generation": 1215,
    "published_utc": "2026-12-13T21:28:53.920Z",
    "revision": "b8a40df832a44238ef8c65ebed8de52dec7f35e3a38481269f80488e5d3d673c",
    "status": "ready"
  },
  "progress": {
    "compiled": 1,
    "elapsed_s": 13.88,
    "phase": "build_complete",
    "result": "success",
    "skipped": 86,
    "updated_utc": "2026-12-13T22:06:23.803Z"
  }
}
```
