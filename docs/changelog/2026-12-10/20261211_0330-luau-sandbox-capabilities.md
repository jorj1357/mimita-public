// 2026-12-11 03:30 UTC
/* purpose
 * record the Luau sandbox capability delivery (slices 1-5): world items,
 * weapon grant/equip, actor grab, replicated interaction prompts, and
 * project-hosted client script distribution
 * include the owner-reuse decisions and pinned proof identities
 * this file DOES NOT claim thrown-actor landing damage, weapon rejoin
 * survival, or downloaded-project approval UX
 * this file DOES NOT rewrite historical changelogs
 */

# Luau sandbox capabilities: items, weapons, grab, prompts, remote project

# Task

- Task ID: `issue-f671d8d149fd` (RPG), related `issue-5534074d9309` (Luau)
- Agent: `luau-sandbox-capabilities` (wake `wake-5c8d2a9aa6c5`, handoff
  `docs/handoffs/2026-12-10-luau-sandbox-items-tools-handoff.md`)
- Focus: implement sandbox capabilities 1-5 in order, spec-first, over the
  existing native owners; defer world deformation (item 6)
- Status: all five slices implemented and runtime-proven (see Evidence);
  slices 1-2 proven on generation 1196, slices 3-5 on generation 1200
- Date: 2026-12-11
- Tree: shared checkout, uncommitted working changes

# Requested behavior

- A dropped/spawned tool is a real world entity with a stable instance id;
  walk-over, interact, or click performs one server-authoritative pickup
  into the accepted profile inventory; dropping moves it back.
- A picked-up weapon (mace, rocket launcher) can be granted/equipped by the
  player and fired through the native weapon owner.
- The gravity gun grabs parts and actors (NPCs and players) and throws
  them; part impact damage stays with the native body-contact owner.
- Script interaction targets show prompts for remote clients and activate
  through the shared interact input.
- A project-hosted world is joinable: joined clients receive and run the
  approved client-context scripts.
- Defer world deformation to its own spec/train.

# Decision record

## Change 1: items extend the existing drops owner, no second inventory

- Problem/evidence: the handoff assumed no item owner, but
  `src/network/server-rpg-drops.cpp` already moves one copy between the
  session profile and a physical entity (kill-free `item_drop` command +
  walk-over tick, `R-ITEM-DROP-01`). A parallel Luau inventory would fork
  conservation.
- Options:
  1. New Luau item store - rejected: second inventory state, duplicate
     conservation racing the native drop path.
  2. Extend the drops owner (`serverRpgSpawnWorldItem`,
     `serverRpgPickupWorldItem`, `serverRpgRemoveWorldItem`,
     `serverRpgDropItemEx`) and bind Luau to it - chosen.
- Why this option: one copy, one transaction, one event family
  (`rpg.item.*`) for native and scripted paths alike.
- Falsifiable check: profile count + world copies stay constant across
  spawn/pickup/drop except logged despawn; second pickup of one instance
  is rejected `not-found` and charges nothing (proven run `20261211_005955`).
- Rollback: remove the new owner entry points; native drop/pickup is
  unchanged (the `Ex` variant wraps the original function).

## Change 2: weapon grant/equip write the native runtime fields

- Problem/evidence: attack authority resolves from `equippedWeaponId` plus
  `weaponRuntimes` with lazy-grant (`server-attack.cpp`). A
  `weapon.swing` capability would be a second damage path.
- Options:
  1. Script-side weapon damage capability - rejected: second damage path.
  2. `player.grant_weapon` inserts `ownedWeaponIds` + initialized runtime
     (spawn-init mirror); `equip_weapon` sets the same fields native input
     equip writes, gated by registry + `serverCommunityWeaponAllowed` -
     chosen.
- Why this option: respawn rebuilds runtimes from `ownedWeaponIds`, so
  grants survive respawn for free; damage/cadence are the native numbers.
- Falsifiable check: a granted rocket fires `weapon.attack.result
  accepted=1` before and after `respawn_all` with no
  `weapon_not_equipped` (proven run `20261211_005955`). Observed limit: a
  server-side equip does not push the local WeaponSystem until respawn
  (recorded in `R-LUAU-WEAPON-01`); the scenario equips via native
  `equipweapon`, which resolves against the granted ownership.
- Rollback: remove the bindings; native equip/attack is unchanged.

## Change 3: actor grab is a host pin; thrown-actor damage stays unowned

- Problem/evidence: actors are not physical entities, so the constraint
  spring cannot hold them. `server.h` fanout is 81 sources, so the hold
  record lives in the Luau host (`HeldActor`), pinned in the fixed-tick
  script phase before replication, generation-checked (death/respawn/
  disconnect releases).
- Options:
  1. Add a held flag to `ServerPlayer`/`ServerNpc` and suppress their
     movement owners - rejected for now: 81-TU header fanout in the same
     train as a 196-TU packet header; revisit if pin fighting is observed.
  2. Host-side pin writing authoritative pos/vel (and the NPC body)
     each tick - chosen.
