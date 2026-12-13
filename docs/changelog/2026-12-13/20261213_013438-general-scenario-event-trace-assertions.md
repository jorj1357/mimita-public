// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# General scenario event trace assertions

# Task

- Task ID: session-20261213-013430
- Session ID: session-20261213-013430
- Owner: scenario-event-order-contract
- Focus: devscripts/dev-loop.py
- Summary: Specify and implement stable assertion identity, journal record references, ordered event sequences and causal links, numeric tolerance, and experiment scoping in the existing dev-loop scenario evaluator.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-13T01:34:36+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: 0a323033c75859ac50b73a7f9282f7a4371ac076

# Pre-existing changes

- The checkout was already dirty at task start across configs, gameplay source,
  specs, issues, build artifacts, and dev-loop files. This session also found a
  pre-existing stable-launch hardlink fallback edit in `devscripts/dev-loop.py`;
  it was preserved. The generated status capture below is not evidence that
  those unrelated files belong to this work.
- This session's intentional changes are limited to the evaluator portion of
  `devscripts/dev-loop.py`, its focused contract tests, the two specs, the
  router, this changelog, and the existing issue discussion/task records.

# Requested behavior

User request: “can u figreu out how to add general event roder and stuff? and
make it so liek event trracing and IDs and stuff like what spec controls that
how to fix that then fix code from the spec”

# Decision record (required for every source or config change)

## Change: General event trace predicates in the existing evaluator

- Problem and observed evidence: the scenario capability audit and source
  inspection found no general ordered chain, cross-event identity join, causal
  link, or setup boundary predicate. Existing `_JournalCursor` already records
  journal paths and byte offsets.
- Options considered:
  1. Add a separate event-trace runner — rejected because it would create a
     second assertion and evidence owner.
  2. Order records by timestamps or cursor read order — rejected because clocks
     and per-file read ordering do not establish causal order.
  3. Extend the current evaluator and use source journal byte offsets within a
     journal — chosen because it reuses canonical evidence and has a stable
     within-process ordering source.
- Why this option: it adds the missing predicates while keeping source events
  authoritative, makes record IDs traceable to exact lines, and excludes setup
  data via cursor boundary rather than timing assumptions.
- Falsifiable check: `python devscripts/quality/test_dev_loop_scenario_contract.py`
  passes paired positive and mutation-negative cases for sequence order,
  captured IDs, causal identity, setup exclusion, and tolerance boundaries.
