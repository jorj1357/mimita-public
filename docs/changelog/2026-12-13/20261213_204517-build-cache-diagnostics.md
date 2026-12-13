// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Build cache diagnostics

# Task

- Task ID: session-20261213-204515
- Session ID: session-20261213-204515
- Owner: build-cache-explainability
- Focus: Build cache identity and invalidation observability
- Summary: Record why full game-DLL rebuilds happen and distinguish object cache from external dependency caches.
- Status: SPECIFIED; IMPLEMENTATION OPEN
- Date, time, timezone: 2026-12-13T20:45:17+00:00
- Branch: codex/creative-studio
- Base commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Final commit: 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8

# Pre-existing changes

- `devscripts/game_build_worker.py` already had uncommitted work owned by
  `luau-editor-spec`, including the RocketSim include-order change and
  source-specific C++20 settings. I did not edit or revert it. That change is
  what altered the compile-input identity for the 739-source attempt.
- The checkout had many other unrelated edits from concurrent work. The full
  captured status below is evidence of that shared state. This session changed
  only the two build-observability specs and created the linked issue and this
  changelog.

# Requested behavior

The user asked that build attempts always explain why they rebuild or reuse
objects, so future agents are not left guessing. Preserve the exact user quote
and discussion in `issue-1d8c82e7b1ee` / context `ctx-642c53b3a129`.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Specify durable explanation for cache identity changes and full compiles
- Problem and observed evidence (run/issue link): `game-dll-20261213T184928955535Z-8876c5` used cache identity `efd78c1734aaf4da` and logged 739 invalidations as `missing or invalid dependency file`. The preceding attempt used `1a4c1fa0b20a5e0c`. The worker diff showed the RocketSim include search changed from `-I` to `-idirafter` to prevent Bullet's `VERSION` file from shadowing the standard C++ `<version>` header. The RocketSim archive itself was a cache hit.
- Options considered:
  1. Reuse the old objects despite the include-search change — rejected because compilation semantics changed and stale objects could produce an invalid DLL.
  2. Leave the 739 invalidations as-is without recording the cause — rejected because attempt logs did not identify the changed input.
  3. Specify identity-input comparisons, pre-build cache inventory, typed invalidation totals, and separate external dependency-cache results — chosen because it preserves safe invalidation and makes future rebuilds explainable.
- Why this option: the build must preserve C++ correctness while making cache decisions auditable from durable attempt data.
- Falsifiable check (event or metric that proves it worked): a future attempt with the same compile inputs reports the same identity and warm cache outcome; an intentional flag change reports the exact old/new flag difference and affected object count; RocketSim archive status is separately reported. A no-change attempt compiles 0 translation units.
- Rollback: revert only the spec additions and close/defer `issue-1d8c82e7b1ee`; preserve all source changes owned by other agents.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/build-time-observability.md`; `docs/specs/dev-loop/build-why-and-postmortem.md`.
- Exact requirements: report normalized cache identity inputs and prior identity, a bounded identity diff, selected-cache inventory, typed invalidation causes/counts, and independent external dependency cache status/duration.
- Why the change follows the specification: it extends the existing build progress/postmortem contract and reuses existing worker and dev-loop event owners. It does not change compiler flags or permit unsafe cache reuse.
- Conflicts or decisions: implementation is open in the issue because another agent currently owns the shared worker file. The new rule is marked `open` pending owner review.

# Exact implementation changes

## Files: build observability specifications and issue

- `docs/specs/dev-loop/build-time-observability.md`, “R-BUILD-CACHE-EXPLAIN-01”: added target fields, cache-cause categories, success/failure evidence, and the verified RocketSim include-order cause to the decision log.
- `docs/specs/dev-loop/build-why-and-postmortem.md`, postmortem schema and acceptance: required cache identity comparison, initial inventory, invalidation reason totals, and separate RocketSim dependency-cache measurements.
- `docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md`: preserved the user's verbatim report, observed attempts, acceptance, risk, proof expectation, and the verified cause.
- No source or config behavior changed in this session. The build worker edit belongs to another agent and was left untouched.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/dev-loop/build-time-observability.md` | No cache identity comparison contract | Added open cache explanation contract and decision record | Make full rebuild reasons recoverable from durable build evidence | Revert only this session's added section and decision row |
| `docs/specs/dev-loop/build-why-and-postmortem.md` | No explicit cache input diff/inventory schema | Added required postmortem fields and acceptance | Require postmortems to explain object cache and external dependencies separately | Revert only this session's added fields, acceptance bullets, and decision row |
| `docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md` | Absent | Created complete issue with exact quote and evidence | Track diagnostic implementation to completion | Keep as durable issue; defer/close through coordinator if requirements change |
| `docs/changelog/2026-12-13/20261213_204517-build-cache-diagnostics.md` | Absent | This session record | Record evidence and handoff state | Keep as history |
# Contract / ABI changes

