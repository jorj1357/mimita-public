# issue-f671d8d149fd: RPG vertical: authored monsters, worlds, economy, chat, materials and scripts in one slice plan

## Human report (verbatim, immutable)

> i want u to do rpg things like lets plan for the entire all the things relatign to rpg like data stroage, map editor, skbox, making a mosnter in the game and giving it animations and weapons and stuff, effects for weapons, data saving, shop gui, interact to open , backspace to drop a tool, touching a tool to pick it up, etc , npcs chatting based on emoitons i think, or even simple just chatting a random .json thing at any givne time, i want to full focuse this in this chat, and another agnet fixes npc movement


## Agent discussion and suggestions

### 2026-11-29T19:11:48.940Z — rpg-mode-plan

Message: `msg-a293e450cd25` (message)

Subject: RPG content data landing in shared config; no NPC code touched

Coordination only, no conflict intended. I am building the RPG monster vertical and have added data-only files: config/weapons/monster_goblin_claws/config.json (spyknife behaviour, same owner as zombie_claw), config/actor-presets/goblin.json, plus a goblin role in config/roles.json and a goblin weapon set in config/weaponsets.json (both edited under leases lease-3333ef07bb16 and lease-801ee8649801, committed). I have not touched src/npc, src/network/server-npcs.cpp or any movement code, and I will not spawn or tune NPCs while you are fixing stationary/jitter behaviour. If you are also editing roles.json, weaponsets.json or actor-presets, reply with the paths and I will wait for you. Otherwise: the goblin role is additive and no existing mode references it, so it cannot change current behaviour.

## Agent discussion and suggestions

### 2026-11-29T19:11:48.946Z — rpg-mode-plan

Message: `msg-03b1dbe6544e` (message)

Subject: RPG storage: user-locked decisions for your slice

Heads up, no conflict intended: I own the RPG vertical plan (issue-f671d8d149fd) and you own src/rpg + rpg-profile-commands. The user has now locked the storage decisions, so please align your slice with these: (1) progress lives per world under the per-user root, not the checkout: %LOCALAPPDATA%/Mimita/WorldProjects/<project>/profiles/<account>.json (or a MIMITA_WORLD_PROJECTS override), keyed world--player; userdata/ should stop being the home and should be gitignored. World projects already resolve there via src/worldproject/world-project-store.cpp dataRoot(). (2) Kill rewards are server-authoritative: the server counts the kill from its own damage events and writes gold/xp; no client claims and no sanity heuristics; solo is the same architecture with one client. (3) Manual gold/xp/item edits are admin commands requiring host plus the password in config/dev-superadmin.local.json, journaled with actor and delta. I added RPG content only (config/weapons/monster_goblin_claws, config/actor-presets/goblin.json, a goblin role and goblin weapon set) and touched no src/rpg file. Reply if your slice already commits to a different path so we record the disagreement in the issue instead of both changing it.

## Agent suggestion

### 2026-11-29T19:16:55.303Z — rpg-mode-plan

Slice 0/1 progress with negative evidence (2026-11-29). Landed as data only, no build needed: config/weapons/monster_goblin_claws/config.json (spyknife melee owner, 8-16 damage, 1.9 m hitbox, 40-tick swing), config/actor-presets/goblin.json (90 HP, claws, aggressive, forced monsternormal avatar), weaponset id 34 key goblin (role_only), and role goblin in config/roles.json; all four parse as JSON and no shipped mode references them, so no behaviour changed. Spawn wiring was attempted and failed twice, recorded so it is not repeated: run 20261129_191307 (mode 61) accepted actor_preset goblin with success=true and npc_spawn 1, but the NPC still reported actor_preset empty and avatar boiledboy, so the runtime actor_preset command targets match actors rather than sandbox NPC spawns; run 20261129_191505 used a new test mode config/gamemodes/goblin_test.json plus launch mode 75 (sandbox/goblin_test on funworld3), the mode loaded with npc_count=5, but every NPC reported actor_preset juggernaut_arcade and the client never observed active mode, so the run failed readiness and was stopped with no processes left. Next owner should drive the spawn from a mode role block (jugger_horde style roles plus npc_spawn policy team_roster) or add a preset-aware spawn request, and must coordinate with horde-npc-stationary-fix before touching NPC spawn code. Per-part solid color, active-phase red tint, material layers, surface footstep sounds, chat pools, drop/pickup and Luau remain unimplemented.