- Rollback: revert this session's evaluator/test/spec/router/changelog hunks;
  preserve the pre-existing stable-launch hunk in `devscripts/dev-loop.py`.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/quality-gates.md`,
  `docs/specs/debug-logging/canonical-jsonl.md`, and `docs/ROUTER.md`.
- Exact requirements: stable assertion IDs, source journal record refs,
  same-journal byte-offset ordering, identity and parent-child joins,
  experiment cursor scope, and explicit numeric tolerance.
- Why the change follows the specification: Decision log added to quality-gates
  with context `issue-3100aa7b5807`; canonical-jsonl owns record reference
  shape. Router now directs future work to both.
- Conflicts or decisions: no source event producers were changed. Cross-journal
  chronology is not inferred; cross-journal assertions must compare explicit
  shared IDs. Scenario suite manifests remain unimplemented and are not claimed.

# Exact implementation changes

## Files changed by this session

- `devscripts/dev-loop.py`: added sequence, identity-equality, causal-link,
  approximate numeric assertions; stable IDs; matched record refs; and
  experiment-scope cursor filtering. Setup/run records remain in their original
  journals. The existing launcher edits were retained.
- `devscripts/quality/test_dev_loop_scenario_contract.py`: added pass/fail and
  mutation fixtures for order, ID match/mismatch, causal links, experiment
  exclusion, and tolerance boundary.
- `docs/specs/dev-loop/quality-gates.md`: documented operator contracts and
  decision; `docs/specs/debug-logging/canonical-jsonl.md`: defined record refs;
  `docs/ROUTER.md`: routed the capability to both specs.
- Build/runtime proof: not applicable to Python evaluator code; focused tests
  exercise the evaluator only. No gameplay or human acceptance is claimed.

# Validation evidence

- `python -m py_compile devscripts/dev-loop.py` — PASS.
- `python devscripts/quality/test_dev_loop_scenario_contract.py` — PASS,
  20 tests. Includes passing and deliberately broken order/ID/causal/tolerance
  cases, setup-only exclusion, proof-grade ID validation, and matched refs.
- `git diff --check` — PASS (Git emitted line-ending warnings for pre-existing
  dirty files; no whitespace errors).
- `python devscripts/changelog.py --validate
  docs/changelog/2026-12-13/20261213_013438-general-scenario-event-trace-assertions.md`
  — PASS.
- Runtime game events and human feel remain unverified. The adjacent TDM issue
  also requires suite-manifest execution; it remains blocked on that separate
  capability.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `brain.db-shm` |  |  |  | git restore --source=HEAD -- brain.db-shm |
| `brain.db-wal` |  |  |  | git restore --source=HEAD -- brain.db-wal |
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/gamemodes/tdm.json` |  |  |  | git checkout -- config/gamemodes/tdm.json |
| `config/hitfx.json` |  |  |  | git checkout -- config/hitfx.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/impact_decals.json` |  |  |  | git checkout -- config/impact_decals.json |
| `config/luau/capabilities.json` |  |  |  | git checkout -- config/luau/capabilities.json |
| `config/luau/mimita-api.luau` |  |  |  | git checkout -- config/luau/mimita-api.luau |
| `config/movement/movement-source.json` |  |  |  | git checkout -- config/movement/movement-source.json |
| `config/networkingconfig.json` |  |  |  | git checkout -- config/networkingconfig.json |
| `config/playervisuals.json` |  |  |  | git checkout -- config/playervisuals.json |
| `config/serverdisagree.json` |  |  |  | git checkout -- config/serverdisagree.json |
| `config/vehicles/octane_rl.json` |  |  |  | git checkout -- config/vehicles/octane_rl.json |
| `config/weapon-tracers.json` |  |  |  | git checkout -- config/weapon-tracers.json |
| `config/weapons/revolver/config.json` |  |  |  | git checkout -- config/weapons/revolver/config.json |
| `config/weapons/shotgun/config.json` |  |  |  | git checkout -- config/weapons/shotgun/config.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/dev_loop/gui.py` |  |  |  | git checkout -- devscripts/dev_loop/gui.py |
| `devscripts/dev_loop/launch_report.py` |  |  |  | git checkout -- devscripts/dev_loop/launch_report.py |
| `devscripts/quality/test_dev_loop_scenario_contract.py` |  |  |  | git checkout -- devscripts/quality/test_dev_loop_scenario_contract.py |
| `docs/ROUTER.md` |  |  |  | git checkout -- docs/ROUTER.md |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md` |  |  |  | git checkout -- docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md` |  |  |  | git checkout -- docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md |
| `docs/specs/debug-logging/canonical-jsonl.md` |  |  |  | git checkout -- docs/specs/debug-logging/canonical-jsonl.md |
| `docs/specs/dev-loop/agent-proof-and-verification.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-proof-and-verification.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/dev-loop/launch-feedback.md` |  |  |  | git checkout -- docs/specs/dev-loop/launch-feedback.md |
| `docs/specs/dev-loop/quality-gates.md` |  |  |  | git checkout -- docs/specs/dev-loop/quality-gates.md |
| `docs/specs/effects/effects.md` |  |  |  | git checkout -- docs/specs/effects/effects.md |
| `docs/specs/gamemodes/disaster-luau-packages.md` |  |  |  | git checkout -- docs/specs/gamemodes/disaster-luau-packages.md |
| `docs/specs/gamemodes/teamdeathmatch.md` |  |  |  | git checkout -- docs/specs/gamemodes/teamdeathmatch.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `docs/specs/weapons/weapons.md` |  |  |  | git checkout -- docs/specs/weapons/weapons.md |
| `docs/workflows/issue-intake-and-triage.md` |  |  |  | git checkout -- docs/workflows/issue-intake-and-triage.md |
| `src/effects/effect-part.cpp` |  |  |  | git checkout -- src/effects/effect-part.cpp |
| `src/effects/effect-part.h` |  |  |  | git checkout -- src/effects/effect-part.h |
| `src/effects/hit-effects-config.cpp` |  |  |  | git checkout -- src/effects/hit-effects-config.cpp |
| `src/effects/hit-effects.h` |  |  |  | git checkout -- src/effects/hit-effects.h |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/gamemode/disaster-primitives.cpp` |  |  |  | git checkout -- src/gamemode/disaster-primitives.cpp |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/luau/luau-script-host.h` |  |  |  | git checkout -- src/luau/luau-script-host.h |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `.tmp.drivedownload/` |  |  |  | Remove-Item -LiteralPath '.tmp.drivedownload/' |
| `docs/changelog/2026-12-12-github-issues-agent-brain-sync-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12-github-issues-agent-brain-sync-intake.md' |
| `docs/changelog/2026-12-12-scenario-runner-capability-audit.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12-scenario-runner-capability-audit.md' |
| `docs/changelog/2026-12-12-survive-the-disasters-capability-investigation.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12-survive-the-disasters-capability-investigation.md' |
| `docs/changelog/2026-12-12/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-12/' |
| `docs/changelog/2026-12-13-hitfx-field-coverage-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-hitfx-field-coverage-intake.md' |
| `docs/changelog/2026-12-13/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/' |
| `docs/evidence/20261213-survive-luau-loop-metrics.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/20261213-survive-luau-loop-metrics.md' |
| `docs/evidence/20261213-survive-luau-loop.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/20261213-survive-luau-loop.md' |
| `docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md' |
| `docs/investigations/` |  |  |  | Remove-Item -LiteralPath 'docs/investigations/' |
| `docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md' |
| `docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md' |
| `docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md' |
| `docs/issues/bug/20261213-survive-10-actor-server-load-misses-the-60-hz-co-issue-115fbb7be569.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-survive-10-actor-server-load-misses-the-60-hz-co-issue-115fbb7be569.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-9612e00939c1.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-9612e00939c1.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-dcd7e2493db8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-dcd7e2493db8.md' |
| `docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md' |
| `docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md' |
| `docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md' |
| `docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md' |
| `docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md' |
| `src/network/server-npc-admission.h` |  |  |  | Remove-Item -LiteralPath 'src/network/server-npc-admission.h' |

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

