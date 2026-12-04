// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Passive build observation

# Task

- Task ID: work-58b9abc9a264
- Session ID: work-58b9abc9a264
- Owner: Codex
- Focus: Build time observability and request-to-ready latency
- Summary: Passively captured partial evidence from live DLL attempt game-dll-20261203T204714990083Z-57450b; no build controls, setting changes, or source edits. Goal remains active pending no-op, single-.cpp, and header build classes.
- Status: NOT_APPLICABLE
- Date, time, timezone: 2026-12-03T20:54:18+00:00
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf

# Pre-existing changes

- Exact status output: captured in the automatic evidence block. The shared checkout had 43 pre-existing modified/untracked paths from concurrent work; none were edited here. The `src/network/server-gamemode.cpp` input belongs to the active build context.
- Files not created or modified by this session: all paths listed in the captured status except this changelog and the coordinator-appended observation in `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-4cf71687bcb1.md`.

# Requested behavior

- Passively observe normal dev-loop builds and record build ID, waiting, scan, compile, link, validation, publication, per-file queue/compile, reuse/pending counts, changed-header fan-out, and CPU/RAM pressure.
- Do not trigger, stop, or retune builds to collect data. After no-op, single-`.cpp`, and header samples, add only missing typed timing at its stage owner, show it in the dashboard, and compare the next matching build.
- Targets: no-op under 1 s; warm-cache single-`.cpp` edit without shared-header fan-out under 10 s; report which build classes reach sub-1-second timing.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/build-time-observability.md`, `docs/specs/dev-loop/build-performance-budget.md`, `docs/specs/dev-loop/dashboard.md`, `docs/specs/dev-loop/system-resource-measurement.md`, `docs/specs/dev-loop/agent-lanes-build-authority.md`, `docs/specs/dev-loop/change-to-evidence-latency.md`.
- Exact requirements: monotonic stage timing; per-translation-unit queue and compile records; cache counts and header fan-out; typed host-resource samples; dashboard display; no-op and warm incremental budgets.
- Why the change follows the specification: this activation made no source or build-setting changes. It read the existing attempt stream and progress snapshot and appended an evidence-backed observation to the existing over-budget wait issue.
- Conflicts or decisions: none. This active attempt is mixed/multi-file work with 54 compile tasks pending, so it is not a valid single-`.cpp` under-10-second comparison.

# Exact implementation changes

## File: `path/to/file`

- Lines/functions/headings: no source or specification files edited. The existing issue discussion was appended through `agent-coord issue suggest`.
- Old content or behavior: not applicable.
- New content or behavior: the issue now records the current DLL attempt ID and generation alongside the over-budget wait; it notes the stale EXE build identity in the auto-generated wait evidence.
- Reason: preserve the relationship between the wait occurrence and its active DLL attempt.
- Why unrelated behavior is preserved: no compiler inputs, settings, processes, or dashboard behavior were changed.

## Passive build sample

- Attempt: `game-dll-20261203T204714990083Z-57450b`, generation 998, request `build-request-0a1fcaecccab`, source revision `c3dcd5fb2299fcec7cbc8b04c6974aab3ca6d00af358a982ff69cd340fa73a7d`.
- Context/stream/resource records: `.dev/build-timings/game-dll-20261203T204714990083Z-57450b.context.json`, `.dev/build-timings/game-dll-20261203T204714990083Z-57450b.jsonl`, `.dev/build-timings/game-dll-20261203T204714990083Z-57450b.resource.jsonl`.
- Observation window: attempt start `2026-12-03T20:47:14.990Z`; terminal `2026-12-03T20:55:03.167Z`. Request-to-terminal result was 468.177 s. No DLL was published; the prior ready generation remained 993.
- Workload classification: one `.cpp` in the reported `changed_paths`, but not a qualifying warm single-file sample: 56 units compiled, 610 reused, and the build failed link. The attempt note also described 16 compiler inputs. Changed-header fan-out was null/unavailable.
- Measured phases: first useful worker output at about +6.18 s; changed-source preflight 49.812 s; object-cache scan 3.935 s; compile phase 401.801 s; link phase 6.089 s and failed; publish 0 s. Total worker time was 462.931 s. No ready DLL was produced, so request-to-ready latency is unavailable; request-to-failure was 468.177 s.
- Per-file timing: `src/network/server-gamemode.cpp` compile 49,440.211 ms, queue wait 0.362 ms. `src/network/server-packets.cpp` was the slowest later TU at 283.154 s with 1.687 ms queue wait. Largest queued wait was `src/replay/replay-export-ffmpeg.cpp` at 385,819.096 ms; its compile was 10.259 s. Compile time summed over TUs was 3,514.017 s; queue wait mean/max were 258.809/385.819 s.
- Cache counts: 56 compiled, 610 reused/skipped, 0 pending at terminal, from 666 total units. Header fan-out was not available in this attempt summary.
- Resource summary: 454 one-second samples; mean host CPU 86.174%, peak 100%, minimum available RAM 300.6 MB. During the live run, worker capacity changed 10→1→10 as host saturation and memory-aware limits changed. Point samples are not used in place of the final mean/peak/minimum.
- Link failed with undefined `serverRequestPlayerCarSpawn`, `isVehicleArenaMode`, and `serverResetSeatPolicyForPlayer`. `rg` found definitions in `src/network/vehicle-networking.cpp`, which was among the compiled units. No cache/source change was made; the owner received a bounded cross-agent signal.
- Largest measured cause for this attempt: compile wall time, with very high per-TU queue waits and host pressure. This is not the requested small-edit class; no-op, warm single-`.cpp` without shared-header fan-out, and header-edit classes remain unobserved.
- No-op, single-`.cpp` without shared-header fan-out, and header-edit classes were not observed in this activation. No budget conclusion can be made from this sample.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `AGENTS.md` |  |  |  | git checkout -- AGENTS.md |
| `config/disasters/survive/avalanche/config.json` |  |  |  | git checkout -- config/disasters/survive/avalanche/config.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/npc-difficulty.json` |  |  |  | git checkout -- config/npc-difficulty.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev_loop/gui.py` |  |  |  | git checkout -- devscripts/dev_loop/gui.py |
| `docs/ROUTER.md` |  |  |  | git checkout -- docs/ROUTER.md |
| `docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md` |  |  |  | git checkout -- docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md |
| `docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md` |  |  |  | git checkout -- docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md |
| `docs/handoffs/2026-12-03-session-lifecycle-continuation.md` |  |  |  | git checkout -- docs/handoffs/2026-12-03-session-lifecycle-continuation.md |
| `docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md` |  |  |  | git checkout -- docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md |
| `docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md` |  |  |  | git checkout -- docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md |
| `docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md` |  |  |  | git checkout -- docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md` |  |  |  | git checkout -- docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md |
| `docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md |
| `docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md |
| `docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md` |  |  |  | git checkout -- docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md |
| `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md |
| `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/gamemodes/disaster-primitives.md` |  |  |  | git checkout -- docs/specs/gamemodes/disaster-primitives.md |
| `docs/specs/gamemodes/vehicle-arena.md` |  |  |  | git checkout -- docs/specs/gamemodes/vehicle-arena.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/npc-behavior/npc-tuning-inventory.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-tuning-inventory.md |
| `src/gamemode/disaster-package.cpp` |  |  |  | git checkout -- src/gamemode/disaster-package.cpp |
| `src/gamemode/disaster-primitives.cpp` |  |  |  | git checkout -- src/gamemode/disaster-primitives.cpp |
| `src/gamemode/disaster-primitives.h` |  |  |  | git checkout -- src/gamemode/disaster-primitives.h |
| `src/network/multiplayer-physical-entities.cpp` |  |  |  | git checkout -- src/network/multiplayer-physical-entities.cpp |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/network/physical-entity-replication.cpp` |  |  |  | git checkout -- src/network/physical-entity-replication.cpp |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `src/npc/npc-behavior.cpp` |  |  |  | git checkout -- src/npc/npc-behavior.cpp |
| `src/npc/npc-combat.cpp` |  |  |  | git checkout -- src/npc/npc-combat.cpp |
| `src/npc/npc-navigator.cpp` |  |  |  | git checkout -- src/npc/npc-navigator.cpp |
| `src/npc/npc-technique-tuning.h` |  |  |  | git checkout -- src/npc/npc-technique-tuning.h |
| `src/npc/npc-traversal.cpp` |  |  |  | git checkout -- src/npc/npc-traversal.cpp |
| `src/npc/npc.cpp` |  |  |  | git checkout -- src/npc/npc.cpp |
| `config/coverage/npc-tuning-literals.json` |  |  |  | Remove-Item -LiteralPath 'config/coverage/npc-tuning-literals.json' |
| `devscripts/check-npc-tuning-literals.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/check-npc-tuning-literals.py' |
| `devscripts/dev-profiles/survive-core.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/dev-profiles/survive-core.json' |
| `devscripts/npc-tune.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/npc-tune.py' |
| `docs/changelog/2026-12-03/20261203_204811-npc-phase-1-human-editable-json-tuning-3d-level-navigation-and-comment-preserving-writer.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-03/20261203_204811-npc-phase-1-human-editable-json-tuning-3d-level-navigation-and-comment-preserving-writer.md' |
| `docs/changelog/2026-12-03/20261203_2055-never-wait-build-gate-opencode.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-03/20261203_2055-never-wait-build-gate-opencode.md' |
| `docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-494144c862c7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-494144c862c7.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-4cf71687bcb1.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-4cf71687bcb1.md' |
| `docs/issues/improvement/20261203-replace-main-agent-build-waiting-with-a-first-cl-issue-15e04a1c9d6e.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261203-replace-main-agent-build-waiting-with-a-first-cl-issue-15e04a1c9d6e.md' |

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

- Focused skill paths and results: `docs/skills/documentation-checker-v1.md` reviewed; no specification edit made. `docs/operations/task-completion/task-completion.md` reviewed for the single-changelog rule.
- Tests and exact commands: no tests run, as requested. Read-only inspection used `python devscripts/dev-loop.py --status --no-coord`, `Get-Process`, and Python JSONL/JSON reads of the attempt files above.
- Build status: failed at link after 468.177 s; the existing attempt postmortem was read. No build was started or stopped by this session.
- Runtime or hot-reload evidence: none; no runtime validation was attempted.
- Output files: this changelog; the existing build-friction issue discussion received the evidence update.

# Measured evidence

- Before values: no matched no-op, single-`.cpp`, or header baseline in this activation.
- After values: mixed large build reached terminal failure; no ready-DLL latency. Final phase/resource measurements are recorded above.
- Timestamps: canonical UTC timestamps are recorded in the attempt stream and sample section above.
- Tick/frame/network measurements: not applicable to build timing.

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

- Owner: Codex
- Focus: Build time observability and request-to-ready latency
- Files to check: `.dev/build-timings/game-dll-20261203T204714990083Z-57450b.json`, its `.jsonl` and `.resource.jsonl`, `build/game/progress.json`, and matching over-budget wait issue `issue-4cf71687bcb1`.
- What another agent should not redo: do not classify this mixed/large attempt as a small `.cpp` latency sample or duplicate the stale wait/build-ID observation already appended to the issue.
- Next exact step: review any owner response to the link-failure signal; keep build behavior unchanged. Then observe naturally occurring no-op, warm single-`.cpp`, and header builds. Add a measurement only if one of those records demonstrates a missing typed field or dashboard view.

# Automatic evidence

- Branch/base/final: checkpoint/one-checkout-condensation-20261111 / 5803d2b7393b25a00df5ad488db1d2aac06cdbcf / 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-02T11:50:21.385428Z", "latest_successful_build_id": "2026-12-02T11:50:21.385428Z:2ebde52820fbe42c290db210dc9033ba0d8bea6b4865ac92ca22940ba8cb37c5", "latest_successful_source_generation": 19}, "game_current": {"build_mode": "debug", "code_hash": "e4cb7eb00d71962aa45b2386f865361d232d63fef8275b172b7ee9d054368047", "dll": "build\\game\\generation-993\\game-g993.dll", "generation": 993, "revision": "a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-993\\game-g993.dll", "generation": 993, "published_utc": "2026-12-03T19:45:13.950Z", "revision": "a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1", "status": "ready"}, "progress": {"elapsed_s": 104.614, "phase": "compiling", "updated_utc": "2026-12-03T19:03:14.937Z"}}
- Generation: 993
- Artifact: build\game\generation-993\game-g993.dll
- Journal path: C:\mimita-v9\logs\2026-12-03\20261203_193622_01\dev-loop\events.jsonl
- Session ID: work-58b9abc9a264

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
M AGENTS.md
 M config/disasters/survive/avalanche/config.json
 M config/hot-reload/packet-ledger.json
 M config/npc-difficulty.json
 m devscripts/blender-ai
 M devscripts/dev_loop/gui.py
 M docs/ROUTER.md
 M docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md
 M docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md
 M docs/handoffs/2026-12-03-session-lifecycle-continuation.md
 M docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md
 M docs/issues/README.md
 M docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md
 M docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md
 M docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md
 M docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
 M docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md
 M docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
 M docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/gamemodes/disaster-primitives.md
 M docs/specs/gamemodes/vehicle-arena.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/npc-behavior/npc-tuning-inventory.md
 M src/gamemode/disaster-package.cpp
 M src/gamemode/disaster-primitives.cpp
 M src/gamemode/disaster-primitives.h
 M src/network/multiplayer-physical-entities.cpp
 M src/network/multiplayer-tick.cpp
 M src/network/physical-entity-replication.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-npcs.cpp
 M src/npc/npc-behavior.cpp
 M src/npc/npc-combat.cpp
 M src/npc/npc-navigator.cpp
 M src/npc/npc-technique-tuning.h
 M src/npc/npc-traversal.cpp
 M src/npc/npc.cpp
?? config/coverage/npc-tuning-literals.json
?? devscripts/check-npc-tuning-literals.py
?? devscripts/dev-profiles/survive-core.json
?? devscripts/npc-tune.py
?? docs/changelog/2026-12-03/20261203_204811-npc-phase-1-human-editable-json-tuning-3d-level-navigation-and-comment-preserving-writer.md
?? docs/changelog/2026-12-03/20261203_2055-never-wait-build-gate-opencode.md
?? docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md
?? docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-494144c862c7.md
?? docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-4cf71687bcb1.md
?? docs/issues/improvement/20261203-replace-main-agent-build-waiting-with-a-first-cl-issue-15e04a1c9d6e.md
```

