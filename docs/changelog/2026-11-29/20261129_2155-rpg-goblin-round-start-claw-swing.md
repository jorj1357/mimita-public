# RPG goblin: community mode starts rounds, authored claw mesh, NPC swing + active tint

# Task

- Owner: `rpg-goblin-next` (wake session `ses_dd6cb91c2ffe`)
- Issue: `issue-f671d8d149fd` (RPG vertical tracker)
- Handoff executed: `docs/handoffs/2026-11-29-rpg-goblin-next-agent-handoff.md`
- Focus: Task 1 (make registered community mode `rpg_goblin` start rounds), Task 2 (real claw mesh), Task 3 (authored swing with active frames and red active-phase tint).
- Status: TASKS 1 AND 2 RUNTIME-PROVEN; TASK 3 IMPLEMENTED AND ACTION-PROVEN, RED TINT PENDING HUMAN VISUAL CHECK.
- Date, time, timezone: 2026-11-29T21:55Z

# Pre-existing changes

- `src/network/server-gamemode.cpp` already held the previous session's role weapon-set ownership fix; this session added a lifecycle gate on top.
- `src/rpg/*`, `src/terminal/rpg-profile-commands.cpp`, `src/network/rpg-profile-sync*`, `config/hot-reload/packet-ledger.json` are owned by `rpg-profile-sync`; the only touch here was the packet-ledger line-number refresh produced by the required `packet_registry_codegen.py --check`.
- `src/physics/physical-entity.cpp` and `src/vehicles/vehicle-system.cpp` are other agents' edits and were compiled as part of the shared batch, not modified here.
- A duplicate interactive session (`ses_dd6c8f6e2ffe`) shares the `rpg-goblin-next` name. It adopted this session's roster gate and added only a bounded `gamemode.lifecycle.classified` diagnostic on top in `src/network/server-gamemode.cpp`.

# Requested behavior

A registered community mode that maps to a real gamemode id must actually start its match lifecycle, not only configure it. The authored goblin needs a real claw mesh and a visible swing whose attacking arm flashes red during the active phase.

# What landed

1. **Task 1 — generic lifecycle gate** (`src/network/server-gamemode.cpp`): the shared FFA/TDM/elimination state machine now also accepts `activeModeRules.npcSpawnPolicy == "team_roster"`. `rpg_goblin` -> `goblin_test` therefore enters INTERMISSION -> COUNTDOWN -> GO -> ACTIVE instead of falling through to the 1v1 duel switch, which has no INTERMISSION case. No mode-id string was added.
2. **Task 2 — real claw mesh** (`assets/objects/weapons/goblin-claws.glb`, ~2.9 KB): three tapered hooked prongs plus a palm block, 30 triangles, elongated on X (bounds min `(-0.05,-0.22,-0.20)` max `(0.9,0.22,0.09)`). `config/weapons/monster_goblin_claws/config.json` `model.path` now points at it.
3. **Task 3 — authored swing + active tint** (data + two render-path edits):
   - `config/weapons/monster_goblin_claws/config.json` stays `behavior_type: melee` (the proven PhysicalContact damage owner) and adds `components.melee` with `animation_only: true`, one `claw_swing` action (windup 6 / active 8 / recovery 12 ticks), procedural right-arm pose, on-start swing audio, `npc_selectable`, plus `lungeRange: 3.1` and `npcGuardTicks: 45`.
   - `src/network/multiplayer-interpolation.cpp`: animation-only move sets now publish `<action>_<phase>` in `weapon_pose_action_state`, so the client knows windup/active/recovery from the replicated `weaponActionIndex`/`weaponActionStartTick`.
   - `src/entities/player-render.cpp`: the attacking `rightArm` is tinted red only while `weapon_pose_action_state` ends in `_active`.
   - Rationale recorded on the issue: keeps the proven damage path, avoids changing the ssbm-only NPC melee damage gate, and rides the existing replicated action state.

