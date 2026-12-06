# Task

- Task ID: `issue-da3a9f92679f`
- Session ID: `session-27e58482f1d3`
- Owner: `tdm-npc-loadout`
- Focus: Make TDM NPCs use the same configured weapon set as human players.
- Summary: Added a TDM-specific elite NPC role with no authored weapon set or starting weapon and assigned it to both TDM teams. Generic `elite_npc` remains unchanged for modes that intentionally use Elite Arsenal.
- Status: Configuration fix saved; runtime proof blocked and still required.
- Date, time, timezone: 2026-12-06T01:25:41Z, ISO 8601 UTC
- Branch: `codex/creative-studio`
- Base commit: `7a156d0ab78440f2282653900d7a59445846172b`
- Final commit: not committed

# Pre-existing changes

- The dev-loop showed source generation 58 with a pending shared game-DLL batch containing `src/network/server-gamemode.cpp` and other files owned by other work. This session did not edit those compiler inputs.
- `git status --short` could not complete because Git reported permission denied for submodule `external/libjuice`; the scoped diff for this session is shown below.

# Requested behavior

The user reported that TDM NPCs use the big shotgun set instead of the same weapons as the player, then authorized the fix.

# Decision record

## Change: Use a TDM-specific NPC role with no authored weapon override

- Problem and observed evidence (run/issue link): `issue-da3a9f92679f`. `config/gamemodes/tdm.json` selected weapon set 29 but assigned `elite_npc`; that role names `elite_arsenal`, whose set 28 includes `big_shotgun`. `serverResolveActorSpawnProfile` preserves a resolved NPC role loadout unless the mode forces one set. The TDM spec already requires one shared player/NPC set and says roles must not override it.
- Options considered:
  1. Remove `elite_arsenal` from generic `elite_npc` - rejected because changing the shared role would alter Duel and other modes that intentionally use that loadout.
  2. Set `force_weapon_set_for_all_actors` in TDM - rejected because forcing the mode set would block explicit host-selected sets, which the TDM spec permits.
  3. Add a TDM-only elite role without `weapon_set` or `starting_weapon` - chosen because the existing resolver then uses TDM set 29 by default or the explicit host set, without changing other modes.
- Why this option: It scopes the correction to TDM and reuses the existing role and loadout owners.
- Falsifiable check (event or metric that proves it worked): In a fresh pinned TDM run, server `npc.roster-profile-resolved` records for all NPCs show the same `weapon_set_id` and `weapons` as the human actor's authoritative loadout. No NPC has `big_shotgun` under default set 29. Repeat after an NPC respawn and with an explicit host override.
- Rollback: Restore `config/gamemodes/tdm.json` team `npc_role` values to `elite_npc`, remove `tdm_elite_npc` from `config/roles.json`, and remove the decision note from the TDM spec.

# Specification alignment

- Current specification paths: `docs/specs/gamemodes/teamdeathmatch.md`; shared mode precedence in `docs/specs/gamemodes/gamemodes.md`; role naming in `docs/architecture/naming/canonical-names.md`.
- Exact requirement: TDM players and NPCs share the mode's weapon set; role entries must not override it; an explicit host override may replace it.
- Why the change follows the specification: The new role carries no authored weapon set or starting weapon, allowing the existing resolver to select the configured TDM set or explicit host selection.
- Conflicts or decisions: None. The generic `elite_npc` role remains available to modes that need Elite Arsenal.

# Exact implementation changes

## File: `config/roles.json`

- Lines/functions/headings: Role `tdm_elite_npc` near `elite_fighter` and `elite_npc`.
- Old content or behavior: TDM NPCs used generic role `elite_npc`, which defines `elite_arsenal` and revolver as starting weapon.
- New content or behavior: Added `tdm_elite_npc` with the same 100 HP, source movement, and elite squad behavior but no weapon fields.
- Reason: Let mode/host loadout resolution provide the weapons.
- Why unrelated behavior is preserved: The existing generic role was not changed.

## File: `config/gamemodes/tdm.json`

- Lines/functions/headings: RED and BLUE team `npc_role` values.
- Old content or behavior: Both teams assigned `elite_npc`.
- New content or behavior: Both teams assign `tdm_elite_npc`.
- Reason: Scope the role without a weapon override to TDM.
- Why unrelated behavior is preserved: The change does not alter other gamemode configurations or TDM player roles.

## File: `docs/specs/gamemodes/teamdeathmatch.md`

- Lines/functions/headings: `Shared actor loadout decision (2026-12-06)`.
- Old content or behavior: The spec required a shared loadout but did not record the concrete TDM role implementation decision.
- New content or behavior: Recorded the role choice, explicit-host-override requirement, rationale, and issue link.
- Reason: Keep the design decision durable and searchable.
- Why unrelated behavior is preserved: No other TDM requirements changed.

## File: `docs/architecture/naming/canonical-names.md`