- Owner: scenario-event-order-contract
- Focus: devscripts/dev-loop.py
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 0a323033c75859ac50b73a7f9282f7a4371ac076 / 0a323033c75859ac50b73a7f9282f7a4371ac076
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "2e14ef54af34406139a9918b8bb8b51acac5c36fc416a68d7f76983cd6f890aa", "dll": "build\\game\\generation-1202\\game-g1202.dll", "generation": 1202, "revision": "79642cf5f97dede51d8f0e105d63408c1ff7f1fd300460d8d056a3527ec2d270", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1202\\game-g1202.dll", "generation": 1202, "published_utc": "2026-12-13T01:17:36.261Z", "revision": "79642cf5f97dede51d8f0e105d63408c1ff7f1fd300460d8d056a3527ec2d270", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1202
- Artifact: build\game\generation-1202\game-g1202.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_004247_01\client-01\events.jsonl
- Session ID: session-20261213-013430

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
 M config/accounts/default.json
 M config/analytics.json
 M config/audio/music-settings.json
 M config/gamemodes/tdm.json
 M config/hitfx.json
 M config/hot-reload/packet-ledger.json
 M config/impact_decals.json
 M config/luau/capabilities.json
 M config/luau/mimita-api.luau
 M config/movement/movement-source.json
 M config/networkingconfig.json
 M config/playervisuals.json
 M config/serverdisagree.json
 M config/vehicles/octane_rl.json
 M config/weapon-tracers.json
 M config/weapons/revolver/config.json
 M config/weapons/shotgun/config.json
 m devscripts/blender-ai
 M devscripts/dev-loop.py
 M devscripts/dev_loop/gui.py
 M devscripts/dev_loop/launch_report.py
 M devscripts/quality/test_dev_loop_scenario_contract.py
 M docs/ROUTER.md
 M docs/architecture/naming/canonical-names.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
 M docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
 M docs/specs/debug-logging/canonical-jsonl.md
 M docs/specs/dev-loop/agent-proof-and-verification.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/dev-loop/launch-feedback.md
 M docs/specs/dev-loop/quality-gates.md
 M docs/specs/effects/effects.md
 M docs/specs/gamemodes/disaster-luau-packages.md
 M docs/specs/gamemodes/teamdeathmatch.md
 M docs/specs/mods/luau-api-reference.md
 M docs/specs/weapons/weapons.md
 M docs/workflows/issue-intake-and-triage.md
 M src/effects/effect-part.cpp
 M src/effects/effect-part.h
 M src/effects/hit-effects-config.cpp
 M src/effects/hit-effects.h
 M src/engine/engine-tick-camera.cpp
 M src/gamemode/disaster-primitives.cpp
 M src/luau/luau-script-host.cpp
 M src/luau/luau-script-host.h
 M src/network/server-gamemode.cpp
 M src/network/server-npcs.cpp
