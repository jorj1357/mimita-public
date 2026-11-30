# RPG goblin vertical — next agent handoff

- **From:** `rpg-goblin-impl`
- **Date:** 2026-11-29 (UTC)
- **Checkout:** `C:\mimita-v9`, branch `checkpoint/one-checkout-condensation-20261111`
- **Issue:** `issue-f671d8d149fd` (RPG vertical tracker); decisions on `issue-78c8b724ed0e`
- **Changelog:** `docs/changelog/2026-11-29/20261129_1915-rpg-vertical-plan-and-goblin-content.md`
- **Published generation at handoff:** 902 (`build/game/current.json`, status ok)
- **DLL SHA-256 of gen 902:** `bdf0cbe4269fa88d1569ccff2b5215b429cbc6410bc63f06740e49310935c22f`

## What is already proven (do not redo)

| What | Run | Evidence | Notes |
|---|---|---|---|
| Goblin preset + green/brown avatar spawn | `20261129_194854` (gen 894) | `evidence-3e571a0311b7` | actors 1000–1004, `actor_preset=goblin avatar=goblin` |
| Claws equip, contact damage, kill, blood | `20261129_205903` (gen 902) | `evidence-e8d39ec51ac2` | set 34, 7–12 dmg/hit, `killed:true`, blood effects |
| Avatar **and** claws together | `20261129_212138` (gen 902) | `evidence-37f452ff0376` | 200004–200008: preset goblin, avatar goblin, claws, 1–9 dmg/hit |

Two code fixes are in the tree and compiled into gen 902:

1. `src/network/server-gamemode.cpp` — a role with an authored `weapon_set`/`starting_weapon` owns its NPC
   loadout. Resolves the set, else falls back to `{starting_weapon, nothing}`, and emits one bounded
   `role.weapon-set.missing` event with the loaded set count. NPCs keep that loadout even when the host/mode
   default set (29) is selected; humans still follow the host set.
2. `config/weapons/monster_goblin_claws/config.json` — added a model path (temporarily the proven spyknife
   GLB at `assets/objects/weapons/mimita-spy-knife-v2.glb`). Without geometry the physical-contact path
   skipped with `weapon.contact.pose_unavailable` and dealt no damage.

## Current RPG content

```
config/roles.json                        role goblin -> actor_preset goblin, weapon_set goblin, 90 HP, aggressive
config/weaponsets.json                   id 34 key goblin, role_only, weapons [monster_goblin_claws, nothing]
config/actor-presets/goblin.json         schema 2, claws, aggressive, forced avatar goblin, presentation blood/hits
config/weapons/monster_goblin_claws/     behaviour "melee", 8-16 dmg, 40-tick swing, 1.9 m hitbox, spyknife model placeholder
assets/avatars/goblin/                   copy of monsternormal; per-face color: head green, torso/legs brown, arms dark brown
config/gamemodes/goblin_test.json        TDM-shaped: red players / blue goblin NPCs, npcs_per_wave 2, max 4, npc_avatar off
config/onlinemodes.json                  community mode rpg_goblin -> gamemode_id goblin_test (APPENDED last on purpose)
devscripts/dev-launch-modes.json         mode 75 goblin_test TDM, 76 zombie_tower proof, 77 rpg_goblin
```

## Known repository state to be careful with

- HEAD currently contains a temporary `npc_role: "goblin"` in `config/gamemodes/tdm.json` (blue team) and in
  `config/gamemodes/zombie_tower.json` (zombies team) — a concurrent agent committed the working tree while a
  proof run was in progress. Both are **reverted in the working tree**, so `git diff` shows the revert. Keep
  that revert, and do not reintroduce the temp role into shared modes for a test; prefer the `rpg_goblin` mode.
- `src/rpg/*`, `src/terminal/rpg-profile-commands.cpp`, `docs/specs/data-saving/rpg-world-profile-sync.md`
  belong to `rpg-data-saving-implementation`. Do not edit them.
- `src/npc/*`, `src/network/server-npcs.cpp`: `horde-npc-stationary-fix` territory (movement/jitter).
- `config/gamemodes/payload.json`, payload runtime, map loaders: leased by the payload agent.
- `userdata/` is now gitignored (RPG profiles move to the per-user world root).

## Task 1 — make `rpg_goblin` actually start rounds (start here)

**Observed:** launching mode 77 (`--mode rpg_goblin --gamemode goblin_test`) loads the config and configures
the match, but the round never starts:

- server emits `server.policy.startup mode=rpg_goblin gamemode=goblin_test`,
  `gamemode.match.configured` (`community_mode=rpg_goblin`, `mode=goblin_test`, intermission 10 s) and
  `gamemode.npc-spawn.policy (team_roster, max 4)`;
- there is **no** `network.mode.start` on the client and no round/intermission events on the server;
- the dev-loop readiness check therefore fails the run while the server keeps simulating (5 goblins walking,
  `npc.trace` role=goblin).

**Cause:** the runtime round flow is keyed to known mode identities (sandbox / tdm / ffa / jugger_horde / …),
not to an arbitrary community mode id.

