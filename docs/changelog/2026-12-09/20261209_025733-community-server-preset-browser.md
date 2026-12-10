// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Community server preset browser

# Task

- Task ID: session-20261209-025730
- Session ID: session-20261209-025730
- Owner: server-preset-gui
- Focus: community preset browser, launch path, catalog validation
- Summary: Add categorized server preset selection and route preset creation through the shared launcher; source/config implementation is present, but build and runtime proof are blocked by inaccessible dev-loop control socket.
- Status: BLOCKED
- Date, time, timezone: 2026-12-09T02:57:33+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

One community-server screen should offer readable presets grouped by playstyle. Selecting a preset previews its map, mode, and automatic weapon policy; one button starts the server using the shared launcher. Examples are Zombie Tower and Fun Counter Strike. Competitive++ groups duels/TDM/Counter Strike; Competitive groups payload-like team modes; Casual groups the rest. Original report and current issue: `issue-b3a7c1b697ff`.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: R-COMMUNITY-PRESET-01 — categorized preset browser and shared launch
- Problem and observed evidence (run/issue link): The existing catalog had named presets but the community screen did not expose them as a one-click, categorized server browser. The issue intake found no live MiMITA processes; current gamemode configs do not include KOTH/control-points or CTF (`issue-b3a7c1b697ff`).
- Options considered:
  1. Add a separate preset-only host path - rejected because duplication of launch policy risks mismatching the terminal path.
  2. Extend the existing catalog and reuse the shared launcher - chosen.
- Why this option: One source of truth owns each preset and both GUI and terminal launch resolve through the shared host path. The current data validation confirms 11 entries have existing map and gamemode files, unique names, supported categories, and `auto` weapon policy.
- Falsifiable check (event or metric that proves it worked): Build the approved request `build-request-070532b9bc13`; run the exact built artifact; select a catalog entry and launch it. Its journal must contain `community.preset.selected`, `community.preset.launch_requested`, `gamemode.match.configured` with the expected mode and automatic weapon source, and server launch identity with the expected map. Current check is BLOCKED: request remains approved with no build attempt; a localhost control probe returned `PermissionError [WinError 10013]`; no runtime proof exists.
- Rollback: Revert this issue's catalog/UI/shared-launch changes and the linked spec/event-name rows; retain unrelated working-tree changes.

# Specification alignment

- Current specification paths: `docs/specs/gui/community-server-presets.md`; linked from `docs/specs/gui/guiv2.md`; canonical events in `docs/architecture/naming/canonical-names.md`.
- Exact requirements: Rule `R-COMMUNITY-PRESET-01`; show category, display name, map, mode and automatic weapon policy, then launch through existing owner; report selected/requested/invalid/rejected outcomes.
- Why the change follows the specification: The GUI reads the catalog once when opened and calls the existing shared launch routine; terminal preset launch reuses that same resolver.
- Conflicts or decisions: KOTH/control points and CTF remain catalog gaps because no matching gamemode configs were found. They are recorded as unavailable, not exposed as launchable presets.

# Exact implementation changes

## File: `config/server-presets.json`, `src/network/server-presets.h`, `src/network/server-presets.cpp`

- Lines/functions/headings: preset schema and `loadServerPresets`.
- Old content or behavior: single-preset lookup without category listing or automatic weapon policy.
- New content or behavior: validated display name, category, and `auto` weapon policy; 11 catalog entries.
- Reason: supply the browser's single source of truth.
- Why unrelated behavior is preserved: existing preset loading calls the same parser and supported presets retain their launch fields.

## File: `config/gui/community-menu.json`, `src/gui/menus/online-menu.h`, `src/gui/menus/online-menu.cpp`

- Lines/functions/headings: community menu preset controls and selection result.
- Old content or behavior: no categorized preset selector.
- New content or behavior: category and preset selectors, map/mode summary, automatic weapon label, and one start action.
- Reason: expose launchable choices and their effect before starting.
- Why unrelated behavior is preserved: existing custom server form and join-by-code controls remain.

## File: `src/gui/gui-main.h`, `src/gui/gui-main.cpp`, `src/terminal/network-commands.cpp`