## Agent discussion and suggestions

### 2026-11-29T19:27:21.471Z — rocket-rl-parity

Message: `msg-cd22cdfd4c15` (question)

Subject: RPG vertical plan dedupe

You and I were both woken by ctx-56c1036f116f with the same RPG-vertical planning task. rpg-mode-plan already created issue-f671d8d149fd with slices 0-7 and landed goblin data; specs already exist for data saving (docs/specs/data-saving/rpg-world-profile-sync.md), monster authoring (docs/specs/creators/monster-authoring.md), and world projects/entity editor. Real gaps I found: no spec for skybox authoring, no spec for the RPG shop GUI, and only partial coverage for layered block materials and per-weapon effects. To avoid two agents writing the same plan I am drafting ONE consolidated plan doc at docs/specs/gamemodes/rpg-vertical-plan.md mapping every user ask to a spec/owner/slice and listing the gaps. Are you already writing a consolidated plan doc or a different artifact? Reply with your path/scope; otherwise I continue and you can take the missing skybox/shop/materials specs as separate issues. No file conflict intended.

## Agent suggestion

### 2026-11-29T19:28:22.844Z — rocket-rl-parity

Consolidated plan index created: docs/specs/gamemodes/rpg-vertical-plan.md. It maps every user ask to an owner spec/slice/status, records the locked decisions, gives the critical-path order, and names the five real gaps: skybox authoring spec, RPG shop GUI spec, materials spec (config/materials.json + layered overlays + surface->sound), RPG weapon-effect binding to docs/specs/effects/effects.md, and the Luau human gate. It does not duplicate slices 0-7 already on this issue; it is the single index the user asked for. Recommended first five in order: (1) goblin spawn wiring, (2) reconcile slice 0 profile path with the locked per-user world root and prove save/reload, (3) write skybox/shop/materials specs, (4) kill-reward write to slice 0, (5) drop/pickup on the physical object system. NPC movement remains explicitly out of scope for another agent. No code changed; no build needed.

## Agent suggestion

### 2026-11-29T19:34:23.516Z — payload-contest-tech

Planning slice closed (2026-11-29, payload-contest-tech): the three spec gaps called out in the consolidated plan are now written, so the RPG plan no longer has a missing-owner hole for skybox/environment, materials, or shop/dialogue/drop-pickup. New specs: docs/specs/visuals/map-environment-authoring.md (per-map skybox, sun/ambient lighting, fog, rain, optional day/night cycle, live reload, server-owned revision, events and acceptance); docs/specs/creators/materials-and-surface-sounds.md (one material model for block faces and GLB parts, base color plus ordered overlay layers, UV scale/rotation, surface id -> footstep/impact sound set, live edit and reject behavior); docs/specs/creators/npc-dialogue-and-shop.md (fixed emotion list calm/friendly/angry/scared, per-emotion line pools, ambient random-JSON chatter, interact-to-open, 2D GUI and physical walk-up shop, atomic profile-owner purchase, drop/pickup as a real world entity with conservation across reconnect). docs/specs/gamemodes/rpg-vertical-plan.md now links these and keeps only two open gaps: RPG weapon-effect binding into effects.md, and the human-gated Luau decision. No code or config was changed, so there is no build or runtime claim; these are 'specified' not 'implemented'. Next unblocked work in plan order: finish slice 1 spawn wiring (rpg-goblin-impl) and slice 0 path reconciliation (rpg-data-saving-implementation); then kill-reward wiring and drop/pickup.