- Lines/functions/headings: `Canonical names for TDM actor roles`.
- Old content or behavior: The new stable TDM NPC role ID was not registered in the shared vocabulary.
- New content or behavior: Added the `tdm_elite_npc` canonical ID and display name.
- Reason: Keep the new stable role identifier consistent and searchable.
- Why unrelated behavior is preserved: No existing role ID was renamed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/roles.json` | No TDM-specific elite role | Added no-loadout `tdm_elite_npc` | Use existing mode/host weapon selection | Remove that role |
| `config/gamemodes/tdm.json` | RED/BLUE NPC role was `elite_npc` | RED/BLUE NPC role is `tdm_elite_npc` | Restrict behavior to TDM | Restore both values |
| `docs/specs/gamemodes/teamdeathmatch.md` | No implementation decision note | Added dated decision note | Preserve reasoning | Remove the note |
| `docs/architecture/naming/canonical-names.md` | No TDM role ID entry | Added canonical role row | Keep vocabulary stable | Remove the row |

# Contract / ABI changes

- Contract: None.
- Version bump: None.
- Compatibility: Existing role and mode schema only.
- Reverse: Revert the three scoped files above.

# State / schema changes

- Domain: Match role configuration.
- Old schema: Unchanged.
- New schema: One data entry using existing fields.
- Migration: None; a fresh server process reads the updated role configuration.
- Reverse: Remove the role and restore the TDM role IDs.

# Deleted paths

- None.

# Diagnostics

- Owner/category: Existing NPC roster/loadout diagnostics.
- Input: Resolved TDM team NPC role.
- Decision: Resolve the mode/host weapon set because the TDM role has no weapon override.
- Output: Existing `npc.roster-profile-resolved` event includes role, mode, weapon set ID, and weapon IDs.
- Failure or rejection reason: Runtime was not exercised in this session.
- Rate limiting: Existing logging policy; no new diagnostics added.

# Validation

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md` reviewed; this is a spec-aligned, config-only correction.
- Tests and exact commands:
  - `python -c "from devscripts.jsonc import load; r=load('config/roles.json'); m=load('config/gamemodes/tdm.json'); role=next(x for x in r['roles'] if x['id']=='tdm_elite_npc'); assert 'weapon_set' not in role and 'starting_weapon' not in role; assert all(t['npc_role']=='tdm_elite_npc' for t in m['teams']); assert m['weapon_set_id']==29"` — passed.
  - `git diff --check -- config/roles.json config/gamemodes/tdm.json docs/specs/gamemodes/teamdeathmatch.md` — passed with a line-ending normalization warning for the Markdown file.
- Build status: No build was requested for the config-only changes. A concurrent shared DLL attempt `game-dll-20261206T012153352436Z-d95eb8` failed during compilation in another agent's `src/network/server-packet-chat.cpp:943`; it is not evidence about this config change.
- Runtime or hot-reload evidence: Not proven. `evidence-watch list --json` found no running game processes before the change. The available latest artifact was stale relative to shared source changes, and the current DLL build failed, so no gameplay run was launched or treated as proof.
- Output files: `.dev/build-timings/game-dll-20261206T012153352436Z-d95eb8.json`; issue attempt recorded under `issue-da3a9f92679f`.

# Measured evidence

- Before values: TDM config set ID 29; generic NPC role set ID 28; set 28 includes `big_shotgun`.
- After values: Both TDM teams reference `tdm_elite_npc`; its role has neither `weapon_set` nor `starting_weapon`; TDM config remains set ID 29.
- Timestamps: Static assertions passed 2026-12-06T01:24Z. The blocking DLL attempt failed 2026-12-06T01:23Z.
- Tick/frame/network measurements: Not collected; no runtime run.

# Regression review

- Regression entry appended: No. The correction has not been runtime-confirmed as a regression, and the generic role remains unchanged.
- Why this is or is not a confirmed regression: The spec/code mismatch is verified; current live behavior was not directly observed in this session.
- Related regression paths: `docs/regressions/gameplay/duel-npc-shared-REG-2026-10-26.md` documents why generic NPC role loadouts must remain intact for their intended modes.

# Human acceptance

- Visual review: Not performed.
- Gameplay review: Pending a fresh pinned TDM run.
- Multiplayer review: Pending server journal check.
- Still unverified: NPC loadout on spawn and respawn; explicit host override parity; visible held weapon.

# Agent handoff context

- Owner: `tdm-npc-loadout` / issue `issue-da3a9f92679f`.
- Focus: Complete pinned TDM runtime verification when a fresh game artifact is available.
- Files to check: `config/roles.json`, `config/gamemodes/tdm.json`, `docs/specs/gamemodes/teamdeathmatch.md`.
- What another agent should not redo: The cause is the `elite_npc` role's `elite_arsenal` override; the scoped data correction is already saved and static assertions passed.
- Next exact step: Wait for the unrelated compile error at `src/network/server-packet-chat.cpp:943` to be resolved and a fresh game DLL/EXE to publish, then run `python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation --test-launch-mode 41 --test-map atdm` pinned to that artifact and generation. Inspect the exact run manifest's server journal for `npc.roster-profile-resolved` and player loadout events at spawn and respawn.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `7a156d0ab78440f2282653900d7a59445846172b` / uncommitted.
- Git status: Full status blocked by the `external/libjuice` permission error; scoped diff contains the three implementation/spec files above plus this changelog.
- Diff stat: Four implementation/spec files changed before this changelog; no C++ source changed.
- Build identity: None for this config-only change.
- Generation: None proven.
- Artifact: None launched.
- Journal path: None; runtime proof is pending.
- Session ID: `session-27e58482f1d3`.

# How to reverse

- Restore only `config/roles.json`, `config/gamemodes/tdm.json`, `docs/specs/gamemodes/teamdeathmatch.md`, and the TDM role row in `docs/architecture/naming/canonical-names.md` from the base revision. Preserve unrelated edits.

# Related feature record

- Feature path: `docs/specs/gamemodes/teamdeathmatch.md`.
