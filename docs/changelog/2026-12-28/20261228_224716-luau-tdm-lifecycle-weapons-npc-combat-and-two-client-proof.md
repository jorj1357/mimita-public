// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Luau TDM lifecycle, weapons, NPC combat and two-client proof

# Task

- Task ID: session-20261228-224700
- Session ID: session-20261228-224700
- Owner: lua-tdm-734b
- Focus: issue-734b62c71cd1
- Summary: Complete Luau ownership slices for TDM lifecycle/team/map voting, Luau-authored weapon definitions and NPC combat decisions; record generation 1706 two-client runtime proof and remaining gaps.
- Status: implemented
- Date, time, timezone: 2026-12-28T22:47:14+00:00
- Branch: codex/creative-studio
- Base commit: 6cf2756ca031fc8001464703d0a2de12dcecc983
- Final commit: 6cf2756ca031fc8001464703d0a2de12dcecc983

# Pre-existing changes

- Shared tree already contained concurrent agents' aim-trainer, input, GUI,
  session, tool, NPC policy and documentation changes; this session preserved
  them and only edited its own TDM/Luau/weapon/NPC files plus a minimal
  shared-tree compile fix in the untracked `src/tools/aim-tool-runtime.cpp`
  owned by another agent (reported to its owner).

# Requested behavior

Continue `issue-734b62c71cd1`: keep Team Deathmatch playable while moving
lifecycle, teams, map voting, actor poses, movement, NPC decisions and
revolver/shotgun/rocket-launcher behavior into editable Luau with
authoritative multiplayer replication and two-client proof.

# Decision record (required for every source or config change)

## Change: Run Luau pose broadcast while Luau owns the lifecycle
- Problem and observed evidence: run `20261228_201616` on generation 1701
  proved Luau lifecycle commits and scoring but zero `luau.pose.received`
  because `serverGamemodeTick` returned early in the `luauMatchControlled`
  branch before the full-rig pose broadcast.
- Options considered:
  1. Duplicate the pose broadcast inside the early branch - rejected because
     duplicate-owners would create two paths that can drift.
  2. Move the existing pose broadcast before the early return - chosen.
- Why this option: one broadcast owner runs for both native and Luau-controlled
  paths without changing lifecycle behavior.
- Falsifiable check: two-client run `20261228_203053` on generation 1702
  emitted 3276/2167 mode-5 six-limb `luau.pose.received` rows while Luau
  committed phases and scores (see
  `docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md`).
- Rollback: restore the pose block position in
  `src/network/server-gamemode.cpp`.

## Change: Luau team capacity/assignments and authoritative map vote
- Problem and observed evidence: native TDM still owned team capacity and
  map rotation, and the Luau-controlled early return skipped pending manual
  map application; run `20261228_202702`/`222450` showed invalid map
  candidates and redundant same-map reloads.
- Options considered:
  1. Native TDM-specific vote HUD/policy or client-authoritative selection -
     rejected because competing-policy would compete with the Luau owner and
     break server authority.
  2. Extend `game.commit_match` with validated `team_capacity` and
     `team_assignments`, add `game.assign_team` and server-owned map vote
     capabilities/kind-5 replication plus a client-context vote UI, and apply
     pending manual map changes before the Luau early return - chosen.
- Why this option: Luau owns timing, capacity, tie-break and selection while
  native validates, tallies, replicates and applies roster/spawn/map-load
  primitives; candidates are restricted to live-swappable maps and votes open
  after round 1 so joined clients share the startup map.
- Falsifiable check: run `20261228_224057` on generation 1706 opened a vote
  after round 1, selected `dust2cyberiav4`, `request_map` accepted, map loaded,
  and both clients reached `network.mode.active` on `dust2cyberiav4` (tick
  4884) with map-vote snapshots and pose rows.
- Rollback: revert the capability/snapshot/script changes; native fallback
  remains.

## Change: Authored Luau weapon definitions over shared weapon owners
- Problem and observed evidence: revolver, shotgun and rocket launcher
  model/animation/effects/gameplay were still native JSON-only; issue asks for
  editable Luau definitions with authoritative execution and replication.
- Options considered:
  1. Parallel Luau weapon simulation or server-only overlays - rejected
     because duplicate-authority would duplicate damage owners or leave clients
     presenting baseline models/animations/effects.
  2. Add `weapon.define`/`weapon.clear` validating an overlay into existing
     `WeaponRegistry`/`WeaponConfig`, execute through existing attack/
     projectile/explosion/damage owners, and replicate hash-addressed snapshot
     kind 8 - chosen.
- Why this option: one authoritative weapon owner and presentation path; base
  definitions remain the documented fallback after clear/reject.
- Falsifiable check: server `luau.weapon.define` hashes for revolver/shotgun/
  rocket_launcher match client `luau.weapon.definition_received` hashes in runs
  `20261228_224057` and `20261228_225104`, and native shot/projectile/
  explosion/kill events use all three authored weapon ids.
- Rollback: clear overlays with `weapon.clear` or revert the files.

## Change: Luau NPC combat decisions and respawn-aware loadout
- Problem and observed evidence: native NPC targeting/fire intent still
  competed with Luau movement policy; after respawn native
  `respawnServerNpc` re-applied the default weapon set and NPCs fell back to
  sword/chainsaw in run `20261228_224057`.
- Options considered:
  1. A second Luau NPC weapon/projectile path - rejected because
     duplicate-owners would duplicate shared native weapon legality/damage
     owners.
  2. Add bounded `npc.set_combat` target/fire intent checked by native target
     selection and fire gate; track `spawn_generation` in the script and
     re-apply the Luau loadout per life - chosen.