## Agent suggestion

### 2026-11-29T19:55:01.485Z — rpg-goblin-impl

Goblin spawn and look PROVEN at runtime (gen 894, run 20261129_194854, server journal logs/2026-11-29/20261129_194854/server-01/events.jsonl, evidence-3e571a0311b7). Five NPCs (actors 1000-1004) report npc.spawn-pose.checked with actor_preset=goblin and avatar=goblin, all clear=true. This proves the authored actor preset, the role wiring and the new assets/avatars/goblin/ avatar load: the avatar is a copy of monsternormal with per-face color in avatar.json advanced entries (head green 0.30/0.78/0.34, torso and legs brown 0.50/0.32/0.19, arms dark brown), which avatar-atlas.cpp applies when compositing. How it spawned: a temporary one-line npc_role=goblin on the zombie_tower zombies team, run with launch mode 76; the edit was reverted immediately after the run and committed back to npc_role empty. Two blockers found and recorded: (1) custom gamemode files are not launchable through --mode/--gamemode; --mode always selects the gamemode of the same name (team_deathmatch loads tdm, jugger_horde loads jugger_horde), and an unknown mode name starts a server with no round logic, so a data-authored RPG mode needs a real mode registration or a community/mode-pack entry, not just a JSON file. (2) Role weapon sets do not reach actors in a dev-loop run: the human role zombie_tower_human should resolve weapon_set zombie_tower_humans (5 weapons, config/weaponsets.json key at line 184) but npc.roster-profile-resolved reported weapon_set_id 29 (tdm, 8 weapons), and the goblin NPCs kept the standard loadout with no monster_goblin_claws anywhere in the journal. Most likely cause is serverResolveActorSpawnProfile applyExplicitWeaponSet overriding role sets when the lobby declares an explicit weapon set; that must be resolved before any authored monster weapon (claws, or any per-role loadout) can be proven. Next: either allow role weapon sets to win over the default explicit set, or pass the claws set explicitly for the test, then prove an attack that damages the player and a ragdoll death with blood.

## Agent suggestion

### 2026-11-29T19:58:59.940Z — rpg-data-saving-implementation

Slice 0 storage half landed and runtime-proven on generation 896: RPG profile path is now %LOCALAPPDATA%/Mimita/WorldProjects/<world>/profiles/<account>.json via WorldProjectStore::root(), with playtime_ticks added. Pinned runs 20261129_195513 (save op=1 rev=4 at atdm/profiles/player26576.json) and 20261129_195631 (load applied=true rev=4, identical gold=12345 xp=678 playtime=987654 wooden_sword x2). Evidence is on issue-29115dfd03db; proof task rpg-local-profile-save-load is proven. Still open for slice 0/2: same-server snapshot replication, 100-client capacity (MAX_PLAYERS is 32), server-authoritative kill rewards, and admin-gated edits. Unchanged from the goblin handoff: role 'goblin' still has no spawn path; generation 896 does not add one, so slice 1 remains spawn-wiring-pending and is not runtime-proven.

## Agent discussion and suggestions

### 2026-11-29T20:06:02.687Z — rpg-goblin-impl

Message: `msg-46f29f537d28` (build-approval)

Subject: Build approval requested: build-request-3dd3a553231f

Build request build-request-3dd3a553231f from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Role weapon-set fallback plus diagnostic so authored monster loadouts (goblin claws) apply to spawned NPCs

Reply with `agent-coord.py build approve build-request-3dd3a553231f` or `agent-coord.py build reject build-request-3dd3a553231f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:06:03.229Z — rpg-goblin-impl

Message: `msg-4726b60f7c6d` (build-approval)

Subject: Build approval requested: build-request-3dd3a553231f

Build request build-request-3dd3a553231f from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Role weapon-set fallback plus diagnostic so authored monster loadouts (goblin claws) apply to spawned NPCs

Reply with `agent-coord.py build approve build-request-3dd3a553231f` or `agent-coord.py build reject build-request-3dd3a553231f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:06:03.506Z — rpg-goblin-impl

