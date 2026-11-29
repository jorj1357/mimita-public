# RPG vertical plan, locked decisions, and goblin monster content

# Task

- Owner: `rpg-mode-plan`
- Focus: turn the user's RPG asks into one tracked, sliced plan, record the locked data/authority decisions, and land the first authored RPG monster as data.
- Status: PLAN_AND_CONTENT_LANDED / SPAWN_WIRING_PENDING
- Date, time, timezone: 2026-11-29T19:15Z

# Pre-existing changes

- `src/rpg/` and `userdata/rpg-profiles/` are untracked work owned by `rpg-data-saving-implementation`; this session read but did not edit them.
- `src/network/server-npcs.cpp` is modified by `horde-npc-stationary-fix`; untouched here.
- Many other agents' uncommitted edits exist in the checkout. This session added only the files listed below plus coordination/docs records.

# Requested behavior

The user asked for the entire RPG vertical in one plan: data storage, map editor, skybox, authoring a monster with animations, weapons and weapon effects, RPG data saving, a 2D shop GUI, interact-to-open, backspace drop and touch pickup, and NPC chat driven by emotions or plain random JSON lines. NPC movement stays with another agent.

# What landed

1. `issue-f671d8d149fd` created as the single RPG vertical tracker (capability/high) with reproduction, acceptance, paths, risk, proof expectation and evidence.
2. Ten locked decisions posted to `issue-78c8b724ed0e`: per-user world root for progress, server-authoritative kill rewards, admin-gated manual edits, dropped tool as a real world entity, fixed emotion list, per-world overrides win, Luau last, slice order, goblin proof definition, and the explicit out-of-scope boundary.
3. Authored goblin content, data only:
   - `config/weapons/monster_goblin_claws/config.json` — spyknife melee owner (same as the proven `zombie_claw`), shorter 1.9 m hitbox, 8–16 damage, 40-tick swing, lower knockback, melee_light world impact.
   - `config/actor-presets/goblin.json` — schema 2, claws weapon set, aggressive behaviour, 90 health, forced `monsternormal` avatar, blood/hit presentation.
   - `config/weaponsets.json` — new role-only set id 34 key `goblin`.
   - `config/roles.json` — new `goblin` role bound to the preset, set, claws, `goblins_spawn` group.
4. Shared-file edits were leased (`lease-3333ef07bb16` roles, `lease-801ee8649801` weaponsets) and committed after edit.
5. Coordination sent to `rpg-data-saving-implementation` (align to per-user world root, server-authoritative rewards, admin gate) and `horde-npc-stationary-fix` (data-only, no NPC code, additive role cannot change live modes).

# Evidence

- Syntax validation: `roles.json`, `weaponsets.json`, the claws weapon config and the goblin preset all parse after comment stripping (`python -c` check in session); OK for all four.
- No compiler input changed, so no DLL build was requested and no build claim is made.
- **Runtime proof (gen 894, run `20261129_194854`, evidence `evidence-3e571a0311b7`):** five NPCs (actors 1000–1004) emitted `npc.spawn-pose.checked` with `actor_preset=goblin` and `avatar=goblin`, all `clear=true`. The goblin avatar is a copy of `monsternormal` with per-face color: head green, torso/legs brown, arms dark brown, applied by `src/avatar/avatar-atlas.cpp` when compositing the atlas.
- Spawn route used for that proof: a temporary one-line `npc_role: "goblin"` on the `zombie_tower` zombies team, launch mode 76, reverted and committed back immediately afterwards.
- **Blocker 1:** custom gamemode files are not launchable through `--mode`/`--gamemode`. `--mode` selects the gamemode of the same name (`team_deathmatch` loads `tdm`, `jugger_horde` loads itself); an unknown mode name starts a server with no round logic. A data-only RPG mode therefore needs a real mode registration or a mode-pack/community entry.
- **Blocker 2:** role weapon sets do not reach actors in a dev-loop run. `zombie_tower_human` should resolve `zombie_tower_humans` (5 weapons) but `npc.roster-profile-resolved` reported set 29 (`tdm`, 8 weapons), and the goblin NPCs kept the standard loadout with no `monster_goblin_claws` in the journal. Likely `serverResolveActorSpawnProfile`'s explicit-set override beating the role set.
- Natural count of the runtime attempt: run `20261129_192356` and `20261129_193819` failed readiness on server tick stalls (6.4–7.2 s) while another agent's whole-DLL build was at 92–99% host CPU; that build then failed `attempt_timeout` at 1082 s (`game-dll-20261129T191722584637Z-fc578f`).
- No mode or weapon behaviour changed permanently; `zombie_tower.json` is back to `npc_role: ""`.

# Known limits

- Per-part solid color (green face, brown limbs) is not implemented; avatars bind per-face PNGs through one atlas texture, so it needs a tint addition in the render/avatar path.
- Active-phase red tint of the attack mesh is not implemented; the melee active-phase owner must expose the window to the renderer.
- Spawn wiring is unexplored: gamemode JSON is strictly validated and must contain every field in order (`devscripts/gamemode_json_sync.py --check`), and launch modes live in `devscripts/dev-launch-modes.json`.
- `userdata/` is not in `.gitignore`; RPG profiles still resolve there until the storage owner moves them.

# Next

See `docs/handoffs/2026-11-29-rpg-vertical-goblin-handoff.md`.

# Follow-up session (same day): claws equip and kill

- Fixed `serverResolveActorSpawnProfile` so an authored NPC role keeps its weapon set or starting
  weapon even when a host/mode default set is selected, with one bounded `role.weapon-set.missing`
  diagnostic and a `{starting_weapon, nothing}` fallback.
- Added a model path to `config/weapons/monster_goblin_claws/config.json`; without geometry the
  physical-contact path skipped with `pose_unavailable` and dealt no damage.
- Runtime proof (gen 902, run `20261129_205903`, evidence `evidence-e8d39ec51ac2`): roster goblins
  resolved set 34 with `monster_goblin_claws`, produced contact shapes, dealt 7–12 damage per hit,
  killed a target (`killed:true`) and emitted blood effects.
- Temporary `npc_role: "goblin"` test edits in `tdm.json` and `zombie_tower.json` were reverted; a
  concurrent commit had captured them mid-test.
- Still open: a real claw mesh, an authored swing/active-frame attack for NPCs, combining the goblin
  avatar with the claws in one RPG mode, and reward-on-kill.