- Why this option: Luau decides targeting/fire/loadout while native keeps
  physics, ammo, cooldown and damage execution; the generation check survives
  respawns.
- Falsifiable check: `luau.world.npc_combat_input` correlates with
  `npc.combat-input.applied/outcome`, and run `20261228_225104` on generation
  1706 emitted 24 loadout rows across 14 respawns with all three authored
  weapons producing native shot/projectile/explosion/kill outcomes.
- Rollback: clear decisions / revert `npc.set_combat` and script changes.

## Change: Bind Luau API namespaces by name
- Problem and observed evidence: generation 1705 run `20261228_214209`
  quarantined TDM server/client scripts at `mimita.log.info` because
  non-contiguous `kApiFunctions` entries added concurrently overwrote
  namespace tables.
- Options considered:
  1. Keep `kApiFunctions` manually contiguous - rejected because
     manual-ordering is fragile under concurrent edits.
  2. Resolve each namespace table by name in `installApi` - chosen.
- Why this option: ordering of the table no longer determines binding
  correctness for any capability.
- Falsifiable check: both TDM scripts load and start on generation 1706 with
  no `attempt to call a nil value` (`luau.script.failed` = 0 in runs
  `20261228_224057` and follow-up).
- Rollback: revert `installApi` in `src/luau/luau-script-host.cpp`.

# Specification alignment

- Current specification paths:
  `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`,
  `docs/specs/mods/luau-api-reference.md`, and the routed dev-loop/NPC specs.
- Exact requirements: `R-TDM-LUAU-LIFECYCLE-01` (Luau phase/score/timer/result,
  team capacity/assignments, authoritative map vote), `R-TDM-LUAU-NPC-01`
  (Luau target/fire decisions and loadout with native execution),
  `R-TDM-LUAU-RIG-01` (shared limb ownership/pose replication),
  `R-TDM-LUAU-WEAPON-01` (authored revolver/shotgun/rocket-launcher
  definitions with authoritative outcomes), and `R-TDM-LUAU-LIVE-EDIT-01`
  (safe reload/last-good retention; live-edit proof still open).
- Why the change follows the specification: Luau owns policy and definitions;
  native retains validated roster/spawn/map-load/physics/weapon-damage
  primitives and the existing fallback path; one visible quantity has one owner.
- Conflicts or decisions: issue `issue-734b62c71cd1` remains open for human
  visual acceptance, a unified low-contention two-client run, and live-edit
  proof of this slice.

# Exact implementation changes

## Server Luau host and lifecycle (`src/luau/luau-script-host.cpp/.h`, `src/network/server-gamemode.cpp/.h`)

- Lines/functions/headings: `installApi`, `game.commit_match`,
  `game.assign_team`, map-vote API handlers/snapshot kind 5, `weapon.define`/
  `weapon.clear`, remote map-vote/weapon apply, `npc.set_combat`, TDM script
  bundling; `serverGamemodeTick` pose broadcast, Luau lifecycle branch, pending
  manual map apply helper.
- Old content or behavior: `installApi` assumed contiguous `kApiFunctions`
  namespaces; pose broadcast was after the Luau early return; native lifecycle
  owned team/vote/rotation; pending manual map changes were skipped on the Luau
  path; weapon definitions were JSON-only; NPC target/fire intent was native.
- New content or behavior: namespaces resolve by name; pose broadcast runs for
  both paths; Luau commits team/vote/lifecycle state; map vote combines server
  tally/validation with client voting UI; manual map apply runs before the Luau
  early return; weapon overlays validate into shared weapon owners and replicate
  by hash; bounded NPC combat decisions feed native target/fire gates.
- Reason: move TDM policy/definitions into editable Luau without duplicating
  authority or breaking presentation replication.
- Why unrelated behavior is preserved: native TDM fallback, shared damage/
  projectile/weapon owners, and unrelated concurrent agent edits are retained.

## Scripts (`scripts/modes/tdm/init.luau`, `scripts/modes/tdm/client.luau`)

- Added authored revolver/shotgun/rocket-launcher definitions, TDM loadout and
  combat decision loop, map-vote rotation over live-swappable maps, team
  assignment payload, and client map-vote UI.
- Follow-up fix: re-apply `npc.set_loadout` whenever `actor.spawn_generation`
  changes because native `respawnServerNpc` resets the default weapon set on
  each life (proven in run `20261228_225104`).

## Weapon overlay owners (`src/combat/weapon-registry.*`, `weapon-config.*`, `weapon-json-config.*`)

- Added validated Luau overlay state and resolution into existing registry/
  config owners with base-definition fallback on clear/reject.

## NPC combat (`src/npc/npc.cpp`, `src/npc/npc-internal.h`, `src/network/server-npcs.cpp`)

- Added duration-bounded script target/fire intent side-table, native target
  selection/fire-gate checks, and `npc.combat-input.applied/outcome` events.

## Network (`src/network/schema/packet-luau.h`, `packet-ids.h`, `server-packets.cpp`, `multiplayer-tick.cpp`, generated packet files)

- Added `PACKET_LUAU_SNAPSHOT` kinds 5 (map vote) and 8 (weapon definitions),
  packet 92 map-vote request handling, and regenerated the packet registry/ledger.

# Changed files and reverse steps

