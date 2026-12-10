# Handoff — RPG GUI windows, server-accepted shop, inventory, drop/pickup (2026-12-08)

Tracker: `issue-f671d8d149fd` (tasks `rpg-rewards-and-shop`, `rpg-world-entry`).
Owner in the authoring activation: `rpg-windows-shop-drops`.
Predecessor handoff: `docs/handoffs/2026-12-08-rpg-playable-loop-handoff.md`.

## Goal (user intent, verbatim context `ctx-85f3a299ec15` follow-up)

1. GUIs are live editable and treat each panel as its own window: they must not
   overlap other GUIs.
2. Buying items must not crash the server; regression tests must prevent it.
3. The inventory command works and shows a visual inventory GUI.
4. Items can be dropped and picked up.
5. Finish the two blocked proofs from the predecessor handoff (shop F/X
   interaction and explosive/homing upgrades).

## Decisions (user-approved 2026-12-08)

- **Windows: snap + prevent.** Gameplay windows snap to screen edges and to
  each other and are kept from overlapping; editor mode keeps free drag with the
  existing red overlap warning. Keep the single UI-hit owner (no click-through).
- **Purchases: server-accepted transactions.** The server owns the purchase
  transaction and the resulting profile revision; the client only requests and
  renders the server revision. Replays are idempotent by request/event id.
- **Drops: session-only.** A dropped item is a server-owned world entity that
  persists for the world session and despawns after a configured time or on
  world reset. No restart persistence.
- **Crash: reproduce with a regression matrix** (valid, duplicate,
  unaffordable, unknown offer, replayed request, concurrent requests), then fix
  the first failing step.

## Current verified state (start of this activation)

- Generations 1120 (rewards/shop/full-auto) and 1123 (F/X agent proof enabler)
  published. The tree also contains later builds from other agents.
- Proven on generation 1120: zone reward resolves (`kill.reward.victim_zone`),
  single-contributor damage share sums exactly, replicated `rpg.reward.effect`,
  and full-auto revolver A/B (1 vs 12 accepted shots).
- Not proven: shop F/X interaction, explosive shotgun, homing rocket,
  two-contributor 50/50, per-zone reward delta.
- Known blockers:
  - RPG spawn selection can place the player outside the hub (observed y=38 vs
    hub y=-60), so the authored shop interaction is out of range.
  - Server rejects RPG profile uploads with `world_sharing_disabled`; the server
    never learns purchased upgrade items, so server-side upgrade behavior is
    inert.
  - Isolated clients died under host memory pressure (min free ~486 MB,
    pagefile ~30/32 GB) and during generation hot migration.

## Specs to update before code (spec-first)

- `docs/specs/data-saving/rpg-world-profile-sync.md`: server-owned accepted
  profile, join seeding policy, server shop transaction, idempotency, durable
  session-profile save, rejection reasons.
- `docs/specs/creators/npc-dialogue-and-shop.md`: purchase transaction owner,
  drop/pickup transaction and world entity, session lifetime, event ids.
- `docs/specs/gui/guiv2.md`: floating window model (window element, drag,
  resize, z-order, snap/prevent overlap), replacing the current single-panel
  assumption for gameplay panels.
- `docs/specs/gui/inventory.md`: update "single modal" to the window model; keep
  the existing `inventory.ui.*` event contract.

## Plan (ordered, autonomous)

### Phase 0 — record
- Write this handoff, update the three specs and their Decision logs, start
  coordination, queue build notes before compiler input edits.

