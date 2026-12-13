// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Animation jitter and outline issue proof plan

# Task

- Task ID: session-20261213-004915
- Session ID: session-20261213-004915
- Owner: animation-jitter-issue
- Focus: issue-1510df0047db, issue-e0c40dfe2706, issue-23e49d77be9f
- Summary: Appended concrete runtime journal, assertion-window, setup-exclusion, and mutation-proof guidance to the existing animation jitter issue; cross-linked the separate screen-space outline issue and its existing alignment bug.
- Status: Issue discussion updated; no code change or runtime proof
- Date, time, timezone: 2026-12-13T00:49:20+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: 0a323033c75859ac50b73a7f9282f7a4371ac076

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record

## Change: Keep pose-stability proof and outline rendering as linked issues
- Problem and observed evidence: issue-1510df0047db had an existing animation
  event contract but mixed older root/pose concerns with a current ADS-only
  attempt; issue-e0c40dfe2706 separately tracks screen-space outline quality.
- Options considered:
  1. Combine animation jitter and screen-space outlines into one issue - rejected because ownership, event families, and pass criteria differ.
  2. Append reproducible assertion guidance to the animation issue and link the
     separate outline issue - chosen.
- Why this option: a pose can be smooth while an outline is temporally unstable,
  and an outline can be stable while following the wrong actor pose; each needs
  independent evidence.
- Falsifiable check: both issues contain the dated cross-link; animation proof
  requires pinned run/build identity, required pose samples, and no unexplained
  bad pose events, while outline proof requires enabled outline draw evidence,
  matched screenshots, and measured frame cost. Missing samples cannot pass.
- Rollback: append a superseding issue discussion entry if future ownership or
  evidence shows the scopes should be combined; preserve the original notes.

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
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md` |  |  |  | git checkout -- docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md` |  |  |  | git checkout -- docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/dev-loop/launch-feedback.md` |  |  |  | git checkout -- docs/specs/dev-loop/launch-feedback.md |
| `docs/specs/gamemodes/disaster-luau-packages.md` |  |  |  | git checkout -- docs/specs/gamemodes/disaster-luau-packages.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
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
| `docs/investigations/` |  |  |  | Remove-Item -LiteralPath 'docs/investigations/' |
| `docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md' |
| `docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md' |
| `docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md' |
| `docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md' |
| `docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md' |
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

- Owner: animation-jitter-issue
- Focus: issue-1510df0047db, issue-e0c40dfe2706, issue-23e49d77be9f
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 0a323033c75859ac50b73a7f9282f7a4371ac076 / 0a323033c75859ac50b73a7f9282f7a4371ac076
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "0794cf21299dadc40e7d3e494b5bdc30678c1fe7514b741e69d858ae632a5d6e", "dll": "build\\game\\generation-1200\\game-g1200.dll", "generation": 1200, "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1200\\game-g1200.dll", "generation": 1200, "published_utc": "2026-12-11T02:41:16.719Z", "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1200
- Artifact: build\game\generation-1200\game-g1200.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_004247_01\client-01\events.jsonl
- Session ID: session-20261213-004915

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
 M docs/architecture/naming/canonical-names.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
 M docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/dev-loop/launch-feedback.md
 M docs/specs/gamemodes/disaster-luau-packages.md
 M docs/specs/mods/luau-api-reference.md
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
?? docs/investigations/
?? docs/issues/bug/20261213-runtime-spawned-npcs-are-not-admitted-to-the-aut-issue-e5c43cd079e3.md
?? docs/issues/capability/20261212-github-issues-agent-brain-synchronization-and-re-issue-307775aa3030.md
?? docs/issues/capability/20261212-use-one-coordination-database-and-give-issues-a--issue-dddd30130b89.md
?? docs/issues/capability/20261213-expose-native-round-phase-context-to-luau-for-au-issue-e3703b9886e9.md
?? docs/issues/improvement/20261212-strengthen-actor-outlines-with-a-robust-screen-s-issue-e0c40dfe2706.md
?? src/network/server-npc-admission.h
```

## Captured diff stat

```text
brain.db-shm                                       | Bin 32768 -> 0 bytes
 brain.db-wal                                       |   0
 config/accounts/default.json                       |   2 +-
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   3 +-
 config/hitfx.json                                  |  32 +++-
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
 docs/issues/README.md                              |  21 ++-
 ...-scrollbars-stable-increa-issue-6772ff949164.md |   6 +
 ...between-client-and-server-issue-1510df0047db.md |   6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  30 ++++
 ...itives-runtime-avalanche--issue-18d36b1868bd.md |  14 ++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  12 ++
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md | 160 +++++++++++++++++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |   6 +
 docs/specs/dev-loop/dashboard.md                   |  96 ++++++++++
 docs/specs/dev-loop/launch-feedback.md             |  73 ++++++++
 docs/specs/gamemodes/disaster-luau-packages.md     |  35 ++++
 docs/specs/mods/luau-api-reference.md              |  18 +-
 src/gamemode/disaster-primitives.cpp               |   3 +
 src/luau/luau-script-host.cpp                      | 197 +++++++++++++++++++-
 src/luau/luau-script-host.h                        |  17 ++
 src/network/server-gamemode.cpp                    |  47 ++++-
 src/network/server-npcs.cpp                        |  70 ++++++++
 41 files changed, 1206 insertions(+), 94 deletions(-)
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
M	docs/architecture/naming/canonical-names.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-keep-dev-loop-dashboard-scrollbars-stable-increa-issue-6772ff949164.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
M	docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/dev-loop/launch-feedback.md
M	docs/specs/gamemodes/disaster-luau-packages.md
M	docs/specs/mods/luau-api-reference.md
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
    "code_hash": "0794cf21299dadc40e7d3e494b5bdc30678c1fe7514b741e69d858ae632a5d6e",
    "dll": "build\\game\\generation-1200\\game-g1200.dll",
    "generation": 1200,
    "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1200\\game-g1200.dll",
    "generation": 1200,
    "published_utc": "2026-12-11T02:41:16.719Z",
    "revision": "f7270d8c9cc4caaef0a0db88e1756355543c9f0ace0419b251d565e618f12006",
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