Session-owned files:

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `scripts/modes/tdm/init.luau` | TDM script without weapon/combat/vote team ownership or respawn loadout reapply | Luau lifecycle/team/vote/weapon/NPC logic with spawn-generation loadout refresh | Issue `issue-734b62c71cd1` | `git checkout -- scripts/modes/tdm/init.luau` |
| `scripts/modes/tdm/client.luau` | No bundled TDM client script | Map-vote client UI/snapshot consumer | Issue `issue-734b62c71cd1` | Remove-Item -LiteralPath 'scripts/modes/tdm/client.luau' |
| `src/combat/weapon-registry.h/.cpp`, `weapon-config.h/.cpp`, `weapon-json-config.h/.cpp` | Native JSON weapon definitions only | Validated Luau overlay with base fallback and viewmodel override | Authored weapons slice | `git checkout -- src/combat/weapon-registry.h src/combat/weapon-registry.cpp src/combat/weapon-config.h src/combat/weapon-config.cpp src/combat/weapon-json-config.h src/combat/weapon-json-config.cpp` |
| `src/luau/luau-script-host.h/.cpp` | Contiguous namespace binding; no weapon/NPC combat/team vote APIs | Name-resolved namespaces; team/vote/weapon/NPC combat APIs and remote apply | Issue `issue-734b62c71cd1` | `git checkout -- src/luau/luau-script-host.h src/luau/luau-script-host.cpp` |
| `src/network/server-gamemode.h/.cpp` | Pose broadcast after Luau early return; native-only manual map apply | Pose broadcast before early return; Luau match/vote state and shared manual-map apply | Lifecycle/map-vote slice | `git checkout -- src/network/server-gamemode.h src/network/server-gamemode.cpp` |
| `src/network/server-npcs.cpp`, `src/npc/npc-internal.h`, `src/npc/npc.cpp` | Native target/fire intent only | Bounded Luau target/fire override and outcome diagnostics | NPC combat slice | `git checkout -- src/network/server-npcs.cpp src/npc/npc-internal.h src/npc/npc.cpp` |
| `src/network/schema/packet-luau.h`, `src/network/schema/packet-ids.h`, `src/network/server-packets.cpp`, `src/network/multiplayer-tick.cpp` | No kind 5/8 snapshots or packet 92 request | Map-vote/weapon snapshots and vote request packet | Replication slice | `git checkout -- src/network/schema/packet-luau.h src/network/schema/packet-ids.h src/network/server-packets.cpp src/network/multiplayer-tick.cpp` |
| `src/host/generated/packet-registry-v1.h`, `config/hot-reload/packet-ledger.json` | Stale packet ledger | Regenerated ledger for 92 packets | Packet registry codegen | `python devscripts/packet_registry_codegen.py` after reverting packet sources |
| `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md` | Missing capability/docs entries | Generated 235-entry registry/docs | Luau API docs generator | `python devscripts/luau-api-docs.py` after reverting capability list |
| `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` | Migration-in-progress contract | Decision logs and slice status updated with 1706 evidence | Record decisions/status | `git checkout -- docs/specs/gamemodes/luau-authored-teamdeathmatch.md` |
| `docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md`, `20261228-weapons-npc-mapvote.md`, `20261228-225104-measure.json` | No slice evidence | Durable proof documents and extracted measurement | Evidence record | Remove-Item the three evidence files |
| `docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md` | Issue thread | Appended evidence/status suggestions | Issue record | append-only; do not rewrite |