**Where to look:** `src/network/server-gamemode.cpp` (match start, round/intermission state machine,
`serverStartCommunityMode`-style entry points, `matchMode` comparisons), `src/game/server-policy-module.cpp`
(policy → gamemode), `src/gamemode/gamemode.cpp` (rounds block). Grep for `matchMode == "tdm"` and
`network.mode.start` to find the keyed paths. Prefer making the community-mode path generic over the gamemode
`id` instead of adding another hardcoded name branch.

**Acceptance:** pinned run of launch mode 77 reaches `network.mode.start` (client) and a round.active event
(server), the 4 blue goblins spawn with avatar goblin + claws, and the dev-loop reports the run online. Then a
human look at one goblin walking and clawing.

## Task 2 — a real claw mesh

Current placeholder is the spyknife GLB. Create `assets/objects/weapons/goblin-claws.glb` (a few tapered
wedges/hooks is enough) and point `config/weapons/monster_goblin_claws/config.json` `model.path` at it.
Validate by launching and checking `weapon.contact.pose_bound` reports `loaded:true` for
`monster_goblin_claws` (a bad GLB reproduces `weapon.contact.pose_unavailable` and zero damage). The
attachment resolver derives the blade from model bounds (`src/combat/weapon-attachment.cpp`), so the mesh must
be non-empty and elongated along its longest axis.

## Task 3 — authored swing with active frames and the red active-phase tint

Today the goblin attack is the close-range contact path; there is no swing clip and no active window, which is
why the user-requested "claws flash red during the active phase" cannot happen yet.

Two options, pick one and record the choice in the issue:

1. Move the claws to a `swordsword` move set with an authored attack action (pattern:
   `config/weapons/bloodtest_bat/config.json` and `captain_falcon_moveset`): windup/active/recovery, contact
   damage window, hitboxes, audio. NPC damage for `Swordsword` is server-owned
   (`src/network/server-physical-contact-actors.cpp`), so verify an NPC actually triggers the action.
2. Expose an NPC melee-active flag from `src/network/server-melee-actions.cpp` / the contact path and tint the
   attacking arm (or weapon) red while active.

For the tint, the render already supports a per-part tint in `src/entities/player-render.cpp`
(`uColorLoc`, per-part `colors`), but note `outfitPartColors` is never populated — a per-part color from
`avatar.colors` is authored (`src/avatar/avatar.cpp` `setPartColor`) but not rendered. Wiring that is the
cheapest path to a red arm flash and also makes the avatar editor's color tab real.

**Acceptance:** pinned run with a goblin attack that shows `melee`/contact damage in the active window, the arm
or weapon visibly red only during that window, and a ragdoll death with blood. Human visual check required.

## Task 4 — reward-on-kill (owned by the profile agent)

Message already sent to `rpg-data-saving-implementation`. Contract: one idempotent reward event per confirmed
kill (kill id or victim id + tick), world-scoped profile write, one journal event with actor, victim, gold/xp
delta and profile revision. The server already emits `server.damage.applied` with `attacker_id`,
`attacker_type`, `body_part`, `damage_applied`, `killed` — use it only as evidence, not as the award trigger.
Do not edit `src/rpg`; wire the call site they name.

## Then the rest of the RPG slices

1. Per-world animation/appearance overrides (world overlay beats the global override in
   `config/animations/overrides`).
2. Materials: per-face overlay layers + solid base color + UV, `config/materials.json`, surface id → sound set.
3. Surface footstep sounds (`playRandomFootstep` is generic today; `src/audio/audio.cpp`).
4. Interact → inventory → shop (`src/interaction/` press/hold prompt exists; inventory command
   `issue-e1bed8c25516`; RPG items in the world profile, not the account cloud inventory).
5. Drop / pickup: real world entity reusing the physical object system, one authoritative drop event, ~1 Hz
   authoritative position replication, pickup on contact, no duplication/loss.
6. NPC chat + emotions: fixed list `calm/friendly/angry/scared`, line pools in the actor preset, ambient timer,
   reuse `src/gui/hud/chat-bubble.cpp` and the chat network path, rate limited.
7. Luau scripting last: no interpreter exists in `external/`; needs embedding, server + client scripts, trigger
   volumes firing `onTouch` on the server tick, exposed API. The spec now allows authored local scripts
   (`docs/specs/gamemodes/rpg.md`, `docs/specs/creators/monster-authoring.md`).

## Build and run (root dev-loop only)