- Why this option: no header fanout, server stays authoritative, and the
  pin endpoint at snapshot time is the anchor by construction.
- Falsifiable check: held NPC replicates at the anchor, `luau.actor.hold`
  advances, throw applies velocity, and a respawned target releases the
  hold (`actor_respawned`, observed run `20261211_005317` probe flaw with a
  130 m-away spawn; fixed probe grabs a near NPC). Thrown-actor landing
  damage has no native owner and is explicitly not invented here.
- Rollback: remove `HeldActor`; part grab (constraint spring) is unchanged.

## Change 4: one chunked snapshot packet for prompts and client scripts

- Problem/evidence: prompts are local-only and client scripts only load a
  locally opened project. The map-config snapshot already proves chunked
  reliable JSON distribution (1024 B chunks vs the 1200 B datagram budget).
- Options:
  1. Per-target prompt packets + a separate script packet - rejected:
     churn and two assembly paths.
  2. One packet (`PACKET_LUAU_SNAPSHOT = 91`) with a kind discriminator
     (1 = client project, 2 = interactions), revisioned, hash-checked,
     256 KiB MVP cap with loud rejection - chosen.
- Why this option: one assembly/validation path; client-context scripts
  only, so a tampered or server-context payload is rejected whole; the
  host-local exclusion is client-side (`applyRemoteClientProject`), which
  also fixes the dedicated-pair first-joiner being excluded by `isHost`.
- Falsifiable check: a client that never opened the project shows
  `luau-remote` prompt, activates it, the server emits
  `luau.interaction.activate`, and the distributed client script produces
  `luau.effect.spawn` (proven runs `20261211_031819`, `20261211_030041`).
- Rollback: stop sending kind 1/2; clients keep local project behavior.

## Change 5: build trains with fast fail-fix-retry cycles

- Problem/evidence: attempt 1 failed pre-compile on a stale packet ledger
  (a peer edited `server-gamemode.cpp` after seal); attempt 2 hit one
  `const char*` compile error after 915 s of host-saturation queue waits;
  attempt 3 found the leftover `.c_str()` call site.
- Options: retry same train vs reseal - reseal chosen each time (manifest
  hashes are the contract). Postmortem cause for the 915 s attempt was
  per-TU queue wait (max 897 s, host CPU 99%), recorded on the issue;
  later attempts compiled in ~45 s when the host was idle.
- Falsifiable check: `packet_registry_codegen.py --check` ok (89 packets)
  before every seal; sealed manifest hashes match the live tree at submit.

# Changes

- Specs: `docs/specs/mods/luau-scripting.md` (sandbox contract
  `R-LUAU-ITEM-01`, `R-LUAU-WEAPON-01`, `R-LUAU-GRAB-01`,
  `R-LUAU-PROMPT-01`, `R-LUAU-REMOTE-01` + decision log),
  `docs/specs/mods/luau-rpg-capability-gap.md` (follow-on status).
- Items: `src/network/server-rpg-drops.cpp` spawn/pickup/remove/`Ex`
  entry points, per-item lifetime, static-drop gravity/pickup anchoring;
  declarations in `src/network/server.h`.
- Luau host: `src/luau/luau-script-host.cpp/.h` - 13 new capabilities
  (items, profile reads, weapon grant/equip/unequip/state, actor
  grab/release/throw), `HeldActor` pin + hold snapshots kind 2,
  player-relative script volumes, snapshot caches,
  `applyRemoteClientProject` validation, remote client poll branch;
  `config/luau/capabilities.json` (+ regenerated API reference/stub, 63
  entries).
- Networking: `src/network/schema/packet-luau.h` (`PACKET_LUAU_SNAPSHOT`
  91 in `packets.h`), sender + dirty-broadcast in
  `src/network/server-gamemode.cpp/.h`, join sends in
  `src/network/server-packets.cpp`, publish drain in
  `src/game/server-runtime-module.cpp`, client assembly + prompt
  registration in `src/network/multiplayer-tick.cpp` (file-static
  assembly; `multiplayer-context.h` untouched), `--luau-project` in
  `src/network/net_mode.cpp/.h` consumed by `runServer`
  (`src/network/server.cpp`); packet registry/ledger regenerated.
- Probe: project `luau-sandbox-probe` under
  `%LOCALAPPDATA%/Mimita/WorldProjects` (server+client probe scripts,
  blobs written to the content store) and scenarios
  `luau_sandbox_items_weapons_v1`, `luau_sandbox_grab_prompts_v1`,
  `luau_sandbox_remote_project_v1` (pinned EXE build_id + game generation).

# Evidence

## Source

- `packet_registry_codegen.py --check` = `ok packets=89` before every seal.
- Header fanout measured: `packets.h` 196, `server.h` 81,
  `luau-script-host.h` 7, `net_mode.h` 12 (batched into single trains).