Working-tree capture below includes concurrent agents' preserved edits and
generated/untracked files that this session did not own:

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/luau/capabilities.json` |  |  |  | git checkout -- config/luau/capabilities.json |
| `config/luau/mimita-api.luau` |  |  |  | git checkout -- config/luau/mimita-api.luau |
| `config/world-projects/templates/aimtrainer/map.json` |  |  |  | git checkout -- config/world-projects/templates/aimtrainer/map.json |
| `config/world-projects/templates/aimtrainer/scripts/main.luau` |  |  |  | git checkout -- config/world-projects/templates/aimtrainer/scripts/main.luau |
| `config/world-projects/templates/aimtrainer/template.json` |  |  |  | git checkout -- config/world-projects/templates/aimtrainer/template.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev_loop/parallel_test_runs.py` |  |  |  | git checkout -- devscripts/dev_loop/parallel_test_runs.py |
| `docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md` |  |  |  | git checkout -- docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md` |  |  |  | git checkout -- docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md |
| `docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md` |  |  |  | git checkout -- docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md |
| `docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md` |  |  |  | git checkout -- docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md |
| `docs/specs/gamemodes/aim-trainer-multiplayer.md` |  |  |  | git checkout -- docs/specs/gamemodes/aim-trainer-multiplayer.md |
| `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` |  |  |  | git checkout -- docs/specs/gamemodes/luau-authored-teamdeathmatch.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `scripts/modes/tdm/init.luau` |  |  |  | git checkout -- scripts/modes/tdm/init.luau |
| `src/combat/weapon-config.cpp` |  |  |  | git checkout -- src/combat/weapon-config.cpp |
| `src/combat/weapon-config.h` |  |  |  | git checkout -- src/combat/weapon-config.h |
| `src/combat/weapon-json-config.cpp` |  |  |  | git checkout -- src/combat/weapon-json-config.cpp |
| `src/combat/weapon-json-config.h` |  |  |  | git checkout -- src/combat/weapon-json-config.h |
| `src/combat/weapon-registry.cpp` |  |  |  | git checkout -- src/combat/weapon-registry.cpp |
| `src/combat/weapon-registry.h` |  |  |  | git checkout -- src/combat/weapon-registry.h |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/engine/engine-tick-net.cpp` |  |  |  | git checkout -- src/engine/engine-tick-net.cpp |
| `src/entities/player-animation.cpp` |  |  |  | git checkout -- src/entities/player-animation.cpp |
| `src/gui/ui-system-buttons.cpp` |  |  |  | git checkout -- src/gui/ui-system-buttons.cpp |
| `src/host/generated/packet-registry-v1.h` |  |  |  | git checkout -- src/host/generated/packet-registry-v1.h |
| `src/input/input-poll.cpp` |  |  |  | git checkout -- src/input/input-poll.cpp |
| `src/input/input-poll.h` |  |  |  | git checkout -- src/input/input-poll.h |
| `src/input/input-router.cpp` |  |  |  | git checkout -- src/input/input-router.cpp |
| `src/input/input-state.h` |  |  |  | git checkout -- src/input/input-state.h |
| `src/luau/luau-app-ui.cpp` |  |  |  | git checkout -- src/luau/luau-app-ui.cpp |
| `src/luau/luau-app-ui.h` |  |  |  | git checkout -- src/luau/luau-app-ui.h |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/luau/luau-script-host.h` |  |  |  | git checkout -- src/luau/luau-script-host.h |
| `src/network/multiplayer-context.h` |  |  |  | git checkout -- src/network/multiplayer-context.h |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/network/physical-entity-replication.cpp` |  |  |  | git checkout -- src/network/physical-entity-replication.cpp |
| `src/network/schema/packet-ids.h` |  |  |  | git checkout -- src/network/schema/packet-ids.h |
| `src/network/schema/packet-input.h` |  |  |  | git checkout -- src/network/schema/packet-input.h |
| `src/network/schema/packet-luau.h` |  |  |  | git checkout -- src/network/schema/packet-luau.h |
| `src/network/server-damage.cpp` |  |  |  | git checkout -- src/network/server-damage.cpp |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-gamemode.h` |  |  |  | git checkout -- src/network/server-gamemode.h |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `src/network/server-packets.cpp` |  |  |  | git checkout -- src/network/server-packets.cpp |
| `src/network/server-players.cpp` |  |  |  | git checkout -- src/network/server-players.cpp |
| `src/network/server.h` |  |  |  | git checkout -- src/network/server.h |
| `src/npc/npc-internal.h` |  |  |  | git checkout -- src/npc/npc-internal.h |
| `src/npc/npc.cpp` |  |  |  | git checkout -- src/npc/npc.cpp |
| `board.tmp.json` |  |  |  | Remove-Item -LiteralPath 'board.tmp.json' |
| `builds.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds.tmp.json' |
| `builds2.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds2.tmp.json' |
| `builds3.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds3.tmp.json' |
| `builds4.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds4.tmp.json' |
| `config/world-projects/templates/aimtrainer/scripts/menu.luau` |  |  |  | Remove-Item -LiteralPath 'config/world-projects/templates/aimtrainer/scripts/menu.luau' |
| `config/world-projects/templates/aimtrainer/scripts/multiplayer.luau` |  |  |  | Remove-Item -LiteralPath 'config/world-projects/templates/aimtrainer/scripts/multiplayer.luau' |
| `devscripts/scenarios/aimtrainer_mp_beam_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_beam_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_bow_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_bow_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_cleanup_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_cleanup_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_duel_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_duel_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_grapple_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_grapple_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_gui_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_gui_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_host_departure_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_host_departure_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_isolation_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_isolation_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_join_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_join_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_metrics_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_metrics_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_scope_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_scope_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_session_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_session_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_vote_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_vote_v1.json' |
| `docs/changelog/2026-12-28-aim-trainer-decisions-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28-aim-trainer-decisions-proof.md' |
| `docs/changelog/2026-12-28-aim-trainer-team-prompt.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28-aim-trainer-team-prompt.md' |
| `docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md' |
| `docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md' |
| `docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md' |
| `docs/handoffs/2026-12-28-aim-trainer-three-agent-prompt.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-28-aim-trainer-three-agent-prompt.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-32a84b88cf35.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-32a84b88cf35.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-8367ae77aa65.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-8367ae77aa65.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-9646e8047892.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-9646e8047892.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-ac3890601e9d.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-ac3890601e9d.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-b1e05fb7a0ac.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-b1e05fb7a0ac.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-bf869e02eb0b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-bf869e02eb0b.md' |
| `docs/specs/gamemodes/aim-trainer-multiplayer-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/gamemodes/aim-trainer-multiplayer-proof.md' |
| `scripts/modes/tdm/client.luau` |  |  |  | Remove-Item -LiteralPath 'scripts/modes/tdm/client.luau' |
| `src/luau/luau-session-state.cpp` |  |  |  | Remove-Item -LiteralPath 'src/luau/luau-session-state.cpp' |
| `src/luau/luau-session-state.h` |  |  |  | Remove-Item -LiteralPath 'src/luau/luau-session-state.h' |
| `src/metrics/` |  |  |  | Remove-Item -LiteralPath 'src/metrics/' |
| `src/network/server-player-aux.h` |  |  |  | Remove-Item -LiteralPath 'src/network/server-player-aux.h' |
| `src/npc/npc-aim-policy.cpp` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-aim-policy.cpp' |
| `src/npc/npc-aim-policy.h` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-aim-policy.h' |
| `src/npc/npc-script-action.cpp` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-script-action.cpp' |
| `src/npc/npc-script-action.h` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-script-action.h' |
| `src/tools/` |  |  |  | Remove-Item -LiteralPath 'src/tools/' |
| `sync_c10.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c10.tmp.json' |
| `sync_c11.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c11.tmp.json' |
| `sync_c12.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c12.tmp.json' |
| `sync_c13.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c13.tmp.json' |
| `sync_c14.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c14.tmp.json' |
| `sync_c15.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c15.tmp.json' |
| `sync_c16.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c16.tmp.json' |
| `sync_c17.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c17.tmp.json' |
| `sync_c18.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c18.tmp.json' |
| `sync_c2.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c2.tmp.json' |
| `sync_c3.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c3.tmp.json' |
| `sync_c4.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c4.tmp.json' |
| `sync_c5.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c5.tmp.json' |
| `sync_c6.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c6.tmp.json' |
| `sync_c7.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c7.tmp.json' |
| `sync_c8.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c8.tmp.json' |
| `sync_c9.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c9.tmp.json' |

