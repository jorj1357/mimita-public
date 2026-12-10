// 2026-12-09 08:32 UTC
/* purpose
* record the RPG shop-delivery, floating-window, inventory and drop/pickup work
* preserve build, run, event and decision evidence for review
* connect behavior to rule ids and specs
* this file DOES NOT claim human visual acceptance
* this file DOES NOT rewrite historical changelogs
*/

# RPG windows, server-accepted shop delivery, inventory, and drop/pickup

# Task

- Task ID: issue-f671d8d149fd (tasks rpg-shop-transaction, rpg-window-model,
  rpg-inventory-ui, rpg-item-drop)
- Session ID: session-d30819eb1b74 (agent rpg-windows-shop-drops)
- Owner: rpg-windows-shop-drops
- Focus: RPG GUI windows, server-accepted shop, inventory, drop/pickup
- Summary: Delivered the shop result to the buyer and broadcast the accepted
  revision, replaced the hand-maintained packet allowlist with the generated
  registry gate, added an idempotent replay path and a purchase-matrix
  scenario; added the floating-window manager with snap/overlap prevention,
  separate shop/inventory windows and pointer ownership; added inventory
  filters, selection, detail and equip dispatch; added session-only drop and
  touch pickup on the existing physical-entity owner. All four behaviors were
  proven on pinned generations with isolated runs.
- Status: completed for the four behavior slices; human visual acceptance and
  two bounded follow-ups remain (free-text search, Backspace drop bind).
- Date, time, timezone: 2026-12-09T08:32:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: uncommitted working tree on codex/creative-studio (no commit
  requested by the user)

# Pre-existing changes

- The checkout already carried other agents' uncommitted changes
  (config/gui/community-menu.json, gui-main.*, online-menu.*, server-presets.*,
  payload-runtime.*, player-animation.*, docs and changelogs). They were
  preserved and compiled in shared batches; this changelog owns only the files
  listed below.

# Requested behavior

- GUIs are live-editable and each panel is its own window; gameplay windows
  snap and never overlap, and no click passes through.
- Buying items must not crash the server; a regression matrix must prevent it.
- The inventory command works and shows a usable visual inventory.
- Items can be dropped and picked up.
- Finish the blocked shop F/X and upgrade proofs.
- User context `ctx-e762f4bc77fc` / handoff
  `docs/handoffs/2026-12-08-rpg-windows-shop-drops-handoff.md`.

# Decision record

## Change: deliver the server shop result and broadcast the accepted revision
- Problem and observed evidence: run 20261209_054929 on generation 1128 showed
  the server applying mace (revision 174, gold 49600) while the client logged
  only `rpg.shop.request.sent`. `handleShopRequest` never set
  `result.header.playerId`, and the client rejects results addressed to another
  player. No post-purchase `rpg.profile.sync.sent` existed either.
- Options considered:
  1. Re-broadcast the profile and rely on sync instead of the result packet -
     rejected: the buyer's result and reason would still be invisible.
  2. Address the result to the buyer and broadcast the accepted revision through
     the existing sync owner - chosen: smallest fix, one transaction owner.
- Why this option: the server already owned the purchase; delivery was missing,
  not authority. It keeps one purchase owner and one profile-sync owner.
- Falsifiable check: `rpg_shop_purchase_matrix_v1` on generation 1130 passed
  all 8 assertions; the client logs `rpg.shop.purchase success=true
  applied_locally=true`, the server logs `rpg.shop.purchase.applied`, and a
  replayed request id logs `rpg.shop.purchase.replayed` with unchanged gold.
- Rollback: revert server-rpg-shop.cpp result addressing/broadcast and the
  replay event; the prior client behavior had no apply path.

## Change: one generated packet-routing gate
- Problem and observed evidence: `isKnownPacketType` was a handwritten list;
  `PACKET_SHOP_REQUEST` (87) was routed by the generated registry but omitted,
  so every shop request was dropped before dispatch.
- Options considered:
  1. Add 87 to the list - rejected: repeats the defect for the next packet.
  2. Gate on the generated registry's real server dispatch branches - chosen.
- Why this option: one generated owner for packet routing; the registry is built
  from packets.h plus actual dispatch branches.
- Falsifiable check: `serverInbound(87)` is true; `packet_registry_codegen.py
  --check` reports `ok packets=86`; the purchase matrix reaches the handler.
- Rollback: restore the handwritten list; the registry remains for diagnostics.

## Change: floating gameplay windows on the layout owner
- Problem and observed evidence: the shop was one hardcoded/tabbed rect drawn
  with design-space rectangles and design-converted buttons, so the panel and
  its controls did not agree at 1024x768. Two panels could not be moved and did
  not snap or prevent overlap.