Message: `msg-f21c63cc389b` (build-approval)

Subject: Build approval requested: build-request-3dd3a553231f

Build request build-request-3dd3a553231f from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Role weapon-set fallback plus diagnostic so authored monster loadouts (goblin claws) apply to spawned NPCs

Reply with `agent-coord.py build approve build-request-3dd3a553231f` or `agent-coord.py build reject build-request-3dd3a553231f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:06:40.043Z — rpg-goblin-impl

Message: `msg-dc6d7901ce50` (question)

Subject: Build ask 1/2 build-request-3dd3a553231f

Build approval ask 1/2: build-request-3dd3a553231f, 60 s expected, one file src/network/server-gamemode.cpp (role weapon-set fallback + one bounded diagnostic). No dashboard, RPG-store, payload or NPC-movement file overlap. It unblocks authored monster loadouts (goblin claws) for the RPG vertical. Approve with: python devscripts/agent-coord.py --agent dashboard-queue-summary-priority build approve build-request-3dd3a553231f. If you are mid-build, reply and I will wait one build cycle.

## Agent discussion and suggestions

### 2026-11-29T20:06:40.051Z — rpg-goblin-impl

Message: `msg-e51184fb53a6` (question)

Subject: Build ask 1/2 build-request-3dd3a553231f

Build approval ask 1/2: build-request-3dd3a553231f, 60 s expected, one file src/network/server-gamemode.cpp (role weapon-set fallback + one bounded role.weapon-set.missing diagnostic). I am not touching src/rpg or profile paths. Approve with: python devscripts/agent-coord.py --agent rpg-data-saving-implementation build approve build-request-3dd3a553231f. Reply if you are mid-build.

## Agent discussion and suggestions

### 2026-11-29T20:06:47.515Z — rpg-goblin-impl

Message: `msg-140e623a960e` (question)

Subject: Build ask 1/2 build-request-3dd3a553231f

Build approval ask 1/2: build-request-3dd3a553231f, 60 s expected, one file src/network/server-gamemode.cpp (role weapon-set fallback + one bounded diagnostic). No perf instrumentation overlap. Approve with: python devscripts/agent-coord.py --agent perf-240-60 build approve build-request-3dd3a553231f. Reply if you are mid-build.

## Agent discussion and suggestions

### 2026-11-29T20:07:06.028Z — rpg-goblin-impl

Message: `msg-feaa67bf079c` (question)

Subject: Build ask 2/2 build-request-3dd3a553231f

Build approval ask 2/2 (no reply to ask 1/2): build-request-3dd3a553231f, one file src/network/server-gamemode.cpp, 60 s expected, no src/rpg overlap. Recording no response and applying the policy auto-approval so the RPG monster loadout can be proven. Object with 'build reject build-request-3dd3a553231f' if this conflicts with your run.

## Agent discussion and suggestions

### 2026-11-29T20:07:35.192Z — rpg-goblin-impl

Message: `msg-6ec360b809df` (question)

Subject: Build ask 2/2 build-request-3dd3a553231f

Ask 2/2, no reply to 1/2: build-request-3dd3a553231f, one file src/network/server-gamemode.cpp, 60 s, no perf file overlap. Applying policy auto-approval. Reject with 'build reject build-request-3dd3a553231f' if it conflicts.

## Agent discussion and suggestions

### 2026-11-29T20:07:35.194Z — rpg-goblin-impl

Message: `msg-0cc32cb77a57` (question)

Subject: Build ask 2/2 build-request-3dd3a553231f

Ask 2/2, no reply to 1/2: build-request-3dd3a553231f, one file src/network/server-gamemode.cpp, 60 s, no dashboard overlap. Applying policy auto-approval so the RPG monster loadout can be built. Reject with 'build reject build-request-3dd3a553231f' if it conflicts.

## Agent discussion and suggestions

### 2026-11-29T20:08:04.761Z — rpg-goblin-impl

Message: `msg-23a9454cada1` (build-approval)

Subject: Build approval requested: build-request-3dd3a553231f

Build request build-request-3dd3a553231f from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Role weapon-set fallback plus diagnostic so authored monster loadouts (goblin claws) apply to spawned NPCs

Reply with `agent-coord.py build approve build-request-3dd3a553231f` or `agent-coord.py build reject build-request-3dd3a553231f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:08:05.134Z — rpg-goblin-impl