## Build

- Generation 1195 (attempt `game-dll-20261211T002421502537Z-5436f8`,
  dll sha256 `44378dbf…2792`): first full compile of slices 1-5.
- Generation 1196 (attempt `game-dll-20261211T005554168380Z-94d90e`):
  static-drop gravity/pickup-anchor fix.
- Generation 1197 (attempt `game-dll-20261211T010154847145Z-20b4e3`):
  snapshot sender no longer excludes the `isHost` player.
- Generation 1198 (attempt `game-dll-20261211T010754804682Z-d0ef98`):
  player-relative script volumes.
- Generation 1199 (attempt `game-dll-20261211T013241031438Z-d42e1b`):
  grab/pickup boolean validation returns.
- Generation 1200 (attempt `game-dll-20261211T021504670892Z-74bc00`, dll
  sha256 `0794cf21…a5d6e`): replicated prompt priority 2.
- Failed attempts recorded on the issue: stale ledger (attempt
  `…235245456240Z-872f4b`), `const char*` compile errors (attempts
  `…235952075602Z-101147`, `…001804126586Z-e59bd0`).

## Runtime (pinned isolated runs)

- Slices 1-2 PASS: run `20261211_005955` on generation 1196, scenario
  `luau_sandbox_items_weapons_v1` 13/13 assertions, `execution_complete`.
  Server journal shows `luau.item.spawned/pickup/dropped`,
  `rpg.item.picked_up` (explicit + walk-over), mace
  `luau.player.weapon_rejected` (weapon-set), rocket grant+equip,
  `weapon.attack.result accepted=1` before and after `respawn_all`, no
  `luau.api.denied` / `luau.authority.attempt` / crash. Task proofs
  `luau-sandbox-slice1-items` (`task-proof-e987a634272f`) and
  `luau-sandbox-slice2-weapons` (`task-proof-b8f37dea6ae2`) verified.
  A final-generation rerun on 1200 was blocked three times by isolated
  command delivery timeouts (runs `20261211_031916`, `…031958`, `…032042`);
  the 1196 PASS stands and later changes do not touch the item/weapon
  paths except additive boolean returns.
- Slices 3-4 PASS: run `20261211_031819` on generation 1200, scenario
  `luau_sandbox_grab_prompts_v1` 12/12 assertions. Server:
  `luau.actor.grabbed/hold/thrown`, `luau.world.part_grabbed/part_thrown`,
  `luau.interaction.activate`, `luau.trigger.fired`; client:
  `luau.snapshot.received`, `luau.interactions.received`,
  `interaction.prompt.shown` owner `luau-remote`,
  `luau.remote_interaction.prompt_activated`. Body-contact part damage
  additionally observed in runs `20261211_021320` / `…_030316`
  (`impact.body_contact.applied`). Task proofs
  `luau-sandbox-slice3-grab` (`task-proof-4d35deb2647a`) and
  `luau-sandbox-slice4-prompts` (`task-proof-4a60c2f60bc8`) verified.
  `impact.body_contact.applied` was 0 in the final B run (crate throw
  missed the NPC that attempt; the event is shape/context dependent and
  was proven in the earlier runs on the same code path).
- Slice 5 PASS: run `20261211_030041` on generation 1200, scenario
  `luau_sandbox_remote_project_v1` 8/8 assertions. Client (never opened
  the project locally): `luau.snapshot.received` kind 1,
  `luau.remote_project.received`, `luau.script.loaded` (client-probe),
  `luau.effect.spawn`, `luau.client.presentation` x2; no
  `luau.remote_project.rejected`, denied, or authority attempt. Task
  proof `luau-sandbox-slice5-remote-project`
  (`task-proof-44e80dfacede`) verified.
- Journals: `logs/2026-12-11/<run>/server-01/events.jsonl` and
  `.../client-01/events.jsonl` per run above.

## Human review

Not performed in this session. Feel (grab pin smoothness vs movement-owner
suppression), prompt visuals, and viewmodel immediacy need human review;
the server-side equip-to-viewmodel lag is recorded above.

# Follow-ups and risks

- Thrown-actor landing damage has no native owner (not invented here);
  needs a contact-authority decision before actors can damage on throw.
- Weapon rejoin survival: grants survive respawn, not rejoin
  (`ownedWeaponIds` is per-session); a rejoin script must re-grant from
  persisted profile items.
- Snapshot wire cap is 256 KiB (datagram-bound); larger client projects
  are rejected loudly until a pacing design lands. Downloaded-project
  approval UX and live tamper proof remain distribution follow-ups
  (validation is implemented; the tamper case was not driven live).
- Isolated command delivery timeouts under host saturation aborted many
  attempts at random steps; retries succeeded. Considered infra friction,
  recorded on the issue.
- World deformation (item 6) remains deferred per handoff.
- `docs/issues/README.md` regenerated by coordination tooling is not part
  of this change set.