```text
python devscripts/agent-coord.py begin --agent <name> --task "<task>"
python devscripts/agent-coord.py sync --agent <name>
python devscripts/agent-coord.py --agent <name> edit begin <path> --task "<why>"
# data-only changes need no build. For compiler inputs:
python devscripts/build-note.py --agent <name> --changes "..." --why "..." --expected-seconds <n> --files <path>
python devscripts/agent-coord.py build request --auto --agent <name> --kind integration \
  --why "..." --expected-seconds <n> --paths <csv> --issue issue-f671d8d149fd
# approval: two auto-approve asks then
python devscripts/agent-coord.py --agent <name> build auto-approve <request> --no-response
python devscripts/dev-loop.py --request agent-build --build-request <request>
python devscripts/dev-loop.py --start-test-run --test-launch-mode 77 --test-game-generation <gen>
python devscripts/dev-loop.py --command "actor_preset_list" --run-id <run> --client client-01 --expected-run-id <run>
python devscripts/dev-loop.py --stop-test-run <run>
python devscripts/agent-coord.py --agent <name> proof record issue-f671d8d149fd --kind integration \
  --generation <gen> --run-id <run> --event <event> --server-journal logs/<date>/<run>/server-01/events.jsonl
```

## Traps learned this session

- **Packet ledger goes stale** and blocks every build with `codegen check failed:
  packet_registry_codegen.py`. Fix with `python devscripts/packet_registry_codegen.py`, then
  `--check` must print `ok packets=80`. It can go stale again if a peer edits packets mid-build; regenerate
  immediately before requesting.
- **Build approvals**: `build auto-approve` must be called twice while the policy says `peer_active` (it records
  the asks), then once with `--no-response`; the third call approves as `auto:no_response`. `--no-ask-peers`
  alone never approves.
- **Host pressure**: builds ran at 1–7 jobs with 300 MB–4 GB free; whole-tree rebuilds took 8–12 min and one
  timed out at 1082 s. Test runs failed readiness on 6–7 s tick stalls while a build ran. Retry rather than
  bypass; record waits in the build-friction issue.
- **Mode list order**: `config/onlinemodes.json` is appended-only; inserting renumbers `modestart N`.
- **A concurrent commit can capture temporary test edits.** Revert temp mode edits immediately after a run and
  re-check `git diff` before trusting the tree.
- **TDM avatar policy** blocks the goblin avatar (`npc.avatar.spawn-selection allowed:false`). `goblin_test.json`
  has `npc_avatar.enabled=false` so the role/preset avatar wins; keep it that way for the RPG mode.
- **Weapon contact needs geometry**: without a model, `weapon.contact.pose_unavailable` and no damage.
- The goblin `weapon.contact.pose_bound` event reports `avatar:""` and `default_model:true` even when the actor
  has the goblin avatar; cosmetic, but worth checking when doing Task 3.

## Current gaps, stated plainly

- `rpg_goblin` mode configures but does not start rounds (Task 1).
- Claw mesh is a placeholder knife (Task 2).
- No authored swing, no active-frame tint (Task 3).
- No reward-on-kill yet (Task 4, profile owner).
- Materials, footstep surfaces, chat/emotions, shop/inventory, drop/pickup, Luau: not started.

## Status update — 2026-11-29 22:10Z (`rpg-goblin-next`)

Tasks 1 and 2 are done and runtime-proven; Task 3 is wired and firing but needs
a human visual check.

- **Task 1 fixed.** The managed lifecycle is now selected from gamemode data
  (`npc_spawn.policy = team_roster`) instead of a hardcoded mode-name list, plus
  a once-per-match `gamemode.lifecycle.classified` diagnostic. Pinned gen 905,
  run `20261129_214849`: dev-loop status online; server
  `match.countdown.start` (tick 1199), `match.countdown.complete` (tick 1360),
  `network.mode.start` stage=active (tick 1406, participants=10); client
  observed phases 4 -> 1 -> 7 -> 2. Proof `evidence-51bfb6b2b64a`. Spec and
  decision log: `docs/specs/gamemodes/rpg.md`.
- **Task 2 done.** `assets/objects/weapons/goblin-claws.glb` (90 verts,
  elongated) is the claws model; zero `pose_unavailable`, contact capsules
  derived, damage applied from startup goblin 1000 and roster goblin 200008.
- **Task 3 partially proven.** `claw_swing` (`animation_only`) fires on NPCs
  (`weapon.action.start`), client loads the moveset, and the right-arm
  `_active` tint is wired in `src/entities/player-render.cpp` +
  `src/network/multiplayer-interpolation.cpp`. A human must look at the red
  active window and the ragdoll/blood death.
- Open: 5 startup NPCs + 4 roster goblins = 9 NPCs although
  `npc_spawn.max_count=4`; decide whether RPG modes clear startup NPCs.
- Open: roster NPCs bound the client with an empty avatar identity
  (`fallback_reason=empty_identity`) and rendered the default model; a fix that
  seeds the authored `npc_role` avatar on the roster mirror is in the working
  tree but **unverified** because the shared tree currently fails to compile on
  a peer packet-size change (`SnapshotPacket 121232 > 32768`).
  See `docs/handoffs/2026-11-29-rpg-goblin-verification-handoff.md`.
- Reward-on-kill is still owned by `rpg-data-saving-implementation`. The later
  slices (per-world overrides, materials, surface footsteps, inventory/shop,
  drop/pickup, NPC chat, Luau) remain unstarted.
- Changelog: `docs/changelog/2026-11-29/20261129_2205-rpg-goblin-managed-start-claw-mesh-swing.md`.