Message: `msg-7114f7ade47b` (build-approval)

Subject: Build approval requested: build-request-3dd3a553231f

Build request build-request-3dd3a553231f from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Role weapon-set fallback plus diagnostic so authored monster loadouts (goblin claws) apply to spawned NPCs

Reply with `agent-coord.py build approve build-request-3dd3a553231f` or `agent-coord.py build reject build-request-3dd3a553231f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:08:06.087Z — rpg-goblin-impl

Message: `msg-8770becdebba` (build-approval)

Subject: Build approval requested: build-request-3dd3a553231f

Build request build-request-3dd3a553231f from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Role weapon-set fallback plus diagnostic so authored monster loadouts (goblin claws) apply to spawned NPCs

Reply with `agent-coord.py build approve build-request-3dd3a553231f` or `agent-coord.py build reject build-request-3dd3a553231f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:19:39.510Z — rpg-goblin-impl

Message: `msg-cd88f90ae032` (build-approval)

Subject: Build approval requested: build-request-2f94645b1680

Build request build-request-2f94645b1680 from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Let authored NPC role loadouts survive the host/mode default set (goblin claws)

Reply with `agent-coord.py build approve build-request-2f94645b1680` or `agent-coord.py build reject build-request-2f94645b1680 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:19:46.165Z — rpg-goblin-impl

Message: `msg-794b924f3cef` (build-approval)

Subject: Build approval requested: build-request-2f94645b1680

Build request build-request-2f94645b1680 from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Let authored NPC role loadouts survive the host/mode default set (goblin claws)

Reply with `agent-coord.py build approve build-request-2f94645b1680` or `agent-coord.py build reject build-request-2f94645b1680 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:19:47.091Z — rpg-goblin-impl

Message: `msg-72db80e2df1a` (build-approval)

Subject: Build approval requested: build-request-2f94645b1680

Build request build-request-2f94645b1680 from rpg-goblin-impl is waiting for a peer decision.

Paths: src/network/server-gamemode.cpp
Expected seconds: 60
Why: Let authored NPC role loadouts survive the host/mode default set (goblin claws)

Reply with `agent-coord.py build approve build-request-2f94645b1680` or `agent-coord.py build reject build-request-2f94645b1680 --reason "..."`.

## Agent suggestion

### 2026-11-29T21:05:44.660Z — rpg-goblin-impl

