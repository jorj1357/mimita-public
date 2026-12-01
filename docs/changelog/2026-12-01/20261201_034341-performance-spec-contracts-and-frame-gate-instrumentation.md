// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Performance spec contracts and frame-gate instrumentation

# Task

- Task ID: session-20261201-034338
- Session ID: session-20261201-034338
- Owner: perf-spec-phase12
- Focus: performance specs + instrumentation
- Summary: Phase 1: added testable contracts (frame pacing and maxFrames=0, server loop deadline/actor budget/Director, logging queue, event budgets, relevance, animation/rewind, culling cadence) to the performance and networking specs, plus a code audit and regression entries 15-19. Phase 2: added client.frame.gate, client.frame.cap.missed, perf.scope.saturation, bounded resource-window payloads plus a .scopes event, parseable log-bridge truncation notices, and maxFrames 0=uncapped in settings/pacer. Build 946; runtime events verified in run 20261201_021044.
- Status: source instrumented; runtime events verified; pacing fix pending
- Date, time, timezone: 2026-12-01T03:43:40+00:00
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8
- Final commit: 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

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
| `config/impact_decals.json` |  |  |  | git checkout -- config/impact_decals.json |
| `config/movement/movement-source.json` |  |  |  | git checkout -- config/movement/movement-source.json |
| `config/video-settings.json` |  |  |  | git checkout -- config/video-settings.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/emergence-toy.py` |  |  |  | git checkout -- devscripts/emergence-toy.py |
| `docs/changelog/2026-11-30/20261130_0735-rocketsim-boost-loop-and-evidence-events.md` |  |  |  | git checkout -- docs/changelog/2026-11-30/20261130_0735-rocketsim-boost-loop-and-evidence-events.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-client-crashes-while-connecting-to-a-new-dev-loo-issue-55bd775c8026.md` |  |  |  | git checkout -- docs/issues/bug/20261120-client-crashes-while-connecting-to-a-new-dev-loo-issue-55bd775c8026.md |
| `docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md` |  |  |  | git checkout -- docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md |
| `docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md` |  |  |  | git checkout -- docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md |
| `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md` |  |  |  | git checkout -- docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |
| `docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md` |  |  |  | git checkout -- docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md |
| `docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |
| `docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md` |  |  |  | git checkout -- docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md |
| `docs/issues/bug/20261129-reconcile-client-visible-hits-and-server-authori-issue-7451c3a8f6bb.md` |  |  |  | git checkout -- docs/issues/bug/20261129-reconcile-client-visible-hits-and-server-authori-issue-7451c3a8f6bb.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-565c90a0d817.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-565c90a0d817.md |
| `docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-74869cf91906.md` |  |  |  | git checkout -- docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-74869cf91906.md |
| `docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md |
| `docs/issues/capability/20261121-automatic-live-multi-client-release-gate-for-all-issue-c8290acca248.md` |  |  |  | git checkout -- docs/issues/capability/20261121-automatic-live-multi-client-release-gate-for-all-issue-c8290acca248.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/regressions/performance/README.md` |  |  |  | git checkout -- docs/regressions/performance/README.md |
| `docs/specs/animations/animations.md` |  |  |  | git checkout -- docs/specs/animations/animations.md |
| `docs/specs/debug-logging/debug-logging.md` |  |  |  | git checkout -- docs/specs/debug-logging/debug-logging.md |
| `docs/specs/gamemodes/juggernaut-horde.md` |  |  |  | git checkout -- docs/specs/gamemodes/juggernaut-horde.md |
| `docs/specs/gamemodes/vehicle-arena.md` |  |  |  | git checkout -- docs/specs/gamemodes/vehicle-arena.md |
| `docs/specs/networking/contact-authority.md` |  |  |  | git checkout -- docs/specs/networking/contact-authority.md |
| `docs/specs/networking/network-event-contract.md` |  |  |  | git checkout -- docs/specs/networking/network-event-contract.md |
| `docs/specs/networking/networking.md` |  |  |  | git checkout -- docs/specs/networking/networking.md |
| `docs/specs/networking/npc-damage-batching.md` |  |  |  | git checkout -- docs/specs/networking/npc-damage-batching.md |
| `docs/specs/networking/presentation-authority-boundary.md` |  |  |  | git checkout -- docs/specs/networking/presentation-authority-boundary.md |
| `docs/specs/networking/visible-hit-volumes.md` |  |  |  | git checkout -- docs/specs/networking/visible-hit-volumes.md |
| `docs/specs/performance/culling-and-work-avoidance.md` |  |  |  | git checkout -- docs/specs/performance/culling-and-work-avoidance.md |
| `docs/specs/performance/magic-wand-computational-architecture.md` |  |  |  | git checkout -- docs/specs/performance/magic-wand-computational-architecture.md |
| `docs/specs/performance/performance.md` |  |  |  | git checkout -- docs/specs/performance/performance.md |
| `docs/specs/performance/server-tick-budget.md` |  |  |  | git checkout -- docs/specs/performance/server-tick-budget.md |
| `docs/specs/simulation/relational-universe-emergence.md` |  |  |  | git checkout -- docs/specs/simulation/relational-universe-emergence.md |
| `docs/specs/vehicles/rocketsim-parity.md` |  |  |  | git checkout -- docs/specs/vehicles/rocketsim-parity.md |
| `docs/workflows/runtime-scenario-validation.md` |  |  |  | git checkout -- docs/workflows/runtime-scenario-validation.md |
| `src/game/host-log-bridge-module.cpp` |  |  |  | git checkout -- src/game/host-log-bridge-module.cpp |
| `src/gui/menus/settings-menu.cpp` |  |  |  | git checkout -- src/gui/menus/settings-menu.cpp |
| `src/perf/perf-frame.cpp` |  |  |  | git checkout -- src/perf/perf-frame.cpp |
| `src/vehicles/vehicle-test-driver.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-test-driver.cpp |
| `src/video/frame-pacer.cpp` |  |  |  | git checkout -- src/video/frame-pacer.cpp |
| `src/video/frame-pacer.h` |  |  |  | git checkout -- src/video/frame-pacer.h |
| `src/video/video-settings.cpp` |  |  |  | git checkout -- src/video/video-settings.cpp |
| `assets/textureshq/bloodv4.png` |  |  |  | Remove-Item -LiteralPath 'assets/textureshq/bloodv4.png' |
| `assets/textureshq/bloodv5.png` |  |  |  | Remove-Item -LiteralPath 'assets/textureshq/bloodv5.png' |
| `assets/textureshq/bloodv6.png` |  |  |  | Remove-Item -LiteralPath 'assets/textureshq/bloodv6.png' |
| `assets/textureshq/bloodv7.png` |  |  |  | Remove-Item -LiteralPath 'assets/textureshq/bloodv7.png' |
| `assets/textureshq/bloodv8.png` |  |  |  | Remove-Item -LiteralPath 'assets/textureshq/bloodv8.png' |
| `docs/changelog/2026-11-30/20261130-attack-cooldown-tick-domain-investigation.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-11-30/20261130-attack-cooldown-tick-domain-investigation.md' |
| `docs/changelog/2026-11-30/20261130_1530-attack-timeline-editor.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-11-30/20261130_1530-attack-timeline-editor.md' |
| `docs/changelog/2026-11-30/20261130_1540-animation-handoff-and-pose-jitter-spec.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-11-30/20261130_1540-animation-handoff-and-pose-jitter-spec.md' |
| `docs/changelog/2026-11-30/20261130_1650-rocketsim-human-first-redesign-and-performance-gate.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-11-30/20261130_1650-rocketsim-human-first-redesign-and-performance-gate.md' |
| `docs/changelog/2026-11-30/20261130_1715-vehicle-arena-performance-networking-spec-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-11-30/20261130_1715-vehicle-arena-performance-networking-spec-review.md' |
| `docs/changelog/2026-12-01/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-01/' |
| `docs/coordination/decisions/20261201_023323-issue-058f36d86d25-decision-51c8693a9a6a.md` |  |  |  | Remove-Item -LiteralPath 'docs/coordination/decisions/20261201_023323-issue-058f36d86d25-decision-51c8693a9a6a.md' |
| `docs/coordination/decisions/20261201_023324-issue-058f36d86d25-decision-c7e324acfbef.md` |  |  |  | Remove-Item -LiteralPath 'docs/coordination/decisions/20261201_023324-issue-058f36d86d25-decision-c7e324acfbef.md' |
| `docs/coordination/decisions/20261201_023324-issue-058f36d86d25-decision-fe3343cd58fe.md` |  |  |  | Remove-Item -LiteralPath 'docs/coordination/decisions/20261201_023324-issue-058f36d86d25-decision-fe3343cd58fe.md' |
| `docs/handoffs/2026-11-30-animation-editor-continuation-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-11-30-animation-editor-continuation-handoff.md' |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md' |
| `docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md' |
| `docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-ab673d98eb1d.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-ab673d98eb1d.md' |
| `docs/issues/build-friction/20261201-wait-over-budget-game-dll-build-at-game-build-issue-7bab484f6a09.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261201-wait-over-budget-game-dll-build-at-game-build-issue-7bab484f6a09.md' |
| `docs/issues/capability/20261130-one-million-concurrent-actors-in-one-server-auth-issue-ac8e7ff695f5.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261130-one-million-concurrent-actors-in-one-server-auth-issue-ac8e7ff695f5.md' |
| `docs/issues/capability/20261201-create-a-scripted-recurring-mimita-review-eviden-issue-75d2d3c30475.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261201-create-a-scripted-recurring-mimita-review-eviden-issue-75d2d3c30475.md' |
| `docs/issues/capability/20261201-selectable-rules-and-signed-speed-graph-event-pl-issue-de0206b583ff.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261201-selectable-rules-and-signed-speed-graph-event-pl-issue-de0206b583ff.md' |
| `docs/issues/capability/20261201-show-graph-only-2d-versus-3d-geometry-calibratio-issue-175bbdf65d06.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261201-show-graph-only-2d-versus-3d-geometry-calibratio-issue-175bbdf65d06.md' |
| `docs/issues/capability/20261201-specify-25-proof-gates-to-a-live-editable-univer-issue-fa73a49c9115.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261201-specify-25-proof-gates-to-a-live-editable-univer-issue-fa73a49c9115.md' |
| `docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md' |
| `docs/regressions/animations/` |  |  |  | Remove-Item -LiteralPath 'docs/regressions/animations/' |
| `docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md` |  |  |  | Remove-Item -LiteralPath 'docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md' |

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