?? .tmp.drivedownload/
?? docs/changelog/2026-12-12-github-issues-agent-brain-sync-intake.md
?? docs/changelog/2026-12-12-scenario-runner-capability-audit.md
?? docs/changelog/2026-12-12-survive-the-disasters-capability-investigation.md
?? docs/changelog/2026-12-12/
?? docs/changelog/2026-12-13-hitfx-field-coverage-intake.md
?? docs/changelog/2026-12-13/
?? docs/evidence/20261213-survive-luau-loop-metrics.md
?? docs/evidence/20261213-survive-luau-loop.md
?? docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md
?? docs/investigations/
?? docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
?? docs/issues/bug/20261213-remote-actors-repeat-the-same-shotgun-sound-with-issue-5497c63600c2.md
?? docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md
?? docs/issues/bug/20261213-survive-10-actor-server-load-misses-the-60-hz-co-issue-115fbb7be569.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-9612e00939c1.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-dcd7e2493db8.md
?? docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md
?? docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md
?? docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md
?? docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md
?? docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md
?? src/network/server-npc-admission.h
```

## Captured diff stat

```text
brain.db-shm                                       | Bin 32768 -> 0 bytes
 brain.db-wal                                       |   0
 config/accounts/default.json                       |   2 +-
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   6 +-
 config/hitfx.json                                  |  67 ++++--
 config/hot-reload/packet-ledger.json               |  12 +-
 config/impact_decals.json                          |  37 ++-
 config/luau/capabilities.json                      |  26 ++
 config/luau/mimita-api.luau                        |   4 +
 config/movement/movement-source.json               |  15 +-
 config/networkingconfig.json                       |   4 +-
 config/playervisuals.json                          |   4 +-
 config/serverdisagree.json                         |   3 +-
 config/vehicles/octane_rl.json                     |   7 +-
 config/weapon-tracers.json                         |  36 ++-
 config/weapons/revolver/config.json                |  17 +-
 config/weapons/shotgun/config.json                 |  14 +-
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             | 265 +++++++++++++++++++--
 devscripts/dev_loop/gui.py                         | 198 ++++++++++++++-
 devscripts/dev_loop/launch_report.py               |   3 +
 .../quality/test_dev_loop_scenario_contract.py     |  68 ++++++
 docs/ROUTER.md                                     |   2 +-
 docs/architecture/naming/canonical-names.md        |  14 ++
 docs/issues/README.md                              |  27 ++-
 ...-scrollbars-stable-increa-issue-6772ff949164.md |   6 +
 ...between-client-and-server-issue-1510df0047db.md |   6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  36 +++
 ...itives-runtime-avalanche--issue-18d36b1868bd.md |  14 ++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md | 122 ++++++++++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md | 256 ++++++++++++++++++++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |   6 +
 docs/specs/debug-logging/canonical-jsonl.md        |  32 ++-
 .../specs/dev-loop/agent-proof-and-verification.md |  34 +++
 docs/specs/dev-loop/dashboard.md                   |  96 ++++++++
 docs/specs/dev-loop/launch-feedback.md             |  73 ++++++
 docs/specs/dev-loop/quality-gates.md               |  87 +++++++
 docs/specs/effects/effects.md                      |  66 +++++
 docs/specs/gamemodes/disaster-luau-packages.md     |  35 +++
 docs/specs/gamemodes/teamdeathmatch.md             |  42 ++++
 docs/specs/mods/luau-api-reference.md              |  18 +-
 docs/specs/weapons/weapons.md                      |  27 +++
 docs/workflows/issue-intake-and-triage.md          |  54 +++++
 src/effects/effect-part.cpp                        |  36 ++-
 src/effects/effect-part.h                          |   4 +-
 src/effects/hit-effects-config.cpp                 |   2 +
 src/effects/hit-effects.h                          |   1 +
 src/engine/engine-tick-camera.cpp                  |  29 ++-
 src/gamemode/disaster-primitives.cpp               |  17 +-
 src/luau/luau-script-host.cpp                      | 212 ++++++++++++++++-
 src/luau/luau-script-host.h                        |  17 ++
 src/network/server-gamemode.cpp                    |  47 +++-
 src/network/server-npcs.cpp                        |  82 +++++++
 55 files changed, 2165 insertions(+), 129 deletions(-)