- Contract: documentation-only build-observability requirement; no ABI or runtime contract changed.
- Version bump: none.
- Compatibility: no build worker behavior changed.
- Reverse: remove this session's spec sections only.

# State / schema changes

- Domain: game-DLL attempt diagnostics.
- Old schema: attempt records contain cache identities and invalidation reasons but omit normalized inputs and previous-identity comparison.
- New schema: proposed fields are specified; worker/postmortem implementation remains open under `issue-1d8c82e7b1ee`.
- Migration: none yet; old attempt records remain valid historical records with missing details unknown.
- Reverse: remove only the new spec fields; preserve old logs.

# Deleted paths

- No paths deleted.

# Diagnostics

- Owner/category: root dev-loop build worker; game-DLL cache explanation.
- Input: attempt cache identity, prior published identity, object cache, depfiles, and external dependency result.
- Decision: verified cause for this attempt was global RocketSim include order changing from `-I` to `-idirafter`; this correctly changed compiler identity and required object invalidation.
- Output: issue and spec contract only; runtime instrumentation has not landed.
- Failure or rejection reason: exact flag comparison is not currently persisted, which is why the cause was initially unclear.
- Rate limiting: proposed bounded per-cause examples; implementation pending.

# Validation

- Focused skill paths and results: `docs/skills/documentation-checker-v1.md` read; checked spec routing, existing owners, headings, and links.
- Tests and exact commands: no tests run or added; documentation-only changes. `git diff --check -- docs/specs/dev-loop/build-time-observability.md docs/specs/dev-loop/build-why-and-postmortem.md` passed. Repository-wide `spec-lint.py` emitted many existing missing-field/stale-review findings and was interrupted; no passing lint claim.
- Build status: no build requested by this session. Dev-loop status showed an unrelated game-DLL compile failure and stale published artifact; another agent owns the worker changes and its follow-up builds.
- Runtime or hot-reload evidence: none; this session changed no runtime code.
- Output files: `docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md` and the two spec updates.

# Measured evidence

- Before values: attempt `game-dll-20261213T181532195498Z-ce3c05` reported identity `1a4c1fa0b20a5e0c`; attempt `game-dll-20261213T184928955535Z-8876c5` reported identity `efd78c1734aaf4da`, 739 invalidations, and a 739-source target.
- After values: no instrumentation implementation yet. The worker diff verified the identity change came from `-I` to `-idirafter`; RocketSim archive result was `cache-hit`, `0.0` seconds.
- Timestamps: attempt timeline `.dev/build-timings/game-dll-20261213T184928955535Z-8876c5.jsonl`; summary `.dev/build-timings/game-dll-20261213T184928955535Z-8876c5.json` when present.
- Tick/frame/network measurements: not applicable.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: one-time full invalidation was expected after the compile-input change; the defect is missing durable explanation, tracked as build-friction rather than a confirmed behavior regression.
- Related regression paths: `docs/regressions/dev-loop/incremental-recompile-REG-2026-11-12.md`.

# Human acceptance

- Visual review: not applicable.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: owner review and instrumentation implementation; the next warm no-change run must prove reuse.

# Agent handoff context