# Evidence

- Build gen 905, code hash `a215a378c869be9fe021de11a29f490a9b4537146fc7c57cf38a6f1253755a17`, DLL `build/game/generation-905/game-g905.dll`, status ok.
- Pinned run `20261129_214820` (launch mode 77, generation 905), dev-loop reported **online**.
  - Server `network.mode.start` `stage=active`, `community_mode=rpg_goblin`, `mode=goblin_test`, `participants=10`, `npc_count=9` at tick 1419 (also `stage=countdown` at tick 1199, `match.countdown.complete` at tick 1373).
  - Client `network.mode.start` `stage=active` and `network.mode.active` (`src/network/community-match-client.cpp`).
  - `npc.spawn-pose.checked` for actors 1000-1004: `actor_preset=goblin`, `avatar=goblin`.
  - `weapon.contact.shape` for `monster_goblin_claws` with a non-empty blade capsule; **zero** `weapon.contact.pose_unavailable` (Task 2 mesh loads).
  - `weapon.action.start` `actor_type=npc`, `weapon=monster_goblin_claws`, `action=claw_swing`, `animation_only=true` (Task 3 action fires for NPCs).
  - `weapon.contact.result` with `action=claw_swing`, 2-8 damage, `server.damage.applied` `source=physical_contact`, `bloodtest.blood-effect.applied`, and `killed:true` kills.
  - Client `weapon.melee.moveset_loaded` `definition_id=monster_goblin_claws`, `action_count=1`.
- Proof records: `evidence-761b993acfde` (`network.mode.start`, Task 1), `evidence-3b9e1cfd4487` (`weapon.contact.shape`, Task 2), `evidence-3a3e4ac09446` (`weapon.action.start`, Task 3).
- Test run stopped via `dev-loop.py --stop-test-run 20261129_214820` (PIDs 3260, 13308); its journals are retained. Processes 18564/31096 belong to another session's run `20261129_214849` and were left untouched.

# Build postmortem (gen 905)

- `why` present; expected 600 s, actual 151.6 s (under budget). Compile 102.4 s, object scan 24.1 s, link 13.0 s.
- Slowest TU `src/network/server-gamemode.cpp` 63.8 s (expected; large network TU).
- Max per-TU queue wait 64.5 s at 4 jobs because another agent's batch shared the slot; peak host CPU 100%, minimum free RAM 603 MB.
- A prior batch at 21:41 failed at `codegen check failed: packet_registry_codegen.py` from a peer's stale packet ledger; the required `packet_registry_codegen.py --check` then reported `ok packets=80` and the rebuild succeeded.

# Known limits

- The shared lifecycle emits `network.mode.start stage=active` and `match.countdown.complete`, not the objective-round `round.active` event the handoff named. The handoff's `round.active` belongs to the objective-round state machine; `goblin_test` has no `victory.type=rounds`. This is recorded rather than forcing `goblin_test` through the objective lifecycle.
- `gamemode.team-roster.resolved` reported `actual_per_team=[5,5]` (9 generated NPCs): 5 blue attackers plus 4 red allies that fill the human's team. The acceptance text said "4 blue goblins"; the count differs because the existing roster fills both teams to capacity. Not changed here.
- The red active-arm tint is code-complete and the action replication is proven, but **no human has visually confirmed the red arm flash yet**. A pinned run with a human look at one goblin walking and clawing is still required.
- Task 4 reward-on-kill remains owned by `rpg-data-saving-implementation`.

# Next

1. Human visual check of the red right-arm flash during `claw_swing` active frames on a gen >= 905 mode-77 run.
2. Decide whether the shared team-roster lifecycle should emit a generic `round.active` alias so acceptance language and journals agree.
3. If the 4-red-ally roster is wrong for an RPG mode, make the per-team `players`/`npcs` flags authoritative in `reconcileTeamRosterNpc`.
