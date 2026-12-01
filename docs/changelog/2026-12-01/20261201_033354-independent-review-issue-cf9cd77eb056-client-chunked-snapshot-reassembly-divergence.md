// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Independent review issue-cf9cd77eb056: client chunked-snapshot reassembly divergence

# Task

- Task ID: session-20261201-033351
- Session ID: session-20261201-033351
- Owner: issue-review-sweeper
- Focus: issue review, networking observability, coordination
- Summary: Read-only bounded issue review of issue-cf9cd77eb056 on the live jugger_horde run 20261201_021044 (gen 945). Found a client chunked-snapshot reassembly timeout where the client received 5 of 17 chunks while the server logged 17 chunks/34 sent/0 failed; the client journal then ended with no dev-loop stop/exit record, the horde status was consistent with the client having left, related_build remained gen 446 (~499 generations stale), proof list stayed empty, and client-window-health is still unimplemented. Appended one append-only issue review and one process proposal to issue-91e3384b219b. No source, config, build, or runtime change.
- Status: review appended; no code changed
- Date, time, timezone: 2026-12-01T03:33:54+00:00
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

- Owner: issue-review-sweeper
- Focus: issue review, networking observability, coordination
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: checkpoint/one-checkout-condensation-20261111 / 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8 / 97a0bf89e57c8d9316247ed09e0331c59dd4b0a8
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-11-30T06:53:14.724296Z", "latest_successful_build_id": "2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6", "latest_successful_source_generation": 0}, "game_current": {"build_mode": "debug", "code_hash": "8bbc9da78979f6acab8509bffc913fb5971b70c6edc01accff6d7831d2625aca", "dll": "build\\game\\generation-945\\game-g945.dll", "generation": 945, "revision": "2ef2a884feade8d9e8640732c6f51b1188d79fe16feea793c80e0cf479157858", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-945\\game-g945.dll", "generation": 945, "published_utc": "2026-11-30T15:20:57.714Z", "revision": "2ef2a884feade8d9e8640732c6f51b1188d79fe16feea793c80e0cf479157858", "status": "ready"}, "progress": {"compiled": 0, "elapsed_s": 0.219, "phase": "build_complete", "result": "noop", "skipped": 87, "updated_utc": "2026-11-30T07:21:02.050Z"}}
- Generation: 945
- Artifact: build\game\generation-945\game-g945.dll
- Journal path: C:\mimita-v9\logs\2026-12-01\20261201_021044\server-01\events.jsonl
- Session ID: session-20261201-033351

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
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |   14 +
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
 53 files changed, 4559 insertions(+), 324 deletions(-)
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
    "code_hash": "8bbc9da78979f6acab8509bffc913fb5971b70c6edc01accff6d7831d2625aca",
    "dll": "build\\game\\generation-945\\game-g945.dll",
    "generation": 945,
    "revision": "2ef2a884feade8d9e8640732c6f51b1188d79fe16feea793c80e0cf479157858",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-945\\game-g945.dll",
    "generation": 945,
    "published_utc": "2026-11-30T15:20:57.714Z",
    "revision": "2ef2a884feade8d9e8640732c6f51b1188d79fe16feea793c80e0cf479157858",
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