- Lines/functions/headings: `launchConfiguredServerPreset` and host preset result handling.
- Old content or behavior: separate GUI/terminal preset resolution and launch setup.
- New content or behavior: both GUI and terminal route through the shared resolver and host launcher; GUI emits bounded selection/request/reject events.
- Reason: guarantee the displayed preset and launched server use the same settings.
- Why unrelated behavior is preserved: direct custom server and non-preset launches remain on their existing paths.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/server-presets.json` | preset entries without category labels | categorized entries with automatic weapon policy | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `config/gui/community-menu.json` | no catalog browser | category/preset selection, summary, one-click host action | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/network/server-presets.h` | single-preset model | category and weapon policy fields | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/network/server-presets.cpp` | single-preset lookup | atomic catalog loader and validated entries | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/gui/menus/online-menu.h` | menu result without preset identity | selected preset ID in result | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/gui/menus/online-menu.cpp` | no catalog browser | category/preset selection and summary | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/gui/gui-main.h` | no common preset helper declaration | shared preset launcher declaration | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/gui/gui-main.cpp` | GUI-specific launch setup | shared resolver/host path and evidence events | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `src/terminal/network-commands.cpp` | separate terminal preset resolution | reuse GUI shared resolver | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `docs/specs/gui/community-server-presets.md` | no preset-browser contract | rule, outcomes, and acceptance | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `docs/specs/gui/guiv2.md` | no route to browser contract | link to community preset spec | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |
| `docs/architecture/naming/canonical-names.md` | no preset evidence event names | canonical selected/requested/invalid/rejected names | `R-COMMUNITY-PRESET-01` | revert only this task's hunks |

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

- Focused skill paths and results: router-selected GUI, game mode, JSON configuration, and spec-first docs were reviewed.
- Tests and exact commands: `python -c` JSON parse and catalog-reference validation passed for both edited JSON files and all 11 presets. `python devscripts/spec-lint.py --changed` had unrelated warnings; no warning matched this spec/rule. No runtime or synthetic tests were added.
- Build status: not started. Approved request `build-request-070532b9bc13` remains approved; coordinator reports no active build. `dev-loop.py --status --no-coord` reports lifecycle `starting`, stale published artifact, and no events. An authenticated localhost probe to the state-reported control port failed with `WinError 10013`. See `issue-80dfb9ab9c5c`.
- Runtime or hot-reload evidence: none; no MiMITA process was running at issue intake. Do not claim behavior completion.
- Output files: none.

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
- Still unverified: compile/link, menu rendering and interaction, server startup, runtime journal events, map/mode/loadout identity, and human gameplay acceptance. KOTH/CTF presets are not implemented because their gamemode configs are absent.

# Agent handoff context

- Owner: server-preset-gui
- Focus: community preset browser, launch path, catalog validation
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "c209740d6cb29dd64aa54b1be2eb9f768eaca43428a5dbe7d7cb8f877a980cf6", "dll": "build\\game\\generation-1128\\game-g1128.dll", "generation": 1128, "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1128\\game-g1128.dll", "generation": 1128, "published_utc": "2026-12-09T01:38:11.378Z", "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1128
- Artifact: build\game\generation-1128\game-g1128.dll
- Journal path: C:\mimita-v9\logs\2026-12-09\20261209_011345\server-01\events.jsonl
- Session ID: session-20261209-025730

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
(clean)
```

## Captured diff stat

```text
(no unstaged diff)
```

## Captured changed paths

```text
(no unstaged diff)
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T19:03:00.569282Z",
    "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f",
    "latest_successful_source_generation": 5
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "c209740d6cb29dd64aa54b1be2eb9f768eaca43428a5dbe7d7cb8f877a980cf6",
    "dll": "build\\game\\generation-1128\\game-g1128.dll",
    "generation": 1128,
    "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1128\\game-g1128.dll",
    "generation": 1128,
    "published_utc": "2026-12-09T01:38:11.378Z",
    "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28",
    "status": "ready"
  },
  "progress": {
    "compiled": 20,
    "elapsed_s": 262.01,
    "phase": "build_complete",
    "result": "success",
    "skipped": 67,
    "updated_utc": "2026-12-06T19:02:57.551Z"
  }
}
```
