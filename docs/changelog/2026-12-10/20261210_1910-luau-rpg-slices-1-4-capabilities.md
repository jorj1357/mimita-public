// 2026-12-10 19:10 UTC
/* purpose
* record the Luau-first RPG slices 1-4 capability delivery: profile save/load,
* reward/shop, combat feedback, and world-authoring capabilities
* include the native owner map, the read-only feed decisions, and pinned proof
* this file DOES NOT claim the creator's world content is authored
* this file DOES NOT rewrite historical changelogs
*/

# Luau RPG slices 1-4: profile persistence, rewards/shop, combat feedback, world capabilities

# Task

- Task ID: `issue-f671d8d149fd` (RPG), related `issue-5534074d9309` (Luau)
- Agent: `rpg-luau-migration` (with `rpg-luau-cont` for the slice-1 store)
- Focus: deliver slices 1-4 as reviewed Luau capabilities; the human creator
  authors the healing pool, zones, shop placement, and monster rules afterwards
- Status: capabilities implemented and runtime-proven on generation 1191;
  world content authoring is intentionally left to the creator
- Date: 2026-12-10
- Tree: shared checkout, uncommitted working changes

# Requested behavior

- Slice 1: the server-accepted profile survives leave/rejoin and death; a local
  test edit never silently replaces it.
- Slice 2: rewards and shop decisions are authored in Luau over the existing
  damage-share ledger and shop transaction; the reward audit still holds/denies
  an unreasonable chain and shows the server-owned red/black alert.
- Slice 3: confirmed hits drive damage numbers, effects, and camera feedback
  through existing presentation owners, with no client authority.
- Slice 4: the creator can spawn/remove/heal actors, set NPC behavior/loadout,
  add interaction targets and trigger volumes, set environment, and set/return
  to spawn from Luau.
- Deliver capabilities only; the creator authors the world content.

# Decision record

## Change 1: slices 1-4 ship capabilities, not world content

- Problem/evidence: the RPG acceptance names authored content (healing pool,
  zones, shop placement, monster rules), but the creator wants to build that
  content themselves on top of usable capabilities rather than wait for a
  second content pipeline. The user decision is recorded in
  `docs/specs/gamemodes/rpg.md` and `docs/specs/mods/luau-scripting.md`.
- Options:
  1. Ship capabilities plus a first-pass authored world - rejected because the
     creator explicitly reserved world content and a competing content pass would
     duplicate or overwrite their work.
  2. Ship the reviewed capability layer and prove each call against its native
     owner - chosen.
- Why this option: it gives the creator the composition surface they asked for,
  keeps one owner per visible quantity, and leaves content authorship where the
  creator wants it.
- Falsifiable check: if a creator-composed world script can call each capability
  and the journal shows its proof event with no `luau.api.denied`,
  `luau.authority.attempt`, or crash, the capability layer is usable.
- Rollback: the native gameplay path remains the reference; a capability can be
  disabled in the registry without changing behavior.

## Change 2: reward/combat callbacks are bounded read-only feeds

- Problem/evidence: `reward.on_kill` and `combat.on_hit` need event data, but a
  second reward or damage state would violate `R-REWARD-SHARE-01` and the
  one-owner rule. The existing reward ledger and damage owner are the only
  authority.
- Options:
  1. Let Luau recompute rewards/damage from replicated state - rejected because
     it creates a second authority and can disagree with the server.
  2. Expose bounded per-tick projections (`pendingKillRewards`,
     `pendingConfirmedHits`) drained by the script host - chosen.
- Why this option: the native owner still decides and records; Luau only
  observes the decision and composes presentation/policy.
- Falsifiable check: a script callback sees the same kill/reward numbers and hit
  damage the native event records, and a missing consumer cannot grow memory.
- Rollback: remove the callback lists; the native events are unchanged.

## Change 3: shop.purchase reuses the one shop transaction

- Problem/evidence: `R-SHOP-TXN-01` owns idempotency, the result packet,
  broadcast, and accepted revision. A direct store call from Luau would skip
  delivery and broadcast.
- Options:
  1. Call `RpgProfileStore::purchaseSessionProfile` directly - rejected because
     it bypasses the buyer result packet and peer broadcast.
  2. Build one `RpgShopRequestPacket` and call the existing
     `MimitaNet::handleShopRequest` - chosen.
- Why this option: one transaction path, one idempotency record, one result
  event; server-initiated request ids use the high half so they cannot collide
  with client ids.