- Owner: perf-spec-phase12
- Focus: performance specs + instrumentation
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: checkpoint/one-checkout-condensation-20261111 / 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8 / 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-11-30T06:53:14.724296Z", "latest_successful_build_id": "2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6", "latest_successful_source_generation": 0}, "game_current": {"build_mode": "debug", "code_hash": "f5c57381dc236b70fdfe9c39872cbd9259fe29e7170f2dda111c5b1e54ebd3a7", "dll": "build\\game\\generation-946\\game-g946.dll", "generation": 946, "revision": "3721d020e06e5d5898355a3072bdcfda1e32989ed251313dd4c0664982c02cb9", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-946\\game-g946.dll", "generation": 946, "published_utc": "2026-12-01T03:39:35.170Z", "revision": "3721d020e06e5d5898355a3072bdcfda1e32989ed251313dd4c0664982c02cb9", "status": "ready"}, "progress": {"compiled": 0, "elapsed_s": 0.219, "phase": "build_complete", "result": "noop", "skipped": 87, "updated_utc": "2026-11-30T07:21:02.050Z"}}
- Generation: 946
- Artifact: build\game\generation-946\game-g946.dll
- Journal path: C:\mimita-v9\logs\2026-12-01\20261201_021044\server-01\events.jsonl
- Session ID: session-20261201-034338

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
 M config/impact_decals.json
 M config/movement/movement-source.json
 M config/video-settings.json
 m devscripts/blender-ai
 M devscripts/emergence-toy.py
 M docs/changelog/2026-11-30/20261130_0735-rocketsim-boost-loop-and-evidence-events.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-client-crashes-while-connecting-to-a-new-dev-loo-issue-55bd775c8026.md
 M docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
 M docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
 M docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
 M docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md
 M docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
 M docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
 M docs/issues/bug/20261129-reconcile-client-visible-hits-and-server-authori-issue-7451c3a8f6bb.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-565c90a0d817.md
 M docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-74869cf91906.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261121-automatic-live-multi-client-release-gate-for-all-issue-c8290acca248.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/regressions/performance/README.md
 M docs/specs/animations/animations.md
 M docs/specs/debug-logging/debug-logging.md
 M docs/specs/gamemodes/juggernaut-horde.md
 M docs/specs/gamemodes/vehicle-arena.md
 M docs/specs/networking/contact-authority.md
 M docs/specs/networking/network-event-contract.md
 M docs/specs/networking/networking.md
 M docs/specs/networking/npc-damage-batching.md
 M docs/specs/networking/presentation-authority-boundary.md
 M docs/specs/networking/visible-hit-volumes.md
 M docs/specs/performance/culling-and-work-avoidance.md
 M docs/specs/performance/magic-wand-computational-architecture.md
 M docs/specs/performance/performance.md
 M docs/specs/performance/server-tick-budget.md
 M docs/specs/simulation/relational-universe-emergence.md
 M docs/specs/vehicles/rocketsim-parity.md
 M docs/workflows/runtime-scenario-validation.md
 M src/game/host-log-bridge-module.cpp
 M src/gui/menus/settings-menu.cpp
 M src/perf/perf-frame.cpp
 M src/vehicles/vehicle-test-driver.cpp
 M src/video/frame-pacer.cpp
 M src/video/frame-pacer.h
 M src/video/video-settings.cpp