# Contract / ABI changes

- Contract: additive Luau capabilities (`game.commit_match` team fields,
  `game.assign_team`, map vote APIs/client `vote_map`, `weapon.define`/
  `weapon.clear`, `npc.set_combat`), `PACKET_LUAU_SNAPSHOT` kinds 5/8, and
  packet 92 map-vote request.
- Version bump: no protocol version bump; payload kinds and packet id are
  additive in the regenerated 92-packet ledger.
- Compatibility: clients without a kind-5/8 update ignore or reject unknown
  payload kinds; weapon overlays fall back to documented base definitions after
  clear/rejection.
- Reverse: revert the capability/snapshot/packet source changes and regenerate
  the packet registry/API docs.

# State / schema changes

- Domain: Luau script runtime and network snapshot/request schema.
- Old schema: match commit had lifecycle/score fields only; snapshot kinds 5/8
  absent; no map-vote request packet.
- New schema: commit includes validated `team_capacity` and
  `team_assignments`; kind 5 carries map-vote state; kind 8 carries
  hash-addressed weapon definitions; packet 92 carries vote requests; durable
  journals record `luau.weapon.define`, `luau.weapon.definition_received`,
  `luau.npc.loadout`, `luau.world.npc_combat_input`, `npc.combat-input.*`,
  and map-vote/team events.
- Migration: none for saved data; build generation 1706 carries the C++ changes
  and the current `scripts/modes/tdm/init.luau` is loadable without a rebuild.
- Reverse: restore prior packet/schema files and regenerate artifacts; no data
  migration to reverse.

# Deleted paths

- Path: none.
- Before: n/a.
- Why: n/a.
- Reverse: n/a.

# Diagnostics

- Owner/category: Luau TDM script + network/weapon/NPC owners; categorized
  `luau.*`, `npc.shot`, `npc.combat-input.*`, `server.damage.applied`,
  `npc.projectile-created`, `world.destructible-explosion`, `kill.reward`.
- Input: Luau `weapon.define`/`npc.set_loadout`/`npc.set_combat`, server-side
  native shots/projectiles/damage, map-vote requests.
- Decision: script-owned policy and definitions validated/executed by native
  owners.
- Output: journal proof rows with source hashes, definition hashes, actor/
  weapon ids, and outcome fields.
- Failure or rejection reason: `luau.weapon.definition_rejected`,
  `luau.script.failed`, `npc.fire-blocked` (`reloading`, `no_line_of_sight`,
  `target_dead`, `start_reload`), and `luau.world.npc_combat_input.rejected`
  (10 at roster transition in `20261228_225104`).
- Rate limiting: existing tick budget/diagnostics rate limiting; run
  `20261228_225104` logged 57 `luau.tick.budget_exceeded` rows under severe
  shared-host CPU contention.

# Validation

- Focused skill paths and results: dev-loop only; no direct compiler/build
  scripts were run. Build request `build-request-386f5dc17fb5` published
  generation 1706 after postmortem.
- Tests and exact commands:
  - `python devscripts/luau-api-docs.py --check` -> `235 entries valid and
    generated files current`.
  - `python devscripts/packet_registry_codegen.py --check` -> `ok packets=92`.
  - `python devscripts/measure-events.py 20261228_225104 ... --out
    docs/evidence/luau-tdm/20261228-225104-measure.json` -> captured pinned
    run counts/values.
  - `python devscripts/changelog.py --validate <this changelog>` -> expected
    `validate ok` after final validation.
  - `git diff --check` on session source/doc paths -> no whitespace errors.
- Build status: generation 1706 DLL SHA-256
  `fbaa099339f1937e152ec367cb374c68255fce2d838b8602d7f31b386cae1d82`,
  published 2026-12-28T22:18:40Z; postmortem
  `.dev/build-timings/game-dll-20261228T215545176911Z-d4bfd9.json` (1368.625s
  total, 1314.8s compile, 1291s max queue wait under host contention). No new
  build required for the script-only `spawn_generation` loadout follow-up.
- Runtime or hot-reload evidence:
  - `20261228_224057` (generation 1706, two clients headless, map `atdm`):
    Luau round 1 reached red 27/blue 30, results at tick 3757, intermission,
    vote selected `dust2cyberiav4` at tick 4537, `request_map` accepted tick
    4538, server loaded `dust2cyberiav4`, both clients `network.mode.active`
    map `dust2cyberiav4` tick 4884; pose and weapon snapshots received; no
    crash/script failure.
  - `20261228_225104` (generation 1706, two clients headless, map `atdm`,
    server script hash `fb689ebf...`): 24 loadout rows across 14 respawns;
    337 `npc.shot` fired rows (revolver 168, shotgun 101, rocket 68); 14 kills
    (revolver 9, shotgun 4, rocket 1); both clients received all 3 matching
    weapon definition hashes and 1289/1672 `luau.pose.received` rows. Match
    did not reach round results under host contention; stopped after capturing
    proof.
  - `20261228_224641` failed client connect under contention (not used as
    proof).