- Falsifiable check: `luau.shop.purchase` and `rpg.shop.purchase.applied` (or
  `.rejected`) appear for the same offer, and a replay does not charge twice.
- Rollback: remove the capability; the client shop path is unchanged.

## Change 4: build budget and corrupt-object repair

- Problem/evidence: the 1080 s whole-DLL cap timed out a valid four-file change,
  and three objects in cache `7c60d17ffcf193fb` were 288-byte empty stubs,
  causing `undefined symbol: PauseMenu::*`, `ScenarioRecorder::*`, and
  `registerMapEditorCommands`.
- Options:
  1. Keep the 1080 s cap and retry - rejected because it repeatedly killed
     valid builds and wasted the same compile work.
  2. Raise the cap to 3600 s and quarantine only the three empty objects
     (`.o.corrupt-*`), never deleting them - chosen.
- Why this option: it matches the user-approved one-hour budget and the
  documented `REG-2026-11-27` self-repair, and it avoids a full cold rebuild.
- Falsifiable check: the next build publishes a generation whose DLL contains
  the new capability strings and links all 738 sources.
- Rollback: restore the old cap and the quarantined objects if needed.

# Changes

- `src/luau/luau-script-host.cpp`: profile save/load; `reward.on_kill` /
  `get_share`; `shop.offers` / `purchase`; `combat.on_hit`; `effect.spawn`;
  `ui.damage_number`; `camera.shake`; `actor.spawn/remove/heal`;
  `npc.set_behavior/set_loadout`; `interaction.add/on_activate`;
  `trigger.add/on_touch/on_leave`; `environment.set`;
  `world.set_spawn/return_to_spawn`; bounded feeds and callbacks.
- `src/rpg/rpg-profile-store.h/.cpp`: `profiles-server/<account>` accepted
  namespace, `enqueueSessionSave/Load`, worker-side apply, monotonic revision
  (slice 1, authored with `rpg-luau-cont`).
- `src/network/server-gamemode.h/.cpp`: bounded `KillRewardRecord` and
  `ConfirmedHitRecord` projections plus `serverNpcRewardShare`; one record per
  authoritative kill/damage decision.
- `src/network/server-damage.cpp`: record one confirmed hit for every applied
  player/NPC damage result.
- `config/luau/capabilities.json`: 21 new reviewed entries (50 total);
  regenerated `config/luau/mimita-api.luau` and
  `docs/specs/mods/luau-api-reference.md`.
- `devscripts/dev_loop/game_build.py`: whole-DLL attempt cap 1080 s -> 3600 s.
- `docs/specs/mods/luau-scripting.md`, `docs/specs/gamemodes/rpg.md`,
  `docs/specs/mods/luau-rpg-capability-gap.md`: capability contract, decision,
  and implementation status.
- `devscripts/scenarios/luau_profile_capability_v1.json`,
  `devscripts/scenarios/luau_rpg_capabilities_v1.json`: pinned proofs.

# Evidence

## Source

- `packet_registry_codegen.py --check` = `ok packets=88`.
- Header fanout: `dependency_graph.py --affected src/network/server-gamemode.h`
  = 36 sources (below the 50-source plan threshold).
- Build notes: `f452d43ec662`, `e0a9c7bc83fd`, `ae00c98a3609`; the last one
  records the corrupt-object quarantine and the 2400 s expectation.

## Build

- Build attempt `game-dll-20261210T185226360708Z-d63925` published generation
  **1191**; DLL `build/game/generation-1191/game-g1191.dll`, sha256
  `ee7715a5b66c02961eb8b52360a04bf46d6e8f40363bba1550792d74a26874f3`.
- The DLL contains `luau.reward.share`, `luau.reward.kill`,
  `luau.trigger.touch`, `luau.shop.purchase`, `luau.actor.spawn`,
  `luau.combat.hit`, `luau.effect.spawn`, and `profile.save.queued` strings.
- Build repair: objects `1232e760a4b99e0e0e13`,
  `660798cea9930cc29d0d`, `8351ad2a07ef2acbdd53` were 288-byte empty stubs and
  were preserved as `.o.corrupt-*`; the next attempt recompiled them and linked
  738/738 sources.

## Runtime (pinned isolated runs)

- Probe projects live under `%LOCALAPPDATA%/Mimita/WorldProjects/`:
  `luau-gravity-demo` (slice 1 probe) and `luau-rpg-capabilities` (slice 2-4
  probe). The capability scenario opens the latter on the client because
  `currentWorldProjectId()` is the client script source; the server project is
  pinned with `luau_project`.