```

## Captured changed paths

```text
D	brain.db-shm
D	brain.db-wal
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/gamemodes/tdm.json
M	config/hitfx.json
M	config/hot-reload/packet-ledger.json
M	config/impact_decals.json
M	config/luau/capabilities.json
M	config/luau/mimita-api.luau
M	config/movement/movement-source.json
M	config/networkingconfig.json
M	config/playervisuals.json
M	config/serverdisagree.json
M	config/vehicles/octane_rl.json
M	config/weapon-tracers.json
M	config/weapons/revolver/config.json
M	config/weapons/shotgun/config.json
M	devscripts/blender-ai
M	devscripts/dev-loop.py
M	devscripts/dev_loop/gui.py
M	devscripts/dev_loop/launch_report.py
M	devscripts/quality/test_dev_loop_scenario_contract.py
M	docs/ROUTER.md
M	docs/architecture/naming/canonical-names.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
M	docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
M	docs/specs/debug-logging/canonical-jsonl.md
M	docs/specs/dev-loop/agent-proof-and-verification.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/dev-loop/launch-feedback.md
M	docs/specs/dev-loop/quality-gates.md
M	docs/specs/effects/effects.md
M	docs/specs/gamemodes/disaster-luau-packages.md
M	docs/specs/gamemodes/teamdeathmatch.md
M	docs/specs/mods/luau-api-reference.md
M	docs/specs/weapons/weapons.md
M	docs/workflows/issue-intake-and-triage.md
M	src/effects/effect-part.cpp
M	src/effects/effect-part.h
M	src/effects/hit-effects-config.cpp
M	src/effects/hit-effects.h
M	src/engine/engine-tick-camera.cpp
M	src/gamemode/disaster-primitives.cpp
M	src/luau/luau-script-host.cpp
M	src/luau/luau-script-host.h
M	src/network/server-gamemode.cpp
M	src/network/server-npcs.cpp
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
    "code_hash": "2e14ef54af34406139a9918b8bb8b51acac5c36fc416a68d7f76983cd6f890aa",
    "dll": "build\\game\\generation-1202\\game-g1202.dll",
    "generation": 1202,
    "revision": "79642cf5f97dede51d8f0e105d63408c1ff7f1fd300460d8d056a3527ec2d270",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1202\\game-g1202.dll",
    "generation": 1202,
    "published_utc": "2026-12-13T01:17:36.261Z",
    "revision": "79642cf5f97dede51d8f0e105d63408c1ff7f1fd300460d8d056a3527ec2d270",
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
