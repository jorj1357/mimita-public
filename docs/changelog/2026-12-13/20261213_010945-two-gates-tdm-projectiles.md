// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Two Gates TDM Projectiles

# Task

- Task ID: session-20261213-010939
- Session ID: session-20261213-010939
- Owner: codex-tdm-projectile-weapons
- Focus: documentation
- Summary: Document the two-gate issue lifecycle and specify a TDM-only fast projectile target; record the missing causal assertion support as the pre-code dependency.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-13T01:09:44+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: 0a323033c75859ac50b73a7f9282f7a4371ac076

# Pre-existing changes

- The checkout was already dirty across config, source, issue, and spec files.
  The initial `git status --short` is recorded in the session transcript; the
  generated capture below reflects the later state and must not be used to
  attribute unrelated files to this session.
- In particular, `config/gamemodes/tdm.json`,
  `config/weapons/revolver/config.json`, `config/weapons/shotgun/config.json`,
  `src/network/server-gamemode.cpp`, `src/network/server-npcs.cpp`, and
  `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md`
  were already modified before this session. Preserve those pre-existing edits.
- This session modified only the workflow/proof/weapon/TDM documents listed
  under Exact implementation changes, created the handoff and its issue record,
  and appended a proposal to existing issue `issue-3100aa7b5807`.

# Requested behavior

User request: follow the nine-stage process quoted verbatim in
[`issue-0eb35083fb73`](../../issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md),
then use it to make only TDM's revolver and shotgun fire fast projectiles.

Result: the process and target contract are documented and an implementation
issue is plan-ready. TDM code, build, runtime proof, human playtest, and
postmortem remain outstanding because the existing scenario evaluator lacks
the causal event predicates required by Gate 1.

# Decision record (required for every source or config change)

No source or config files were changed. The documentation decision is recorded
here because it sets the implementation boundary.

## Change: Preserve the two-gate proof hold point and isolate TDM weapon behavior

- Problem and observed evidence: weapon set 29 selects the shared `revolver`
  and `shotgun` IDs, both currently hitscan; other modes also use those IDs.
  The scenario-runner capability audit reports no general ordered-event,
  cross-event identity-join, causal-link, or explicit experiment-boundary
  assertions.
- Options considered:
  1. Flip shared weapon config to projectile. Rejected because global behavior
     changes across every mode that uses these definitions.
  2. Duplicate full TDM firearm definitions. Rejected because copied weapon
     data would drift from the shared definitions.
  3. Specify a mode-scoped resolved execution override and require the existing
     scenario runner's proof gaps to be addressed before code — chosen because
     it preserves global definitions and the user's strong Gate 1 requirement.
- Why this option: code without causal/order/mutation assertions would skip the
  proof-design stage the user explicitly asked to preserve.
- Falsifiable check: a pinned TDM run correlates attack, projectile travel,
  contact, and damage; a mutation that disables projectile creation fails; a
  non-TDM control remains hitscan. See issue `issue-0eb35083fb73`.