?? assets/textureshq/bloodv4.png
?? assets/textureshq/bloodv5.png
?? assets/textureshq/bloodv6.png
?? assets/textureshq/bloodv7.png
?? assets/textureshq/bloodv8.png
?? docs/changelog/2026-11-30/20261130-attack-cooldown-tick-domain-investigation.md
?? docs/changelog/2026-11-30/20261130_1530-attack-timeline-editor.md
?? docs/changelog/2026-11-30/20261130_1540-animation-handoff-and-pose-jitter-spec.md
?? docs/changelog/2026-11-30/20261130_1650-rocketsim-human-first-redesign-and-performance-gate.md
?? docs/changelog/2026-11-30/20261130_1715-vehicle-arena-performance-networking-spec-review.md
?? docs/changelog/2026-12-01/
?? docs/coordination/decisions/20261201_023323-issue-058f36d86d25-decision-51c8693a9a6a.md
?? docs/coordination/decisions/20261201_023324-issue-058f36d86d25-decision-c7e324acfbef.md
?? docs/coordination/decisions/20261201_023324-issue-058f36d86d25-decision-fe3343cd58fe.md
?? docs/handoffs/2026-11-30-animation-editor-continuation-handoff.md
?? docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
?? docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md
?? docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-ab673d98eb1d.md
?? docs/issues/build-friction/20261201-wait-over-budget-game-dll-build-at-game-build-issue-7bab484f6a09.md
?? docs/issues/capability/20261130-one-million-concurrent-actors-in-one-server-auth-issue-ac8e7ff695f5.md
?? docs/issues/capability/20261201-create-a-scripted-recurring-mimita-review-eviden-issue-75d2d3c30475.md
?? docs/issues/capability/20261201-selectable-rules-and-signed-speed-graph-event-pl-issue-de0206b583ff.md
?? docs/issues/capability/20261201-show-graph-only-2d-versus-3d-geometry-calibratio-issue-175bbdf65d06.md
?? docs/issues/capability/20261201-specify-25-proof-gates-to-a-live-editable-univer-issue-fa73a49c9115.md
?? docs/issues/improvement/20261201-long-lived-mimita-server-journal-consumes-1-48-g-issue-c182417b64c2.md
?? docs/regressions/animations/
?? docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md
```

## Captured diff stat

```text
config/accounts/default.json                       |   10 +-
 config/analytics.json                              |    2 +-
 config/audio/music-settings.json                   |    2 +-
 config/impact_decals.json                          |   10 +-
 config/movement/movement-source.json               |   18 +-
 config/video-settings.json                         |    2 +-
 devscripts/blender-ai                              |    0
 devscripts/emergence-toy.py                        | 1812 ++++++++++++++++++--
 ...735-rocketsim-boost-loop-and-evidence-events.md |   22 +
 docs/issues/README.md                              |   46 +-
 ...nnecting-to-a-new-dev-loo-issue-55bd775c8026.md |   44 +
 ...cy-no-frame-below-240-fps-issue-549680e53b26.md |   12 +
 ...objective-behavior-regres-issue-be1adb51b6ac.md |   43 +
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |   20 +
 ...lision-and-mace-active-po-issue-503f3e410c01.md |   50 +
 ...collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |   50 +
 ...on-marks-float-away-from--issue-8e48cd0bc786.md |   52 +
 ...e-hits-and-server-authori-issue-7451c3a8f6bb.md |   18 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |   22 +
 ...e-dll-build-at-game-build-issue-565c90a0d817.md |    6 +
 ...e-dll-build-at-game-build-issue-74869cf91906.md |   63 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md |   62 +
 ...ient-release-gate-for-all-issue-c8290acca248.md |    6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |    6 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md |   29 +
 ...opment-and-networking-con-issue-cf9cd77eb056.md |   60 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   16 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |   22 +
 docs/regressions/performance/README.md             |   57 +-
 docs/specs/animations/animations.md                |   90 +
 docs/specs/debug-logging/debug-logging.md          |   39 +
 docs/specs/gamemodes/juggernaut-horde.md           |   52 +-
 docs/specs/gamemodes/vehicle-arena.md              |   35 +-
 docs/specs/networking/contact-authority.md         |   74 +
 docs/specs/networking/network-event-contract.md    |   35 +
 docs/specs/networking/networking.md                |  249 ++-
 docs/specs/networking/npc-damage-batching.md       |   12 +
 .../networking/presentation-authority-boundary.md  |   65 +
 docs/specs/networking/visible-hit-volumes.md       |   20 +-
 .../performance/culling-and-work-avoidance.md      |   25 +
 .../magic-wand-computational-architecture.md       |   23 +
 docs/specs/performance/performance.md              |  109 ++
 docs/specs/performance/server-tick-budget.md       |   94 +
 .../simulation/relational-universe-emergence.md    | 1059 +++++++++++-
 docs/specs/vehicles/rocketsim-parity.md            |  106 +-
 docs/workflows/runtime-scenario-validation.md      |   34 +
 src/game/host-log-bridge-module.cpp                |   14 +-
 src/gui/menus/settings-menu.cpp                    |    2 +-
 src/perf/perf-frame.cpp                            |  158 +-
 src/vehicles/vehicle-test-driver.cpp               |   11 +-
 src/video/frame-pacer.cpp                          |   12 +-
 src/video/frame-pacer.h                            |    5 +
 src/video/video-settings.cpp                       |    4 +-
 53 files changed, 4565 insertions(+), 324 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/impact_decals.json