## Captured diff stat

```text
AGENTS.md                                          |  15 ++
 config/disasters/survive/avalanche/config.json     |   8 +-
 config/hot-reload/packet-ledger.json               |  96 ++++----
 config/npc-difficulty.json                         |   5 +
 devscripts/blender-ai                              |   0
 devscripts/dev_loop/gui.py                         |   9 +-
 docs/ROUTER.md                                     |   2 +-
 .../20261203_1928-rl-controls-trigger-and-pad.md   |   3 +
 .../20261203_2020-session-lifecycle-invariants.md  |  18 +-
 .../2026-12-03-session-lifecycle-continuation.md   |  21 +-
 ...26-12-03-survive-disaster-primitives-handoff.md |   7 +-
 docs/issues/README.md                              |  21 +-
 ...grades-under-high-cpu-or--issue-2a5c5da53565.md |   8 +
 ...-observes-active-phase-wh-issue-d2a8614db704.md |  48 ++++
 ...ed-run-rl-arena-player-sp-issue-5874787922c2.md |  26 ++
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  15 ++
 ...e-dll-build-at-game-build-issue-604ef1363e3e.md |  26 ++
 ...itives-runtime-avalanche--issue-18d36b1868bd.md |  64 +++++
 ...isasters-core-first-playa-issue-397c6c6d0e90.md |  16 ++
 ...e-live-editable-and-npcs--issue-efeaa9effcc3.md | 271 +++++++++++++++++++++
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |  10 +
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  46 ++++
 ...-and-build-to-proof-links-issue-b396205aaecf.md |  12 +
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |  18 ++
 docs/specs/dev-loop/dashboard.md                   |  14 +-
 docs/specs/gamemodes/disaster-primitives.md        |   7 +
 docs/specs/gamemodes/vehicle-arena.md              |   6 +-
 docs/specs/npc-behavior/npc-behavior.md            |   2 +-
 docs/specs/npc-behavior/npc-tuning-inventory.md    |   5 +
 src/gamemode/disaster-package.cpp                  |   8 +
 src/gamemode/disaster-primitives.cpp               |  56 ++++-
 src/gamemode/disaster-primitives.h                 |   2 +-
 src/network/multiplayer-physical-entities.cpp      |   2 +
 src/network/multiplayer-tick.cpp                   |   4 +-
 src/network/physical-entity-replication.cpp        |   3 +-
 src/network/server-gamemode.cpp                    |   2 +-
 src/network/server-npcs.cpp                        |  17 --
 src/npc/npc-behavior.cpp                           |  12 +
 src/npc/npc-combat.cpp                             |   7 +-
 src/npc/npc-navigator.cpp                          |   6 +-
 src/npc/npc-technique-tuning.h                     |   2 +
 src/npc/npc-traversal.cpp                          |   5 +-
 src/npc/npc.cpp                                    |  85 ++++++-
 43 files changed, 886 insertions(+), 124 deletions(-)
```

