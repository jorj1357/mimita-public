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

## Next action for the next agent

Start at Phase 1: spec updates are complete when this doc lands; fix the hub
spawn and build the purchase regression matrix, then implement the server shop
transaction and finish the blocked proofs.