### Phase 1 — stability and blocked proofs
- Fix RPG spawn selection to the authored hub spawnpoints (also fixes "spawn in
  the recognized social hub").
- Regression matrix for purchases (also captures the reported crash):
  - steps: buy valid / duplicate / unaffordable / unknown / replay requestId /
    two concurrent requests; assert server process alive after each; record
    `rpg.shop.purchase`, `rpg.profile.sync.*`, and any crash.
- Finish the shop F/X proof: `agent.input key f tap/up` -> `rpg.shop.open`;
  `key x tap/up` -> `rpg.shop.close`; `agent.move` proves input released.
- Finish explosive/homing proofs after server-side item ownership exists.

### Phase 2 — server-accepted shop transaction
- Add `PACKET_SHOP_REQUEST` / `PACKET_SHOP_RESULT` (or typed equivalents) with
  `requestId`, `offerId`, `applied`, `reason`, `revision`, `gold`, `itemId`,
  `eventId`.
- Server handler: validate session identity, load `config/rpg/shop.json`,
  validate revision/gold/ownership, mutate the server session profile once,
  bump revision, queue a durable `profiles-server` save, return the result, and
  broadcast the accepted revision to peers.
- Join seeding: the RPG world declares an explicit accepted-test-profile policy
  (`profile_sharing`) so the server has an initial revision; it is a world
  setting, not a global default, and is labeled test data.
- Client: `rpg_buy` and the panel send requests; no local mutation. Keep
  `rpg.shop.purchase` evidence from the server result.
- Idempotency: store the last result per `(player, requestId)`; duplicates
  return the stored result without charging again.

### Phase 3 — window model
- Add a window layer over `GuiLayout`/`GuiEditor`: `window` element with
  `x/y/w/h/layer`, min size, draggable/resizable, open state; per-screen
  `config/gui/rpg-windows.json`.
- Runtime title-bar drag, corner resize, click-to-front, snap/prevent overlap
  against other open windows and screen edges; persist throttled; hot reload.
- Replace the hardcoded shop panel rect in `engine-tick-ui-game-hud.cpp` with a
  layout lookup.
- Extend `GuiEditor` to target window layouts (drag/resize/snap already exist).

### Phase 4 — inventory GUI
- Implement `docs/specs/gui/inventory.md` on the window model: header
  (gold/XP/revision), search/filter, item list/grid with deterministic
  placeholders, detail panel, Equip/Drop/Close, empty/error states, stable sort,
  `inventory.ui.*` events, `inventory` command + bind, `X` close.

### Phase 5 — drop / pickup
- Implement the drop entity per `creators/npc-dialogue-and-shop.md`: server
  creates one physical-object entity at the release position, removes one from
  the profile in the same transaction, replicates item id/quantity, touches/F
  picks up through a server transaction and despawns, instance ids and event ids
  prevent duplication, session-only despawn.
- Events: `rpg.item.dropped`, `rpg.item.picked_up`, `.failed`,
  `rpg.inventory.changed`.

## Proof contract

Every behavior task stays open until a pinned run shows its good events with no
bad event, or a reasoned exemption is recorded. Required events:
- Shop: `rpg.shop.open` / `.close`, `rpg.shop.purchase.applied` server-side,
  `rpg.profile.sync.applied`.
- Windows: input ownership and no click-through (add a window event such as
  `gui.window.opened` / `.moved` / `.closed` if missing).
- Inventory: `inventory.ui.opened/closed/list/selection`, `inventory.equip.*`.
- Drops: `rpg.item.dropped`, `rpg.item.picked_up`, `rpg.item.duplicate_detected`
  must never fire.
- Crash regression: server alive after every matrix step.

## Build and proof rules in force

- Queue a build note before the first compiler-input edit for each independent
  change; one approved build at a time; delegate the build wait to a subagent.
- Regenerate the packet registry after packet edits; `--check` must pass.
- Stop any pinned isolated run before requesting a build; generation migration
  can kill the run (recorded risk).
- Run proofs only when no build is queued/publishing to avoid mid-run migration.
- Human visual acceptance of the windows and inventory remains separate; do not
  claim it without the user.

## Files of interest

- GUI: `src/gui/ui-system.*`, `ui-system-buttons.cpp`, `gui-layout.*`,
  `gui-editor.*`, `gui-editor-tools.cpp`, `gui-main.cpp`,
  `src/engine/engine-tick-ui-game-hud.cpp`, `src/engine/engine-tick-ui.cpp`,
  `config/gui/hud.json`, new `config/gui/rpg-windows.json`.
- Shop/profile: `src/rpg/rpg-shop.*`, `rpg-profile-store.*`,
  `src/terminal/rpg-profile-commands.cpp`,
  `src/network/server-packets.cpp`, `src/network/packets.h`,
  `src/network/schema/packet-gamemode.h`, new `server-rpg-shop.*`.
- Spawn: `src/network/server-gamemode.cpp` spawn anchor selection,
  `config/maps/grasslands.json` spawnpoints.
- Drops: physical-object owner (`src/network/physical-entity-replication.cpp`,
  `src/physics/*`), interaction runtime, profile store.
- Prior evidence: `logs/2026-12-08/20261208_155133`,
  `logs/2026-12-08/20261208_161020`, builds
  `build-request-04cddc4e2252`, `build-request-c354e7351b39`.

## Progress in this activation

- Hub spawn fixed: `serverPickSafeSpawn` now prefers map-authored `spawnpoint`
  entities in RPG mode. Run `20261209_011345` logged
  `spawn.server-selected source=authored-spawnpoint position=(0,-64,2.27)`.
- Shop F/X proven on generation 1127: `agent.input key f` produced
  `rpg.shop.open` + `interaction.activated` (target `shop_keeper`), and
  `agent.input key x` produced `rpg.shop.close` (`reason: key_x`); a following
  `agent.move` was accepted, so input was not captured.
- Server-accepted shop transaction implemented: `PACKET_SHOP_REQUEST` /
  `PACKET_SHOP_RESULT`, `handleShopRequest`, `purchaseSessionProfile` with an
  idempotency cache, client request/apply, join profile seed publish with retry.
  `PROTOCOL_VERSION` 55. Packet registry `--check` passes (86 packets).
- Build `build-request-3349efa789b4` published generation 1127 (contains the
  shop source). A follow-up build `build-request-9f0c0e96e163` (sharing enable
  order + seed retry) is **blocked on peer_active** (`rl-contact-plan`); the
  auto policy has recorded 3 asks and no response.
- Manual `rpg_profile_sharing 1` on run `20261209_011345` succeeded
  (`rpg.profile.sharing.changed`, `rpg.profile.sync.sent revision 171`), but the
  server did not handle `PACKET_SHOP_REQUEST` in that run (no
  `rpg.shop.purchase.applied`), so the running 1127 server predates the shop
  handler; a rebuilt generation is required to complete the purchase matrix.

## Immediate next steps

1. `build-request-29463c7bbd7a` (approved, building at handoff) carries the
   sharing enable at `serverCommunityStartMatch`, join seed retry, and the
   `isKnownPacketType` allowlist entry for `PACKET_SHOP_REQUEST`.
2. After it publishes: fresh pinned run, verify `rpg.profile.sharing.changed`
   source `community_mode_start` and `rpg.profile.sync.sent`, then the purchase
   matrix (valid / duplicate / unaffordable / unknown / replay request id),
   asserting the server is alive after every step.
3. Then prove explosive/homing ownership with the server session profile.
4. Inventory panel exists as a Shop/Inventory tab on the `rpgPanel` layout
   element (`openinventory` selects Inventory, read-only list). Next: equip/drop
   actions, then the floating-window manager (snap + prevent) and drop/pickup.

## Workflow-friction issues

`issue-8e6813073ea0` and `issue-4473b5c79eac` (duplicates from retried
issue-add calls): build approval stays `peer_active` with no lease/path conflict,
and `isKnownPacketType` silently drops packets the generated registry routes.
Consolidate the two issues and fix the gate to use the generated registry.


## Root cause found after 1127

`isKnownPacketType()` in `src/network/server-packets.cpp` is a hand-maintained
allowlist; `PACKET_SHOP_REQUEST (87)` was not in it, so the 1127 server dropped
the request before the dispatch branch even though the generated registry lists
87. The allowlist now includes 87. Tech-debt: replace the numeric-range
allowlist with the generated registry (`serverPath(type) != Unknown`).
The packet ledger must be regenerated after any edit that changes packet
references in `server-packets.cpp`; `--check` is green as of this handoff.




## Activation result (2026-12-09, agent rpg-windows-shop-drops)

Generations published: 1130 (server shop result delivery + generated packet
gate), 1131 (floating window model), 1132 (design-space window test surface),
1133 (inventory content), 1135 and 1136 (drop/pickup + replication fix).

Proven behavior (pinned isolated runs):
- Purchase matrix, gen 1130, run 20261209_065531: 8/8 assertions. Server
  `rpg.shop.purchase.applied`, client `rpg.shop.purchase` success and
  `applied_locally=true`, duplicate/unknown/unaffordable rejected, replay
  request id logged `rpg.shop.purchase.replayed` with unchanged gold, 17
  `rpg.profile.sync.applied`, no crash.
- Window model, gen 1132, run 20261209_074759: 11/11. Shop and inventory
  opened, moved through the clamp/snap/overlap path, closed with X; events
  `gui.window.opened/moved/closed`, `inventory.ui.closed`, `rpg.shop.close`;
  no `gui.window.overlap`, no crash.
- Inventory UI, gen 1133, run 20261209_075537: 8/8. Open/list, weapon filter,
  revolver selection, `inventory.equip.requested/dispatched`,
  `weapon.equip.command_accepted`, X close.
- Drop/pickup, gen 1136, run 20261209_082953: 7/7. `rpg.item.dropped`
  (revision 209), client `physical_entity.mirror_spawned`, `rpg.item.picked_up`
  (revision 210), profile sync applied, no duplicate/fail/crash.

Rules added/updated: `R-SHOP-TXN-01`, `R-PACKET-GATE-01`,
`R-PROFILE-SYNC-01`, `R-GUI-WINDOW-01`, `R-INVENTORY-UI-01` (inventory spec),
`R-ITEM-DROP-01`. Changelog:
`docs/changelog/2026-12-09/20261209_0832-rpg-windows-shop-inventory-drops.md`.

Residual:
- Human visual acceptance of window layout and inventory feel is not claimed.
- Free-text inventory search needs the HUD text focus owner.
- Backspace drop bind for the held tool is a follow-up (command and Drop
  button exist).
- RPG spawn churn still moves the player between authored spawns, so the shop
  interaction-open path is not reliably reachable in a scenario; the shop
  window itself is proven and `rpg.shop.open` was proven on generation 1127.
- Cold EXE `InputRouter::setPointerLock` link failure was filed as
  `issue-79cacd8c85d9` and later fixed by the cold publish.

## Continuation

Phases 2-3 (admin auth, upgrade proofs, text focus/search/Backspace) continue in
`docs/handoffs/2026-12-09-rpg-phases-2-3-handoff.md`. Phase 1 (endless RPG
world) is published in generation 1138 and proven in run 20261209_205738.