- Output files: updated spec, evidence document, measurement JSON, issue
  suggestions, and this changelog. 224057 journals were pruned; its durable
  evidence remains in `docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md`.

# Measured evidence

- Before values: generation 1702 run `20261228_203053` had no authored weapon
  definitions/NPC combat/map-vote proof; run `20261228_224057` with
  `spawn_generation` absent had NPCs fall back to `swordsword`/`chainsaw` after
  respawn.
- After values: run `20261228_225104` had 3 `luau.weapon.define` hashes
  matched by both clients; revolver 168 shots/41 hit_entity/9 kills, shotgun
  101 shots/34 hit_entity/34 pellet impacts/4 kills, rocket_launcher 68
  projectiles/64 destructible explosions/1 kill; 5104 combat inputs accepted
  with 5094 applied/5084 outcomes; 24 loadout applications/14 respawns; no
  crash or `luau.script.failed`.
- Timestamps: generation 1706 published `2026-12-28T22:18:40.414Z`; run
  `20261228_224057` server active map swap at `22:45:16Z`; run
  `20261228_225104` server started `22:51:04Z`.
- Tick/frame/network measurements: 224057 results tick 3757, map vote result
  tick 4537, client active new map tick 4884; 225104 client active ticks
  948/1890, pose rows 1289/1672, server combat counters above captured in
  `docs/evidence/luau-tdm/20261228-225104-measure.json`.

# Regression review

- Regression entry appended: no
- Why this is or is not a confirmed regression: no new confirmed regression;
  the follow-up fixed a found behavior gap (native respawn resetting the
  Luau loadout) and host contention/stall observations are environment friction,
  not a new source regression.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed (headless runs only); limb motion, authored
  weapon models/animations/effects and UI rendering remain visually unverified.
- Gameplay review: headless server journals prove lifecycle/teams/map vote,
  NPC combat/loadout, all three weapons and kills; human gameplay feel is
  unverified.
- Multiplayer review: two headless clients proved map swap, pose replication,
  map-vote snapshots and weapon definition hashes; human two-client visual
  acceptance is unverified.
- Still unverified: human visual acceptance, live-edit proof on this slice, and
  one low-contention full-duration two-client run covering all slices together.

# Agent handoff context

- Owner: lua-tdm-734b / issue-734b62c71cd1
- Focus: issue-734b62c71cd1
- Files to check: `scripts/modes/tdm/init.luau`,
  `scripts/modes/tdm/client.luau`, `src/luau/luau-script-host.cpp`,
  `src/network/server-gamemode.cpp`, `src/combat/weapon-*`,
  `src/npc/npc.cpp`, `src/network/server-npcs.cpp`,
  `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`,
  `docs/evidence/luau-tdm/*`.
- What another agent should not redo: do not rebuild generation 1706 for the
  script-only loadout follow-up, do not duplicate native weapon/team/map policy,
  do not mark the issue complete without human visual and live-edit proof.
- Next exact step: under lower host contention run one clean two-client TDM
  session (generation 1706, current script hash), perform the live-edit rule/
  NPC strategy/movement/limb-pose proof, and record human visual acceptance.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 6cf2756ca031fc8001464703d0a2de12dcecc983 / 6cf2756ca031fc8001464703d0a2de12dcecc983
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-27T19:28:18.986367Z", "latest_successful_build_id": "2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec", "latest_successful_source_generation": 1}, "game_current": {"build_mode": "debug", "code_hash": "fbaa099339f1937e152ec367cb374c68255fce2d838b8602d7f31b386cae1d82", "dll": "build\\game\\generation-1706\\game-g1706.dll", "generation": 1706, "revision": "b1a98c5d74ff620e3f836491435640059555798d1a17fbcacf5da54f0eb9ce9f", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1706\\game-g1706.dll", "generation": 1706, "published_utc": "2026-12-28T22:18:40.414Z", "revision": "b1a98c5d74ff620e3f836491435640059555798d1a17fbcacf5da54f0eb9ce9f", "status": "ready"}, "progress": {"compiled": 5, "elapsed_s": 31.699, "phase": "build_complete", "result": "success", "skipped": 85, "updated_utc": "2026-12-27T19:28:14.867Z"}}
- Generation: 1706
- Artifact: build\game\generation-1706\game-g1706.dll
- Journal path: C:\mimita-v9\logs\2026-12-28\20261228_225104\server-01\events.jsonl
- Session ID: session-20261228-224700

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`

## Captured git state

```text
M config/analytics.json
 M config/hot-reload/packet-ledger.json
 M config/luau/capabilities.json
 M config/luau/mimita-api.luau
 M config/world-projects/templates/aimtrainer/map.json
 M config/world-projects/templates/aimtrainer/scripts/main.luau
 M config/world-projects/templates/aimtrainer/template.json
 m devscripts/blender-ai
 M devscripts/dev_loop/parallel_test_runs.py
 M docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md
 M docs/issues/README.md
 M docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md
 M docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
 M docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
 M docs/specs/gamemodes/aim-trainer-multiplayer.md
 M docs/specs/gamemodes/luau-authored-teamdeathmatch.md
 M docs/specs/mods/luau-api-reference.md
 M scripts/modes/tdm/init.luau
 M src/combat/weapon-config.cpp
 M src/combat/weapon-config.h
 M src/combat/weapon-json-config.cpp
 M src/combat/weapon-json-config.h
 M src/combat/weapon-registry.cpp
 M src/combat/weapon-registry.h
 M src/engine/engine-tick-camera.cpp
 M src/engine/engine-tick-net.cpp
 M src/entities/player-animation.cpp
 M src/gui/ui-system-buttons.cpp
 M src/host/generated/packet-registry-v1.h
 M src/input/input-poll.cpp
 M src/input/input-poll.h
 M src/input/input-router.cpp
 M src/input/input-state.h
 M src/luau/luau-app-ui.cpp
 M src/luau/luau-app-ui.h
 M src/luau/luau-script-host.cpp
 M src/luau/luau-script-host.h
 M src/network/multiplayer-context.h
 M src/network/multiplayer-tick.cpp
 M src/network/physical-entity-replication.cpp
 M src/network/schema/packet-ids.h
 M src/network/schema/packet-input.h
 M src/network/schema/packet-luau.h
 M src/network/server-damage.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-gamemode.h
 M src/network/server-npcs.cpp
 M src/network/server-packets.cpp
 M src/network/server-players.cpp
 M src/network/server.h
 M src/npc/npc-internal.h
 M src/npc/npc.cpp