- Options considered:
  1. Keep the tabbed panel and add drag to it - rejected: still one window and
     still no overlap ownership.
  2. A window manager over GuiLayout/GuiEditor with window elements and
     config/gui/rpg-windows.json - chosen.
- Why this option: the user asked for each panel to be its own live-editable
  window; the existing layout/editor path already persists positions.
- Falsifiable check: `rpg_window_model_v1` on generation 1132 passed all 11
  assertions: both windows opened, moved, closed with X, `rpg.shop.close` and
  `inventory.ui.closed` fired, no `gui.window.overlap`, no crash.
- Rollback: remove gui-window.* and the window fields; the old panel remains in
  history.

## Change: inventory content on the window model
- Problem and observed evidence: the inventory tab only listed items; no
  selection, detail, filter or equip, and no inventory.ui evidence beyond open.
- Options considered:
  1. Implement free-text search now - rejected: it needs the HUD text focus
     owner and a gameplay keyboard-capture path; shipping it half-wired risks
     stuck input.
  2. Ship category filters, selection, detail and equip dispatch; defer search
     with a recorded follow-up - chosen.
- Why this option: delivers the usable screen with one owner for weapon state
  (`equipweapon`), no second keyboard capture path.
- Falsifiable check: `rpg_inventory_ui_v1` on generation 1133 passed all 8
  assertions: opened/list, weapon filter, revolver selection,
  `inventory.equip.requested/dispatched`, `weapon.equip.command_accepted`, X
  close, no crash.
- Rollback: revert the HUD inventory branch and the `inventory` alias.

## Change: session-only drop and touch pickup
- Problem and observed evidence: no drop/pickup existed; the spec requires one
  copy to exist in exactly one place and a server-checked pickup.
- Options considered:
  1. Add a new drop/pickup packet pair - rejected: duplicate networking owner
     and registry churn.
  2. Reuse `PACKET_SERVER_COMMAND` for `item_drop` and the existing physical
     entity spawn/replication, with server auto-pickup on touch - chosen.
- Why this option: smallest correct transaction on existing owners; one copy,
  one profile revision authority, no client-local items.
- Falsifiable check: `rpg_item_drop_pickup_v1` on generation 1136 passed all 7
  assertions: server `rpg.item.dropped` (revision 209), client
  `physical_entity.mirror_spawned` at the same position, server
  `rpg.item.picked_up` (revision 210), 6 profile sync applies, no duplicate,
  no fail, no crash.
- Rollback: revert server-rpg-drops.cpp, the `item_drop` handler/command and
  the profile remove/add methods.

# Evidence

- Builds: generation 1130 (shop delivery/gate), 1131 (window model), 1132
  (design-space window test surface), 1133 (inventory content), 1135 and 1136
  (drop/pickup and replication fix). Artifacts:
  `build/game/generation-1130..1136/game-g1xxx.dll`.
- Runs: 20261209_065531 (purchase matrix), 20261209_074759 (window model),
  20261209_075537 (inventory UI), 20261209_082953 (drop/pickup), all pinned to
  the generation named above.
- Failed attempts and postmortems: 3c161b/58fae968 (stale codegen ledger after a
  later edit), 957c24 (ambiguous enqueueRpgProfileForPlayer), 229802 (ambiguous
  nowMs shadow), 082215 (drop entity not replicated, recapture delay missed).
- Specs updated: R-SHOP-TXN-01 (rpg.md), R-PACKET-GATE-01 (networking.md),
  R-PROFILE-SYNC-01 (rpg-world-profile-sync.md), R-GUI-WINDOW-01 (guiv2.md),
  R-ITEM-DROP-01 (npc-dialogue-and-shop.md), inventory status/decision log.
- Coordination: issue-4473b5c79eac closed as a duplicate of
  issue-8e6813073ea0; issue-79cacd8c85d9 filed for the cold EXE
  `InputRouter::setPointerLock` link failure, later fixed by the cold publish.

# Validation

- `python devscripts/packet_registry_codegen.py --check`: `ok packets=86`.
- `python devscripts/quality/test_packet_registry_codegen.py`: 4 tests pass.
- Scenario runs above: 8/8, 11/11, 8/8 and 7/7 assertions passed.
- `python devscripts/changelog.py --validate <this file>`: required.
- Not performed: human visual acceptance of window layout and inventory feel;
  the user must inspect a live client.

# Residual and next steps

- Human visual acceptance of the windows and inventory (separate claim).
- Free-text inventory search requires the HUD text focus owner.
- Backspace drop bind for the held tool (the command and inventory Drop button
  exist; the bind is a follow-up).
- The RPG spawn churn still moves the player between authored spawns; the shop
  interaction-open proof is blocked by reachability, though the shop window
  itself is proven through the same manager and `rpg.shop.open` was proven on
  generation 1127.
