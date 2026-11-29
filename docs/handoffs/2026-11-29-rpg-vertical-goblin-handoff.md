# RPG vertical — goblin monster handoff

- **From:** `rpg-mode-plan`
- **Date:** 2026-11-29 (UTC)
- **Checkout:** `C:\mimita-v9`, branch `checkpoint/one-checkout-condensation-20261111`
- **Issue:** `issue-f671d8d149fd` (RPG vertical tracker); decisions also on `issue-78c8b724ed0e`
- **Changelog:** `docs/changelog/2026-11-29/20261129_1915-rpg-vertical-plan-and-goblin-content.md`
- **Published generation at handoff:** 894
- **Build state:** no build was requested for this slice (data only). Other agents were building/serving; the dev loop is owned by the root daemon.

## What is landed and safe

Data-only, additive, no existing mode references any of it:

```
config/weapons/monster_goblin_claws/config.json   spyknife melee, 8-16 dmg, 1.9 m hitbox, 40-tick swing
config/actor-presets/goblin.json                  schema 2, claws, aggressive, 90 HP, monsternormal avatar
config/weaponsets.json                            role-only set id 34 key "goblin"
config/roles.json                                 role "goblin" -> preset + set + claws + goblins_spawn
```

All four parse as JSON (comments stripped). Nothing loads them until a mode references role `goblin`.

## The one open task that unblocks the proof

**Make role `goblin` spawnable in a pinned run, without changing a live mode.**

Options, cheapest first:

1. **Add a test mode.** Copy the smallest complete mode (`config/gamemodes/ffa.json`, about 6.7 KB) to
   `config/gamemodes/goblin_test.json`, set `id` to match the filename stem and `name` to `Goblin Test`, and
   point the mode's NPC role at `goblin`. Gamemode JSON is strictly validated: every field must be present, in
   the masterlist order, so run `python devscripts/gamemode_json_sync.py --check` before launching. Do not edit
   `jugger_horde.json` while `horde-npc-stationary-fix` is active.
2. **Launch it.** `devscripts/dev-launch-modes.json` maps launch-mode numbers to modes; inspect the `modes`
   object (it is a dict, not a list) and add an entry for `goblin_test`, then
   `python devscripts/dev-loop.py --start-test-run --test-launch-mode <n> --test-game-generation <gen>`.
   That file is under active edit by other agents; take an edit lease first.
3. **Or add a preset-spawn command.** The monster-authoring spec wants "spawn any authored monster individually
   in the editor or a local test session". Today `npc_spawn` and `npc_spawn_near` only call
   `MimitaNet::mpRequestNpcSpawn(ctx, pos, 1.0f)` (team/difficulty, no preset). A preset-aware spawn needs a
   server-side request field plus role resolution; coordinate with `horde-npc-stationary-fix` before touching
   `src/npc` or `src/network/server-npcs.cpp`.

**Proof for this step:** pinned mode run journal shows the goblin actor spawned with preset `goblin`, the claws
weapon id, walk, an attack swing that damages the player, and death by ragdoll with blood. Separate build,
runtime and human-visual claims.

## Spawn attempt evidence (2026-11-29, run 20261129_191505, gen 894)

Two attempts were made, both recorded so the next agent does not repeat them:

1. Run `20261129_191307` (mode 61, bloodtest): `actor_preset goblin` completed `success=true` and
   `npc_spawn 1` completed, but the spawned NPC still reported `actor_preset: ""`, avatar `boiledboy`,
   profile `beginner` (`npc.spawn-pose.checked`, `npc.avatar.spawn-selection`). The runtime
   `actor_preset` command activates a preset for match actors; it does not change sandbox NPC spawns.
2. Run `20261129_191505` (new launch mode 75 = `--mode sandbox --gamemode goblin_test`, map funworld3):
   the mode loaded (`server.policy.startup gamemode=goblin_test ... npc_count=5`) and five NPCs spawned, but
   every one reported `actor_preset: "juggernaut_arcade"` with remote avatar ids. The run then failed
   readiness ("client did not observe active mode") and was stopped; no processes were left running.

Conclusion: setting `actor_preset` in a mode file is not enough for a sandbox mode. The goblin needs either a
mode whose role/roster block names role `goblin` (see `config/gamemodes/jugger_horde.json` `roles` +
`npc_spawn.policy: team_roster`), or the preset-aware spawn path described in option 3 above. The test mode
`config/gamemodes/goblin_test.json` and launch mode 75 are left in place as a starting point; they are additive
and no shipped mode references them.

## Spawn wiring: what now works, and the two real blockers