## Captured changed paths

```text
M	AGENTS.md
M	config/disasters/survive/avalanche/config.json
M	config/hot-reload/packet-ledger.json
M	config/npc-difficulty.json
M	devscripts/blender-ai
M	devscripts/dev_loop/gui.py
M	docs/ROUTER.md
M	docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md
M	docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md
M	docs/handoffs/2026-12-03-session-lifecycle-continuation.md
M	docs/handoffs/2026-12-03-survive-disaster-primitives-handoff.md
M	docs/issues/README.md
M	docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md
M	docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md
M	docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md
M	docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
M	docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md
M	docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
M	docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/gamemodes/disaster-primitives.md
M	docs/specs/gamemodes/vehicle-arena.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/npc-behavior/npc-tuning-inventory.md
M	src/gamemode/disaster-package.cpp
M	src/gamemode/disaster-primitives.cpp
M	src/gamemode/disaster-primitives.h
M	src/network/multiplayer-physical-entities.cpp
M	src/network/multiplayer-tick.cpp
M	src/network/physical-entity-replication.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-npcs.cpp
M	src/npc/npc-behavior.cpp
M	src/npc/npc-combat.cpp
M	src/npc/npc-navigator.cpp
M	src/npc/npc-technique-tuning.h
M	src/npc/npc-traversal.cpp
M	src/npc/npc.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-02T11:50:21.385428Z",
    "latest_successful_build_id": "2026-12-02T11:50:21.385428Z:2ebde52820fbe42c290db210dc9033ba0d8bea6b4865ac92ca22940ba8cb37c5",
    "latest_successful_source_generation": 19
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "e4cb7eb00d71962aa45b2386f865361d232d63fef8275b172b7ee9d054368047",
    "dll": "build\\game\\generation-993\\game-g993.dll",
    "generation": 993,
    "revision": "a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-993\\game-g993.dll",
    "generation": 993,
    "published_utc": "2026-12-03T19:45:13.950Z",
    "revision": "a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1",
    "status": "ready"
  },
  "progress": {
    "elapsed_s": 104.614,
    "phase": "compiling",
    "updated_utc": "2026-12-03T19:03:14.937Z"
  }
}
```