- Owner: build-cache-explainability
- Focus: Build cache identity and invalidation observability
- Files to check: `devscripts/game_build_worker.py`, `devscripts/dev_loop/game_build.py`, `devscripts/build-report.py`, the two linked specs, and issue `issue-1d8c82e7b1ee`.
- What another agent should not redo: do not revert the `-idirafter` RocketSim fix or reuse old objects across changed include semantics; the cache identity change was valid.
- Next exact step: after the active worker owner releases the file, implement normalized identity input persistence/comparison, pre-build cache inventory, typed invalidation reason counts, and separate external dependency cache timings. Then verify with a warm no-change attempt and an intentional flag-change attempt through the canonical dev-loop path.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8 / 3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_current", "latest_build_stale": true, "latest_successful_build": "2026-12-13T20:29:19.908097Z", "latest_successful_build_id": "2026-12-13T20:29:19.908097Z:490d7a9cda45588e1db9e3a52924eee2769aa9ba618ad5ff7f170d83a16fea8a", "latest_successful_source_generation": 26}, "game_current": {"build_mode": "debug", "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c", "dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "published_utc": "2026-12-13T16:45:35.852Z", "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ready"}, "progress": {"compiled": 1, "elapsed_s": 17.539, "phase": "build_complete", "result": "success", "skipped": 86, "updated_utc": "2026-12-13T20:29:18.233Z"}}
- Generation: 1206
- Artifact: build\game\generation-1206\game-g1206.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_203625\dev-loop\events.jsonl
- Session ID: session-20261213-204515

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: none; implementation is tracked by `issue-1d8c82e7b1ee`.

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
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
 M docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
 M docs/issues/bug/20261213-whole-game-dll-builds-cannot-start-rocketsim-dep-issue-9b0d1593fdd1.md
 M docs/issues/build-friction/20261120-game-dll-build-408-times-out-after-rebuilding-64-issue-a6890271d414.md
 M docs/issues/build-friction/20261129-concurrent-packet-edits-make-the-packet-codegen--issue-eb93e2a0f547.md
 M docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
 M docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
 M docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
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
?? config/dev-loop/agent-wake-policy.json
?? devscripts/quality/test_animation_pose_assertions.py
?? devscripts/quality/titlebar-close-proof.ps1
?? devscripts/scenarios/animation_pose_smoothness_walk_v1.json
?? devscripts/scenarios/crouch_anchor_geometry_v1.json
?? devscripts/scenarios/crouch_jump_launch_v1.json
?? devscripts/scenarios/live_lua_disaster_crate_fall_v1.json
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
?? docs/handoffs/2026-12-13-animation-smoothness-handoff.md
?? docs/investigations/2026-12-13-animation-pose-event-owner-map.md
?? docs/issues/bug/20261213-cold-exe-link-fails-resident-server-cpp-calls-ga-issue-c385fb1dc165.md
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185623.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185848.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_185927.json
?? docs/issues/bug/20261213-titlebar-close-run-20261213_190031.json
?? docs/issues/build-friction/20261213-build-attempt-must-explain-every-cache-miss-and--issue-1d8c82e7b1ee.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-at-compiling-issue-c3b92694c5fd.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-at-compiling-issue-d239bf4a4b6b.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-6971cd1af6e8.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-82ee75556a6f.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17bc3c1684ce.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-3f11b4b83ce7.md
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
 config/accounts/default.json                       |   4 +-
 config/analytics.json                              |   2 +-
 config/audio/music-settings.json                   |   2 +-
 config/hot-reload/packet-ledger.json               |  10 +-
 config/video-settings.json                         |   2 +-
 devscripts/agent-wake.py                           | 535 +++++++++++++++-
 devscripts/agent_coord.py                          |   4 +-
 devscripts/blender-ai                              |   0
 devscripts/dev_loop/build_resource_sampler.py      |  55 ++
 devscripts/game_build_worker.py                    |  44 +-
 devscripts/quality/test_agent_wake.py              | 224 +++++++
 docs/architecture/naming/canonical-names.md        |   4 +-
 docs/changelog/2026-12-13-titlebar-x-close.md      |  82 ++-
 docs/issues/README.md                              |  32 +-
 ...cy-no-frame-below-240-fps-issue-549680e53b26.md |   6 +
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  89 +++
 ...-while-dev-loop-control-r-issue-601b415c9ecc.md |   6 +
 ...s-the-client-unresponsive-issue-c260b5d28396.md | 668 ++++++++++++++++++++
 ...annot-start-rocketsim-dep-issue-9b0d1593fdd1.md | 160 +++++
 ...s-out-after-rebuilding-64-issue-a6890271d414.md |   6 +
 ...-make-the-packet-codegen--issue-eb93e2a0f547.md |   6 +
 ...ident-renderer-calls-game-issue-79cacd8c85d9.md |  16 +
 ...e-dll-build-at-game-build-issue-17965b2d87bb.md |  49 ++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 106 ++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  24 +
 ...saster-from-in-game-reque-issue-fc2dadbf5bd3.md |  34 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |   6 +
 ...-anchor-modes-and-jump-cr-issue-ca8250fd4846.md | 213 +++++++
 ...ject-name-input-and-categ-issue-277b35aae756.md |  39 ++
 docs/regressions/README.md                         |   1 +
 docs/specs/animations/animations.md                |  40 ++
 docs/specs/dev-loop/agent-build-queue.md           |   5 +
 docs/specs/dev-loop/agent-context-contract.md      |   6 +-
 docs/specs/dev-loop/agent-wake.md                  | 110 +++-
 docs/specs/dev-loop/build-time-observability.md    |  69 +++
 docs/specs/dev-loop/build-why-and-postmortem.md    |   8 +
 docs/specs/gamemodes/disaster-luau-packages.md     |  73 ++-
 docs/specs/input/host-window-capability.md         |  78 ++-
 docs/specs/mods/luau-scripting.md                  |  23 +-
 .../vehicles/rocketsim-backend-integration.md      |  43 ++
 docs/specs/world-projects/world-projects.md        |  15 +
 src/entities/player-animation.cpp                  | 241 +++++++-
 src/entities/player-render.cpp                     | 125 ++++
 src/entities/player.cpp                            | 118 ++++
 src/gamemode/disaster-primitives.cpp               |  14 +-
 src/gamemode/mode-pack-registry.cpp                |  34 +-
 src/gamemode/mode-pack-registry.h                  |   7 +
 src/gamemode/mode-pack.h                           |   4 +
 src/host/host-runtime.cpp                          |  15 +
 src/luau/luau-script-host.cpp                      | 686 +++++++++++++++++++--
 src/main.cpp                                       |  30 +-
 src/network/multiplayer-interpolation.cpp          |  64 ++
 src/network/multiplayer-physical-entities.cpp      |  11 +-
 src/network/server.cpp                             |  13 +-
 src/physics/physics-mini.cpp                       |  63 ++
 56 files changed, 4159 insertions(+), 173 deletions(-)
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
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
M	docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
M	docs/issues/bug/20261213-whole-game-dll-builds-cannot-start-rocketsim-dep-issue-9b0d1593fdd1.md
M	docs/issues/build-friction/20261120-game-dll-build-408-times-out-after-rebuilding-64-issue-a6890271d414.md
M	docs/issues/build-friction/20261129-concurrent-packet-edits-make-the-packet-codegen--issue-eb93e2a0f547.md
M	docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
M	docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
M	docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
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
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_current",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-13T20:29:19.908097Z",
    "latest_successful_build_id": "2026-12-13T20:29:19.908097Z:490d7a9cda45588e1db9e3a52924eee2769aa9ba618ad5ff7f170d83a16fea8a",
    "latest_successful_source_generation": 26
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c",
    "dll": "build\\game\\generation-1206\\game-g1206.dll",
    "generation": 1206,
    "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1206\\game-g1206.dll",
    "generation": 1206,
    "published_utc": "2026-12-13T16:45:35.852Z",
    "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a",
    "status": "ready"
  },
  "progress": {
    "compiled": 1,
    "elapsed_s": 17.539,
    "phase": "build_complete",
    "result": "success",
    "skipped": 86,
    "updated_utc": "2026-12-13T20:29:18.233Z"
  }
}
```