**Proven (gen 894, run `20261129_194854`, evidence `evidence-3e571a0311b7`).** Five NPCs
(actors 1000–1004) emitted `npc.spawn-pose.checked` with `actor_preset=goblin` and `avatar=goblin`,
all `clear=true`. The goblin look is real: `assets/avatars/goblin/avatar.json` is `monsternormal`
with per-face `color` overrides (head green, torso/legs brown, arms dark brown) and
`src/avatar/avatar-atlas.cpp` applies those when compositing.

Route used: a temporary `npc_role: "goblin"` on the `zombie_tower` zombies team plus launch mode 76.
The edit was reverted and committed back to `npc_role: ""` right after the run.

**Blocker 1 — a custom gamemode file cannot be launched directly.**
`--mode X` always loads `config/gamemodes/X.json`; `--gamemode` does not change that
(`team_deathmatch` → `tdm`, `jugger_horde` → `jugger_horde`). An unknown mode name starts a server
with config loaded but no round logic, so data-only mode files never spawn. An RPG mode needs either
a real mode registration in code or a mode-pack/community-mode entry.

**Blocker 2 — role weapon sets are overridden.**
The human role `zombie_tower_human` should resolve `zombie_tower_humans` (5 weapons,
`config/weaponsets.json` line 184) but `npc.roster-profile-resolved` reported set 29 (`tdm`, 8
weapons). The goblin NPCs kept the standard loadout and `monster_goblin_claws` never appears in the
journal. Most likely `serverResolveActorSpawnProfile`'s explicit-weapon-set override
(`applyExplicitWeaponSet`) beats the role set. Until that is fixed, no authored monster weapon can be
proven. Next experiment, cheapest first: launch mode 76 with `"weapon_set": "goblin"`
(already set in the launch entry) and confirm set 34 + claws load; if that works, decide whether role
sets should win over the explicit lobby set in normal play.

## Goblin claws: equipped, hitting, killing (gen 902, run 20261129_205903, evidence-e8d39ec51ac2)

**Fix in `src/network/server-gamemode.cpp`:** a role with an authored `weapon_set` or
`starting_weapon` now owns its loadout. If the set key resolves it applies; if not, it falls back to
`{starting_weapon, nothing}` and emits one bounded `role.weapon-set.missing` event with the loaded set
count. An NPC with a resolved role loadout keeps it even when the host/mode default set (29) or the
TDM mode set is selected; human players still follow the host selection.

**Measured:** actors 200004–200008 resolved `role: goblin`, `weapon_set_id: 34`,
`weapons: [monster_goblin_claws, nothing]`. `weapon.contact.shape` carries a real blade capsule for
`monster_goblin_claws`; `server.damage.applied` shows goblin attackers dealing 7–12 per torso hit with
knockback (health 93 → 0); a `killed: true` hit plus `bloodtest.blood-effect.applied` confirm death and
blood.

**Second fix:** the claws had `model: null`, so the physical-contact path skipped with
`weapon.contact.pose_unavailable` ("arm or model unavailable") and did no damage. A model path
(temporarily the proven spyknife GLB) gives `resolveWeaponAttachment` real blade geometry. A dedicated
claw mesh is still needed for looks.

**Limits:** the goblin avatar is proven in run `20261129_194854` (zombie_tower shared NPCs), but the TDM
avatar policy rejects `goblin` for roster NPCs (`allowed:false`), so body and claws were proven in two
different modes — the RPG mode must combine them. The attack is the close-range contact path; there is no
authored swing clip or active-frame tint yet. A concurrent commit captured the temporary
`npc_role: "goblin"` edits in `tdm.json` and `zombie_tower.json`; both are reverted in the working tree.

## RPG mode registration (partly working) and the combined goblin proof

**Registered as data:** `config/onlinemodes.json` now has community mode `rpg_goblin` →
`gamemode_id: goblin_test` (2 teams, 16 players), appended at the end because `modestart N`
resolves by list position. Launch mode 77 runs `--mode rpg_goblin --gamemode goblin_test` on `atdm`.

The mode lookup works: `server.policy.startup` reports `mode rpg_goblin gamemode goblin_test`, then
`gamemode.match.configured` and `gamemode.npc-spawn.policy` (`team_roster`, max 4). But the round never
starts — no `network.mode.start` and no round events — so the runtime round flow is keyed to known mode
identities, not arbitrary community mode ids. A data-authored RPG mode still needs a flow registration.

**Combined proof (run `20261129_212138`, gen 902, `evidence-37f452ff0376`):** with one temporary
`tdm.json` edit (blue `npc_role: goblin`, `npc_avatar.enabled: false`), actors 200004–200008 reported
`actor_preset: goblin`, `avatar: goblin`, `weapon_set_id: 34`, `weapons: [monster_goblin_claws, nothing]`,
and their claw contacts dealt 1–9 damage per hit on the player. The edit is reverted in the working
tree; note HEAD currently contains the temporary goblin `npc_role` because a concurrent commit captured
it mid-test, so the working-tree diff is the revert.