?? board.tmp.json
?? builds.tmp.json
?? builds2.tmp.json
?? builds3.tmp.json
?? builds4.tmp.json
?? config/world-projects/templates/aimtrainer/scripts/menu.luau
?? config/world-projects/templates/aimtrainer/scripts/multiplayer.luau
?? devscripts/scenarios/aimtrainer_mp_beam_v1.json
?? devscripts/scenarios/aimtrainer_mp_bow_v1.json
?? devscripts/scenarios/aimtrainer_mp_cleanup_v1.json
?? devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json
?? devscripts/scenarios/aimtrainer_mp_duel_v1.json
?? devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json
?? devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json
?? devscripts/scenarios/aimtrainer_mp_grapple_v1.json
?? devscripts/scenarios/aimtrainer_mp_gui_v1.json
?? devscripts/scenarios/aimtrainer_mp_host_departure_v1.json
?? devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json
?? devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json
?? devscripts/scenarios/aimtrainer_mp_isolation_v1.json
?? devscripts/scenarios/aimtrainer_mp_join_v1.json
?? devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json
?? devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json
?? devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json
?? devscripts/scenarios/aimtrainer_mp_metrics_v1.json
?? devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_v1.json
?? devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json
?? devscripts/scenarios/aimtrainer_mp_scope_v1.json
?? devscripts/scenarios/aimtrainer_mp_session_v1.json
?? devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json
?? devscripts/scenarios/aimtrainer_mp_vote_v1.json
?? docs/changelog/2026-12-28-aim-trainer-decisions-proof.md
?? docs/changelog/2026-12-28-aim-trainer-team-prompt.md
?? docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md
?? docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md
?? docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md
?? docs/handoffs/2026-12-28-aim-trainer-three-agent-prompt.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-32a84b88cf35.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-8367ae77aa65.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-9646e8047892.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-ac3890601e9d.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-b1e05fb7a0ac.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-bf869e02eb0b.md
?? docs/specs/gamemodes/aim-trainer-multiplayer-proof.md
?? scripts/modes/tdm/client.luau
?? src/luau/luau-session-state.cpp
?? src/luau/luau-session-state.h
?? src/metrics/
?? src/network/server-player-aux.h
?? src/npc/npc-aim-policy.cpp
?? src/npc/npc-aim-policy.h
?? src/npc/npc-script-action.cpp
?? src/npc/npc-script-action.h
?? src/tools/
?? sync_c10.tmp.json
?? sync_c11.tmp.json
?? sync_c12.tmp.json
?? sync_c13.tmp.json
?? sync_c14.tmp.json
?? sync_c15.tmp.json
?? sync_c16.tmp.json
?? sync_c17.tmp.json
?? sync_c18.tmp.json
?? sync_c2.tmp.json
?? sync_c3.tmp.json
?? sync_c4.tmp.json
?? sync_c5.tmp.json
?? sync_c6.tmp.json
?? sync_c7.tmp.json
?? sync_c8.tmp.json
?? sync_c9.tmp.json
```

## Captured diff stat

```text
config/analytics.json                              |    2 +-
 config/hot-reload/packet-ledger.json               |  345 +-
 config/luau/capabilities.json                      | 8553 +++++++++++++-------
 config/luau/mimita-api.luau                        |   58 +-
 .../world-projects/templates/aimtrainer/map.json   |   30 +-
 .../templates/aimtrainer/scripts/main.luau         |   23 +-
 .../templates/aimtrainer/template.json             |  110 +-
 devscripts/blender-ai                              |    0
 devscripts/dev_loop/parallel_test_runs.py          |   10 +-
 .../2026-12-28-multiplayer-aim-trainer-handoff.md  |   40 +-
 docs/issues/README.md                              |   10 +-
 ...match-fully-luau-authored-issue-734b62c71cd1.md |  322 +
 ...ltiplayer-luau-aim-traine-issue-61d8a9f0c427.md | 4989 ++++++++++++
 ...ltiplayer-luau-aim-traine-issue-61d8a9f0c427.md |   40 +
 docs/specs/gamemodes/aim-trainer-multiplayer.md    |  126 +-
 .../gamemodes/luau-authored-teamdeathmatch.md      |  185 +-
 docs/specs/mods/luau-api-reference.md              | 1316 +++
 scripts/modes/tdm/init.luau                        |  557 +-
 src/combat/weapon-config.cpp                       |   20 +
 src/combat/weapon-config.h                         |    8 +
 src/combat/weapon-json-config.cpp                  |  230 +
 src/combat/weapon-json-config.h                    |   15 +
 src/combat/weapon-registry.cpp                     |   32 +
 src/combat/weapon-registry.h                       |    8 +
 src/engine/engine-tick-camera.cpp                  |   10 +-
 src/engine/engine-tick-net.cpp                     |   19 +-
 src/entities/player-animation.cpp                  |   63 +-
 src/gui/ui-system-buttons.cpp                      |   24 +-
 src/host/generated/packet-registry-v1.h            |    5 +-
 src/input/input-poll.cpp                           |   21 +-
 src/input/input-poll.h                             |    5 +
 src/input/input-router.cpp                         |    4 +-
 src/input/input-state.h                            |    4 +
 src/luau/luau-app-ui.cpp                           |  339 +-
 src/luau/luau-app-ui.h                             |    9 +
 src/luau/luau-script-host.cpp                      | 2626 +++++-
 src/luau/luau-script-host.h                        |   16 +
 src/network/multiplayer-context.h                  |    3 +
 src/network/multiplayer-tick.cpp                   |   92 +
 src/network/physical-entity-replication.cpp        |   87 +-
 src/network/schema/packet-ids.h                    |    9 +
 src/network/schema/packet-input.h                  |    5 +
 src/network/schema/packet-luau.h                   |   62 +
 src/network/server-damage.cpp                      |   16 +-
 src/network/server-gamemode.cpp                    |  566 +-
 src/network/server-gamemode.h                      |   67 +
 src/network/server-npcs.cpp                        |   39 +-
 src/network/server-packets.cpp                     |  197 +-
 src/network/server-players.cpp                     |   14 +
 src/network/server.h                               |    5 +
 src/npc/npc-internal.h                             |   20 +
 src/npc/npc.cpp                                    |  134 +-
 52 files changed, 18011 insertions(+), 3479 deletions(-)