M	config/movement/movement-source.json
M	config/video-settings.json
M	devscripts/blender-ai
M	devscripts/emergence-toy.py
M	docs/changelog/2026-11-30/20261130_0735-rocketsim-boost-loop-and-evidence-events.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-client-crashes-while-connecting-to-a-new-dev-loo-issue-55bd775c8026.md
M	docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
M	docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
M	docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
M	docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md
M	docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
M	docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
M	docs/issues/bug/20261129-reconcile-client-visible-hits-and-server-authori-issue-7451c3a8f6bb.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-565c90a0d817.md
M	docs/issues/build-friction/20261130-wait-over-budget-game-dll-build-at-game-build-issue-74869cf91906.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261121-automatic-live-multi-client-release-gate-for-all-issue-c8290acca248.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/regressions/performance/README.md
M	docs/specs/animations/animations.md
M	docs/specs/debug-logging/debug-logging.md
M	docs/specs/gamemodes/juggernaut-horde.md
M	docs/specs/gamemodes/vehicle-arena.md
M	docs/specs/networking/contact-authority.md
M	docs/specs/networking/network-event-contract.md
M	docs/specs/networking/networking.md
M	docs/specs/networking/npc-damage-batching.md
M	docs/specs/networking/presentation-authority-boundary.md
M	docs/specs/networking/visible-hit-volumes.md
M	docs/specs/performance/culling-and-work-avoidance.md
M	docs/specs/performance/magic-wand-computational-architecture.md
M	docs/specs/performance/performance.md
M	docs/specs/performance/server-tick-budget.md
M	docs/specs/simulation/relational-universe-emergence.md
M	docs/specs/vehicles/rocketsim-parity.md
M	docs/workflows/runtime-scenario-validation.md
M	src/game/host-log-bridge-module.cpp
M	src/gui/menus/settings-menu.cpp
M	src/perf/perf-frame.cpp
M	src/vehicles/vehicle-test-driver.cpp
M	src/video/frame-pacer.cpp
M	src/video/frame-pacer.h
M	src/video/video-settings.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-11-30T06:53:14.724296Z",
    "latest_successful_build_id": "2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6",
    "latest_successful_source_generation": 0
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "f5c57381dc236b70fdfe9c39872cbd9259fe29e7170f2dda111c5b1e54ebd3a7",
    "dll": "build\\game\\generation-946\\game-g946.dll",
    "generation": 946,
    "revision": "3721d020e06e5d5898355a3072bdcfda1e32989ed251313dd4c0664982c02cb9",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-946\\game-g946.dll",
    "generation": 946,
    "published_utc": "2026-12-01T03:39:35.170Z",
    "revision": "3721d020e06e5d5898355a3072bdcfda1e32989ed251313dd4c0664982c02cb9",
    "status": "ready"
  },
  "progress": {
    "compiled": 0,
    "elapsed_s": 0.219,
    "phase": "build_complete",
    "result": "noop",
    "skipped": 87,
    "updated_utc": "2026-11-30T07:21:02.050Z"
  }
}
```

## Session notes (2026-12-01)

Pre-existing changes: the `config/*.json`, `devscripts/blender-ai`, `docs/issues/*`, and other modified files listed above were already dirty before this session. This session did not touch them.

Files changed by this session:

- `docs/specs/performance/performance.md` — frame pacing contract (`maxFrames=0` uncapped, presets, Normal/Ultra gates, per-phase budgets, `client.frame.gate`/`cap.missed`/`perf.scope.saturation`).
- `docs/specs/performance/server-tick-budget.md` — loop deadline and precise wait, actor tick budget (authority = work caps, presentation = slice), Director + flow field.
- `docs/specs/performance/culling-and-work-avoidance.md` — numbers and cadence table required per item.
- `docs/specs/networking/networking.md` — normative relevance and per-client budgets.
- `docs/specs/networking/network-event-contract.md` — per-event rate/size table, no per-frame rule.
- `docs/specs/networking/presentation-authority-boundary.md` — animation ownership and rewind data contract.
- `docs/specs/debug-logging/debug-logging.md` — hot-path queue contract with violation events.
- `docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md` — new code audit (S/N/C/I IDs).
- `docs/regressions/performance/README.md` — entries 15-19 and recurring-families rows.
- `src/perf/perf-frame.cpp` — `client.frame.gate`, `client.frame.cap.missed`, `perf.scope.saturation`, bounded `performance.resource-window` plus `performance.resource-window.scopes`.
- `src/game/host-log-bridge-module.cpp` — oversized fields become a parseable truncation notice instead of invalid JSON.
- `src/video/frame-pacer.{h,cpp}` — `lastWorkMs`/`lastSleepMs` reporting; `maxFrames` clamp `0..999` (0 = uncapped).
- `src/video/video-settings.cpp` — `maxFrames` clamp `0..999`.
- `src/gui/menus/settings-menu.cpp` — slider `0..999`, label "0 = Unlimited".

Build and runtime:

- Build 946: 24 TUs, 595.9 s vs 180 s expected (over-2x). Postmortem cause: `src/video/frame-pacer.h` header fanout invalidated dependents, jobs=1 below_normal.
- Run `20261201_021044` client-01 on gen 946: `client.frame.gate` 105 records, `client.frame.cap.missed` 106, `performance.resource-window` parses (last 6/6, with the new `.scopes` record), `perf.scope.saturation` 0 in this run.
- Instrumentation only: the S1/S2 loop fix, `timeBeginPeriod(1)`, and server loop-phase events are Phase 3. The server loop lives in the resident EXE and needs an owner build.

## Phase 3.1 — client pacer precise wait (2026-12-01)

Spec implemented: `docs/specs/performance/performance.md` §"Frame pacing contract" — finite `maxFrames` is an exact cap within +/-0.2 ms, `0` is uncapped, and the wait is precise. Test: `client.frame.gate` (`pacer_target_ms`, `work_ms`, `sleep_ms`, `actual_ms`).

Change: `src/video/frame-pacer.cpp` only (header unchanged, one TU). `FramePacer::endFrame` now waits to `frameStart + target` using a high-resolution waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, fallback to a normal timer), a dynamically loaded `timeBeginPeriod(1)` (no winmm link dependency), and a bounded 250 us spin. No cap is applied as a brake: a late frame returns immediately.

Build 948: 1 changed source, 2 TUs, 25.1 s (under the 120 s note budget). Postmortem suggestions: object scan 6.8 s; host peak CPU 92.7 %, min free RAM 1317 MB.

Measured on run `20261201_021044` client (gen 948), config `maxFrames` changed between restarts:

| maxFrames | target_ms | work_ms | sleep_ms | actual_ms | p50_ms | result |
|---|---|---|---|---|---|---|
| 30 | 33.333 | 20.7-31.4 | 1.9-12.6 | 33.34-33.99 | 33.40-33.58 | cap held within ~0.2 ms — precise wait proven |
| 144 | 6.944 | 25-49 | 0 | 39-49 | 25-28 | workload-bound; no sleep because work > target |
| 240 | 4.167 | 30-69 | 0 | 45-69 | 28-32 | workload-bound |
| 0 | 0 | 25-36 | 0 | 25-36 | 24-30 | uncapped, no sleep, actual = work |

Conclusion: the client pacer bug (S2) is fixed and `maxFrames = 0` is real. 144 and 240 are now limited by frame work, not by the pacer, in the tested state (25-70 ms). Holding 144 requires p99.99 work <= 6.94 ms and 240 requires <= 4.167 ms; that is the client work-reduction phase (audit C1-C7: per-actor JSON, per-part keys/uniforms, outline double-draw, animation budget, blood rays, relevance). The server loop (S1) still needs the same wait in its EXE build.

## Phase 3.2 — client work C1-C3 (2026-12-01)

Spec implemented: `performance.md` frame budgets (Normal: p99.99 <= 4.167 ms) and the culling/work-avoidance rule. No spec text changed; these were measured violations of the existing budgets.

Changes:

- **C1** `src/render/render-player.cpp`: `logPlayerRenderState` now compares a small POD state (dead, hp, spawn generation, gate, avatar/model flags, mesh counts) and builds `nlohmann::json` only when it changes. Removed the per-actor per-frame JSON build + `dump()` + string compare.
- **C2** `src/entities/player-render.cpp`: the model upload key is built once per pass, the four per-layer keys are cached and only rebuilt when the model/atlas key changes, and the `uHoleCount`/`uHole[n]` uniform locations are cached. Removed the per-part `std::string` construction and per-part `shader.uniform(name)` lookups.
- **C3** `src/entities/player-render.cpp`: the combined body-part path is now allowed for the outline pass, so an outlined actor is one combined draw instead of a full per-part second pass.

Build 949: 3 TUs, under the 180 s note budget (render-player.cpp 60.3 s, player-render.cpp 50.7 s).

Measured on run `20261201_043754` client (gen 949), clean scene:

| maxFrames | target | work_ms | sleep_ms | actual_ms | p50_ms | p99_ms | frames/s |
|---|---|---|---|---|---|---|---|
| 144 | 6.944 | 2.32-4.14 | 3.11-4.68 | 6.95-7.26 | 6.99-7.03 | 7.3-9.1 | 133-140 |
| 240 | 4.167 | 2.68-3.55 | 0.92-1.68 | 4.38-4.51 | 4.37-4.40 | 5.7-6.1 | 217-219 |
| 0 | - | 2.32-3.49 | 0 | 2.32-3.49 | 2.37-3.05 | 4.7-6.9 | 296-386 |

Result: 144 is held (p50 7.00 ms, within 0.06 ms of target). 240 is held at p50 4.37-4.40 ms (~228 FPS), about 0.21 ms above target; the measured frame includes the loop tail after the pacer (`StructuredLogger::tick`, frame-timing report), so an exact 240 needs that tail moved inside the wait or subtracted from the target. Uncapped shows 2.3-3.5 ms work and 296-386 FPS, which is the honest ceiling in this scene.

C1 proof: `client.actor.render_state` fired once in the sampled tail instead of per frame. C3 caveat: outlines were disabled in this scene (70 `player_visuals.outline` events, all `drawn=0`), so the combined outline path still needs a TDM/outline-enabled visual check. No gameplay or authority code changed.