- Rollback: revert only the four documentation edits and delete this session's
  handoff/issue files; never revert the pre-existing dirty weapon or mode JSON.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/agent-proof-and-verification.md`,
  `docs/specs/weapons/weapons.md`, `docs/specs/gamemodes/teamdeathmatch.md`, and
  workflow `docs/workflows/issue-intake-and-triage.md`.
- Exact requirements: Gate 1 proves pinned runtime behavior and required
  controls; Gate 2 is separate human acceptance; issue closeout records UTC
  timestamps and a postmortem. TDM execution-type overrides do not mutate other
  modes' shared weapon definitions.
- Why the change follows the specification: it records the user's requested
  process and routes implementation through the existing issue/proof system.
- Conflicts or decisions: existing scenario assertions do not yet support the
  full causal chain. The feature issue remains open and has a prerequisite
  linked to `issue-3100aa7b5807`.

# Exact implementation changes

- `docs/workflows/issue-intake-and-triage.md`, heading “Two gates and issue
  postmortem”: mapped all nine user stages to artifacts, owners, tests, gates,
  timestamp, and retrospective; states that the probability phrase is not
  certified as a measured confidence.
- `docs/specs/dev-loop/agent-proof-and-verification.md`, heading “Two issue
  gates and closeout”: defines Gate 1 and Gate 2 separately, UTC timestamps,
  postmortem contents, and evidence limits.
- `docs/specs/gamemodes/teamdeathmatch.md`, heading “TDM fast projectile
  firearms”: specifies one 350 m/s revolver projectile and fifteen 400 m/s
  shotgun pellets, current spread/damage preservation, mode isolation, and the
  runtime/human proof boundary.
- `docs/specs/weapons/weapons.md`, heading “Mode-scoped execution types”:
  records that mode resolution may select execution type without mutating shared
  global definitions.
- `docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md`: records current
  owners, before/after map, proof prerequisite, exact sequence, and open checks.
- `docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md`:
  created complete issue with five dependent tasks; issue status is plan-ready.
- Existing issue `issue-3100aa7b5807`: appended the TDM proof-oracle dependency.
- No source, config, or test file changed; unrelated edits remain untouched.

# Session-owned files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/workflows/issue-intake-and-triage.md` | No explicit two-gate lifecycle | Added nine-stage process mapping | User workflow | Restore only this file's session-owned hunk |
| `docs/specs/dev-loop/agent-proof-and-verification.md` | No two-gate closeout contract | Added Gate 1, Gate 2, timestamp, postmortem rules | Keep runtime and human claims separate | Restore only this file's session-owned hunk |
| `docs/specs/gamemodes/teamdeathmatch.md` | TDM firearm type unspecified | Added fast-projectile desired behavior | TDM acceptance contract | Restore only this file's session-owned hunk |
| `docs/specs/weapons/weapons.md` | Mode-scoped execution not specified | Added mode override rule | Preserve shared modes | Restore only this file's session-owned hunk |
| `docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md` | Absent | Added implementation handoff | Cold-agent plan | Remove this newly created file |
| `docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md` | Absent | Created complete issue/task sequence | Track staged work | Use issue lifecycle; do not delete ledger history |
| `docs/issues/README.md` | Already dirty | Updated issue index | Generated issue index | Preserve other existing changes |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` | Already dirty | Appended proof dependency | Existing issue forum | Preserve prior text and append-only history |
<!-- generated rows below reflect all checkout changes and are not session ownership -->
<!--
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
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md` |  |  |  | git checkout -- docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md` |  |  |  | git checkout -- docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md |
| `docs/specs/dev-loop/agent-proof-and-verification.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-proof-and-verification.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/dev-loop/launch-feedback.md` |  |  |  | git checkout -- docs/specs/dev-loop/launch-feedback.md |
| `docs/specs/gamemodes/disaster-luau-packages.md` |  |  |  | git checkout -- docs/specs/gamemodes/disaster-luau-packages.md |
| `docs/specs/gamemodes/teamdeathmatch.md` |  |  |  | git checkout -- docs/specs/gamemodes/teamdeathmatch.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `docs/specs/weapons/weapons.md` |  |  |  | git checkout -- docs/specs/weapons/weapons.md |
| `docs/workflows/issue-intake-and-triage.md` |  |  |  | git checkout -- docs/workflows/issue-intake-and-triage.md |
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
| `docs/changelog/2026-12-13/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/' |
| `docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md' |
| `docs/investigations/` |  |  |  | Remove-Item -LiteralPath 'docs/investigations/' |
| `docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-dcd7e2493db8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-dcd7e2493db8.md' |
| `docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md' |
| `docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md' |
| `docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md' |
| `docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md' |
| `docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md' |
| `src/network/server-npc-admission.h` |  |  |  | Remove-Item -LiteralPath 'src/network/server-npc-admission.h' |
-->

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

- Focused skill: `docs/skills/documentation-checker-v1.md`; manually checked
  routing, link targets, authority, and overlap. No new Markdown test tool ran.
- `git diff --check -- docs/workflows/issue-intake-and-triage.md docs/specs/dev-loop/agent-proof-and-verification.md docs/specs/weapons/weapons.md docs/specs/gamemodes/teamdeathmatch.md`: pass (line-ending conversion warnings only).
- `python devscripts/agent-coord.py issue readiness issue-0eb35083fb73`: ready,
  score 10/10, five tasks. `issue plan-ready` succeeded with the handoff packet.
- Build status: not run; no source/config inputs changed.
- Runtime or hot-reload evidence: none for this task; TDM behavior remains
  unimplemented and unproven.
- Output: `docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md`.

# Measured evidence

- Before configuration: revolver projectile speed 350 m/s and shotgun 400 m/s
  are present in global JSON, but both definitions are hitscan and physical
  projectile simulation is disabled. These are configuration values, not
  measured travel speeds.
- After values: no runtime changes or measurements.
- Timestamps: issue created at `2026-12-13T00:56:14.938Z`; issue discussion
  updated through `2026-12-13T01:06:14.463Z`. Gate timestamps are outstanding.
- Tick/frame/network measurements: none.

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed; required after Gate 1.
- Multiplayer review: not performed.
- Still unverified: mode-scoped resolution, projectile pellet transport,
  causal runtime events, mutation detection, regression/performance results,
  and human feel.

# Agent handoff context

- Owner: codex-tdm-projectile-weapons
- Focus: documentation
- Files to check: the two issue IDs above, the handoff, and the four specs/docs
  listed under Exact implementation changes.
- What another agent should not redo: current TDM/global ID mapping, configured
  speeds/pellet/spread values, and scenario-runner capability audit.
- Next exact step: verify/implement the existing runner predicates under
  `issue-3100aa7b5807`; then inspect event payload and deterministic multi-pellet
  request handling before touching any TDM compiler input.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 0a323033c75859ac50b73a7f9282f7a4371ac076 / 0a323033c75859ac50b73a7f9282f7a4371ac076
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "6c34e874a0bebc8abd4189d58f32e97a78d8ba19048cbe3d518e5c156a41edcc", "dll": "build\\game\\generation-1201\\game-g1201.dll", "generation": 1201, "revision": "4ffacfaa4afe1e41591f64395b871c469403071b85033ce1bc7466c34b29a254", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1201\\game-g1201.dll", "generation": 1201, "published_utc": "2026-12-13T01:02:32.668Z", "revision": "4ffacfaa4afe1e41591f64395b871c469403071b85033ce1bc7466c34b29a254", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1201
- Artifact: build\game\generation-1201\game-g1201.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_004247_01\client-01\events.jsonl
- Session ID: session-20261213-010939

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
 M docs/architecture/naming/canonical-names.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
 M docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
 M docs/specs/dev-loop/agent-proof-and-verification.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/dev-loop/launch-feedback.md
 M docs/specs/gamemodes/disaster-luau-packages.md
 M docs/specs/gamemodes/teamdeathmatch.md
 M docs/specs/mods/luau-api-reference.md
 M docs/specs/weapons/weapons.md
 M docs/workflows/issue-intake-and-triage.md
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
?? docs/changelog/2026-12-13/
?? docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md
?? docs/investigations/
?? docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md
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
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   6 +-
 config/hitfx.json                                  |  60 +++++--
 config/hot-reload/packet-ledger.json               |  12 +-
 config/impact_decals.json                          |  37 +++-
 config/luau/capabilities.json                      |  26 +++
 config/luau/mimita-api.luau                        |   4 +
 config/movement/movement-source.json               |  15 +-
 config/networkingconfig.json                       |   4 +-
 config/playervisuals.json                          |   4 +-
 config/serverdisagree.json                         |   3 +-
 config/vehicles/octane_rl.json                     |   7 +-
 config/weapon-tracers.json                         |  36 +++-
 config/weapons/revolver/config.json                |  10 +-
 config/weapons/shotgun/config.json                 |  11 +-
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |  62 ++++++-
 devscripts/dev_loop/gui.py                         | 198 ++++++++++++++++++++-
 devscripts/dev_loop/launch_report.py               |   3 +
 docs/architecture/naming/canonical-names.md        |  14 ++
 docs/issues/README.md                              |  23 ++-
 ...-scrollbars-stable-increa-issue-6772ff949164.md |   6 +
 ...between-client-and-server-issue-1510df0047db.md |   6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  36 ++++
 ...itives-runtime-avalanche--issue-18d36b1868bd.md |  14 ++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  18 ++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md | 160 +++++++++++++++++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |   6 +
 .../specs/dev-loop/agent-proof-and-verification.md |  34 ++++
 docs/specs/dev-loop/dashboard.md                   |  96 ++++++++++
 docs/specs/dev-loop/launch-feedback.md             |  73 ++++++++
 docs/specs/gamemodes/disaster-luau-packages.md     |  35 ++++
 docs/specs/gamemodes/teamdeathmatch.md             |  42 +++++
 docs/specs/mods/luau-api-reference.md              |  18 +-
 docs/specs/weapons/weapons.md                      |  27 +++
 docs/workflows/issue-intake-and-triage.md          |  54 ++++++
 src/gamemode/disaster-primitives.cpp               |   3 +
 src/luau/luau-script-host.cpp                      | 197 +++++++++++++++++++-
 src/luau/luau-script-host.h                        |  17 ++
 src/network/server-gamemode.cpp                    |  47 ++++-
 src/network/server-npcs.cpp                        |  70 ++++++++
 44 files changed, 1398 insertions(+), 102 deletions(-)
```

## Captured changed paths

```text
D	brain.db-shm
D	brain.db-wal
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
M	docs/architecture/naming/canonical-names.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
M	docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
M	docs/specs/dev-loop/agent-proof-and-verification.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/dev-loop/launch-feedback.md
M	docs/specs/gamemodes/disaster-luau-packages.md
M	docs/specs/gamemodes/teamdeathmatch.md
M	docs/specs/mods/luau-api-reference.md
M	docs/specs/weapons/weapons.md
M	docs/workflows/issue-intake-and-triage.md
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
    "code_hash": "6c34e874a0bebc8abd4189d58f32e97a78d8ba19048cbe3d518e5c156a41edcc",
    "dll": "build\\game\\generation-1201\\game-g1201.dll",
    "generation": 1201,
    "revision": "4ffacfaa4afe1e41591f64395b871c469403071b85033ce1bc7466c34b29a254",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1201\\game-g1201.dll",
    "generation": 1201,
    "published_utc": "2026-12-13T01:02:32.668Z",
    "revision": "4ffacfaa4afe1e41591f64395b871c469403071b85033ce1bc7466c34b29a254",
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