- Profile proof, generation 1191, run `20261210_190143`, server journal
  `logs/2026-12-10/20261210_190143/server-01/events.jsonl`:
  - `luau.profile.read` gold 1000, xp 17720, revision 1008;
  - `luau.profile.grant` +10 gold / +5 xp, reason `slice1-proof`,
    `source_event_id=1`, revision 1009;
  - two `luau.profile.grant.rejected` `invalid-arguments`;
  - `luau.profile.save.complete` operation 1, revision 1009, path
    `profiles-server/RL_TEST__luau_profile_capabilit.json`;
  - `luau.profile.load.complete` operation 2, applied true, revision 1010.
  - Scenario verdict PASS, 11 assertions.
- Capability proof, generation 1191, run `20261210_190516`, server journal
  `logs/2026-12-10/20261210_190516/server-01/events.jsonl` and client journal
  `logs/2026-12-10/20261210_190516/client-01/events.jsonl`:
  - `luau.shop.offers` count 9; `luau.shop.purchase` offer `iron_sword` and
    native `rpg.shop.purchase.rejected` reason `already owned`;
  - `luau.actor.spawn` actor 100 hp 50; `luau.actor.heal` player 1 health 100;
    `luau.actor.remove` actor 100;
  - `luau.npc.behavior` preset `default`; `luau.npc.loadout` 1 weapon
    `revolver`;
  - `luau.combat.hit` damage 999 victim 100; `luau.reward.share` victim 100;
  - `luau.interaction.add` target 1; `luau.interaction.activate` target 1
    player 1; `luau.trigger.touch` for player 1 and NPC 100;
  - `luau.environment.set` fog true; `luau.world.spawn` (0,0,3);
    `luau.world.return_to_spawn` applied true;
  - client `luau.effect.spawn` label `cap-probe`; `luau.client.presentation`
    `ui.damage_number` damage 7 and `camera.shake` pitch 0.4 yaw 0.2;
  - no `luau.api.denied`, no `luau.authority.attempt`, no crash.
  - Scenario verdict PASS, 22 assertions.
- Task proofs verified: `rpg-luau-slice1-profile-rejoin`,
  `rpg-luau-slice2-rewards-shop`, `rpg-luau-slice3-combat-feedback`,
  `rpg-luau-slice4-world-capabilities`.

## Human review

- Not claimed. The creator will author the world content and judge combat/audio
  feel and editor usability.

# Follow-ups and risks

- `reward.get_share` returned `found=false` in the probe because the script's
  damage is server-owned (no player contributor); a player-damaged NPC is the
  next proof.
- `shop.purchase` was rejected as `already owned` in the persistent test
  profile; a fresh profile or a different offer should prove an applied
  purchase.
- Interaction prompts and environment presentation are local today; the
  server-owned targets/volumes are proven by their host events, not by a
  replicated prompt. A replicated interaction owner is a follow-up.
- Known cache regression `REG-2026-11-27` remains open; this run used the
  documented quarantine path.

# Handoff and disaster annex (2026-12-10 22:30 UTC)

- Handoff written: `docs/handoffs/2026-12-10-luau-sandbox-items-tools-handoff.md`
  — proven state (gen 1191, runs `20261210_190143`/`20261210_190516`), scope
  items 1-5, deferred world deformation, owner files/functions, build-train
  rules, proof template, and open decisions.
- Disaster annex written: `docs/specs/gamemodes/disaster-luau-packages.md` —
  one `disaster.luau` per disaster, `mimita.disaster.define/list/start/stop/
  force/pool/status`, pool/sequence/forced selection, safe live edit, mandatory
  cleanup, and `R-DISASTER-LUAU-01..04` events.
- Router updated so both documents are discoverable from the disaster and Luau
  rows (`docs/ROUTER.md`).
- Decision recorded in the annex Decision log: the native disaster runtime
  stays the scheduler; Luau owns the definition/phases. Contexts
  `ctx-e540e557577f`, `ctx-4d885fa5429e`; issue `issue-f671d8d149fd`.
- Wake request `wake-5c8d2a9aa6c5` launched a new top-level OpenCode chat for
  agent `luau-sandbox-capabilities` with the handoff as its task brief
  (child PID 25948, log
  `.dev/agent-wake/logs/2026-12-10T22-30-22.129Z-luau-sandbox-capabilities.log`).
- No runtime proof is claimed for the handoff/annex; they are documents. The
  disaster annex is `draft` (only `active` is normative).