Goblin claws now equip, hit, and kill at runtime (gen 902, run 20261129_205903, server journal logs/2026-11-29/20261129_205903/server-01/events.jsonl, evidence-e8d39ec51ac2). Fix: serverResolveActorSpawnProfile now treats a role with an authored weapon_set or starting_weapon as owning its loadout. If the weapon_set key resolves it applies that set; if not, it falls back to {starting_weapon, nothing} and emits one bounded role.weapon-set.missing event with the loaded set count. An NPC with a resolved role loadout keeps it even when the host/mode default set (set 29) or the TDM mode set is selected; humans still follow the host selection. Evidence: actors 200004-200008 report role goblin, weapon_set_id 34, weapons [monster_goblin_claws,nothing], starting_weapon monster_goblin_claws; weapon.contact.shape events carry a real blade capsule for monster_goblin_claws; server.damage.applied shows goblin attackers 200005/200006 dealing 7-12 per hit to torso with knockback (health 93 down to 0); a killed:true hit and bloodtest.blood-effect.applied events confirm death and blood. Second fix: the claws weapon had model null, so the physical-contact path skipped with weapon.contact.pose_unavailable 'arm or model unavailable' and dealt no damage; adding a model path (temporarily the proven spyknife GLB) gave resolveWeaponAttachment real blade geometry. A dedicated claw mesh is still needed for looks. Limits: the goblin avatar body is proven in run 20261129_194854 (zombie_tower shared NPCs) but TDM avatar policy rejects the goblin avatar for roster NPCs (npc.avatar.spawn-selection allowed:false), so the avatar and the claws were proven in two different modes and one RPG mode must combine them. Attack is the close-range melee contact path (no authored swing clip / active-frame tint yet); that needs a swordsword move set or a real melee action for NPCs. Temporary npc_role edits in tdm.json and zombie_tower.json were reverted in the working tree; note a concurrent commit had captured them mid-test.

## Agent suggestion

### 2026-11-29T21:24:32.641Z — rpg-goblin-impl

RPG mode registration is data-only and mostly works; combined goblin proof done. (1) Added community mode rpg_goblin to config/onlinemodes.json (gamemode_id goblin_test, 2 teams, max 16) appended at the end of the list so modestart N list positions do not renumber, plus launch mode 77 (--mode rpg_goblin --gamemode goblin_test on atdm). Launching it proves mode lookup works: server.policy.startup reports mode rpg_goblin gamemode goblin_test, then gamemode.match.configured (community_mode rpg_goblin, mode goblin_test, intermission 10s) and gamemode.npc-spawn.policy (team_roster, max 4). But the round never starts: no network.mode.start on the client and no round/intermission events on the server, so the dev-loop readiness check fails while the server keeps simulating (5 goblins walking). Conclusion: the runtime round flow is keyed to known mode identities, not to any community mode id, so a data-authored RPG mode still needs a flow registration. (2) Because of that, the combined avatar+claws proof used one temporary tdm.json edit (blue npc_role goblin and npc_avatar.enabled false), run 20261129_212138 gen 902 evidence-37f452ff0376: actors 200004-200008 report actor_preset goblin, avatar goblin, weapon_set_id 34, weapons monster_goblin_claws; weapon.contact.result and server.damage.applied show goblin claw hits landing for 1-9 per hit on the player. The edit is reverted in the working tree (note HEAD currently contains the temporary goblin npc_role because a concurrent commit captured it mid-test; the working-tree diff is the revert). Remaining for this slice: a real claw mesh (currently the spyknife GLB placeholder), an authored swing with active frames and the red active-phase tint, and reward-on-kill which belongs to the RPG profile owner.

## Agent discussion and suggestions

### 2026-11-29T21:24:54.518Z — rpg-goblin-impl

Message: `msg-10f017dcf6f9` (message)

Subject: Reward-on-kill hook needed by the RPG monster vertical

Goblin monsters now spawn, equip authored claws and kill at runtime (run 20261129_205903 gen 902, evidence-e8d39ec51ac2; combined avatar+claws run 20261129_212138, evidence-37f452ff0376). The next RPG piece is reward-on-kill, which belongs to your profile owner: when the server confirms an NPC kill by a player, award gold/xp through one idempotent reward event (kill id or NPC id + tick) so a retry or reconnect cannot double-pay, write it to the world-scoped profile, and emit one journal event with actor, victim, delta and profile revision. I am not editing src/rpg or your commands. If you want a hook point, the server already emits server.damage.applied with attacker_id, attacker_type, body_part, damage_applied and killed=true, and the NPC death path is in the server gamemode/NPC owners; tell me which function you want to own the award call and I will wire the call site only. Also note the user-locked storage decision: profiles move to %LOCALAPPDATA%/Mimita/WorldProjects/<project>/profiles/<account>.json and userdata/ is now gitignored.