**Still open:** a real claw mesh (placeholder is the spyknife GLB), an authored swing with active frames
plus the red active-phase tint, and reward-on-kill (owned by the RPG profile agent).

## Remaining RPG slices (in order)

1. **Goblin look.** Per-part solid color: `assets/avatars/<name>/avatar.json` stores a PNG per body face and the
   renderer binds one atlas texture, so a tint must be added where parts are drawn (`src/entities/player-render.cpp`
   bind path) plus a `color` field per part in the avatar loader. Target: green head, brown torso and legs.
2. **Attack active-phase tint.** The melee active window must be exposed to the renderer so the swinging part can
   flash 255,0,0 for exactly the damage window. The melee owner is `src/combat/weapon-swordsword.cpp` /
   `melee-client.cpp`; the claws use `spyknife` today, so decide whether to move the goblin to the `swordsword`
   contact path for authored active frames.
3. **Materials.** Per-face overlay layers (wood PNG over a brown base color), N layers with UV scale/rotation,
   reusing the avatar editor's image handling. New `config/materials.json` for surface id -> sound set + overlay
   textures; asset root `assets/textureshq/materials/`.
4. **Surface footstep sounds.** `playRandomFootstep(sizeScale)` in `src/audio/audio.cpp` is generic walk1-4. Add a
   ground-material query under the foot and a per-material sound set, optionally layered over the default.
5. **Interact -> inventory -> shop.** Reuse `src/interaction/` (press/hold prompt already exists). Inventory opens
   by command first (`issue-e1bed8c25516`), then by interact. RPG items belong in the world profile
   (`src/rpg`), not the account cloud inventory.
6. **Drop / pickup.** Real world entity reusing the physical object system; one authoritative drop event then
   roughly 1 Hz authoritative position replication; pickup on contact; conserve item count across reconnect.
7. **Chat and emotions.** Fixed list `calm/friendly/angry/scared`; per-emotion line pools in the actor preset;
   ambient timer; reuse `src/gui/hud/chat-bubble.cpp` and the existing chat network path; rate limit.
8. **Luau scripts last.** No interpreter exists today (`external/` has no Lua). Requires embedding Luau, a spec
   change from "no arbitrary downloaded scripts" to "authored local scripts allowed", server scripts plus
   client-only scripts, trigger volumes firing `onTouch` on the server tick, and an exposed API for spawn, gold,
   skybox, sounds and VFX. `docs/specs/creators/monster-authoring.md` currently forbids script execution; that
   must be amended by a human decision first.

## Ownership boundaries

- `src/rpg/*`, `src/terminal/rpg-profile-commands.cpp`, profile storage: **`rpg-data-saving-implementation`**.
  Locked decisions sent to them: per-user world root
  (`%LOCALAPPDATA%/Mimita/WorldProjects/<project>/profiles/<account>.json`), server-authoritative rewards,
  admin-gated edits via `config/dev-superadmin.local.json`.
- `src/npc/*`, `src/network/server-npcs.cpp`, NPC movement and spawn requests: **`horde-npc-stationary-fix`**.
- `config/gamemodes/payload.json`, payload runtime, map loaders: leased by the payload agent.
- `config/roles.json`, `config/weaponsets.json`, `config/actor-presets/*`, `config/weapons/*`: this session
  released both leases after commit; take a fresh lease before editing.

## Build and run

Data-only changes need no build. When code changes arrive:

```
python devscripts/build-note.py --agent <name> --changes "..." --why "..." \
  --expected-seconds <n> --files <path> [--files <path> ...]
python devscripts/agent-coord.py build request --auto --agent <name> --kind integration \
  --why "..." --expected-seconds <n> --paths <csv> --issue issue-f671d8d149fd
python devscripts/dev-loop.py --request agent-build --build-request <request>
python devscripts/dev-loop.py --start-test-run --test-launch-mode <n> --test-game-generation <gen>
python devscripts/measure-events.py <run> --event anim.ik.foot --out <path>
```

## Known traps

- Gamemode JSON rejects a missing or out-of-order field; use `gamemode_json_sync.py`.
- `dev-launch-modes.json` `modes` is a dictionary, not a list, and is under active edit.
- `userdata/` is untracked and not gitignored; do not commit another agent's profile test data.
- The goblin is currently `spyknife` (physics arm swing), not the `swordsword` authored-active-frame path. Pick one
  before authoring active-phase tint.