```

## Captured changed paths

```text
M	config/analytics.json
M	config/hot-reload/packet-ledger.json
M	config/luau/capabilities.json
M	config/luau/mimita-api.luau
M	config/world-projects/templates/aimtrainer/map.json
M	config/world-projects/templates/aimtrainer/scripts/main.luau
M	config/world-projects/templates/aimtrainer/template.json
M	devscripts/blender-ai
M	devscripts/dev_loop/parallel_test_runs.py
M	docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md
M	docs/issues/README.md
M	docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md
M	docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
M	docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
M	docs/specs/gamemodes/aim-trainer-multiplayer.md
M	docs/specs/gamemodes/luau-authored-teamdeathmatch.md
M	docs/specs/mods/luau-api-reference.md
M	scripts/modes/tdm/init.luau
M	src/combat/weapon-config.cpp
M	src/combat/weapon-config.h
M	src/combat/weapon-json-config.cpp
M	src/combat/weapon-json-config.h
M	src/combat/weapon-registry.cpp
M	src/combat/weapon-registry.h
M	src/engine/engine-tick-camera.cpp
M	src/engine/engine-tick-net.cpp
M	src/entities/player-animation.cpp
M	src/gui/ui-system-buttons.cpp
M	src/host/generated/packet-registry-v1.h
M	src/input/input-poll.cpp
M	src/input/input-poll.h
M	src/input/input-router.cpp
M	src/input/input-state.h
M	src/luau/luau-app-ui.cpp
M	src/luau/luau-app-ui.h
M	src/luau/luau-script-host.cpp
M	src/luau/luau-script-host.h
M	src/network/multiplayer-context.h
M	src/network/multiplayer-tick.cpp
M	src/network/physical-entity-replication.cpp
M	src/network/schema/packet-ids.h
M	src/network/schema/packet-input.h
M	src/network/schema/packet-luau.h
M	src/network/server-damage.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-gamemode.h
M	src/network/server-npcs.cpp
M	src/network/server-packets.cpp
M	src/network/server-players.cpp
M	src/network/server.h
M	src/npc/npc-internal.h
M	src/npc/npc.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-27T19:28:18.986367Z",
    "latest_successful_build_id": "2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec",
    "latest_successful_source_generation": 1
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "fbaa099339f1937e152ec367cb374c68255fce2d838b8602d7f31b386cae1d82",
    "dll": "build\\game\\generation-1706\\game-g1706.dll",
    "generation": 1706,
    "revision": "b1a98c5d74ff620e3f836491435640059555798d1a17fbcacf5da54f0eb9ce9f",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1706\\game-g1706.dll",
    "generation": 1706,
    "published_utc": "2026-12-28T22:18:40.414Z",
    "revision": "b1a98c5d74ff620e3f836491435640059555798d1a17fbcacf5da54f0eb9ce9f",
    "status": "ready"
  },
  "progress": {
    "compiled": 5,
    "elapsed_s": 31.699,
    "phase": "build_complete",
    "result": "success",
    "skipped": 85,
    "updated_utc": "2026-12-27T19:28:14.867Z"
  }
}
```
