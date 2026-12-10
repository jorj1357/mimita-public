# RPG: hub spawn, server-accepted shop, inventory tab, and workflow-friction record

## Decision record

**Problem.** The RPG shop's authored interaction was unreachable because the
isolated client spawned away from the hub, purchases were client-only and the
server rejected the profile seed with `world_sharing_disabled`, so purchased
upgrades were invisible to the server. The user also asked for GUIs that behave
like movable windows, an inventory command with a visual panel, drop/pickup, a
purchase crash regression, and completion of the explosive/homing proofs.

**Options considered.** (1) Keep client-authoritative purchases and only enable
profile sharing (rejected by the user, who chose server transactions). (2) Add a
second shop UI (rejected: the existing HUD panel is the owner). (3) Hand-edit a
new packet allowlist entry only (rejected as a durable fix: the gate duplicates
the generated registry). (4) Build a separate window manager subsystem in one
pass (deferred: the GUI editor + layout already own element drag/snap, so the
panel rect is now a layout element).

**Chosen action.** RPG spawn uses authored `spawnpoint` entities. The server owns
shop purchases: `PACKET_SHOP_REQUEST`/`PACKET_SHOP_RESULT`, a server handler that
validates the authored offer and mutates the session profile once per request id,
and a client that only requests and applies the returned revision. The RPG world
accepts the local test profile as its session seed (explicit world policy). The
hand-maintained packet gate now accepts the shop request. The RPG panel is a
layout element (`rpgPanel`) with Shop and Inventory tabs, and `openinventory`
selects the inventory tab.

**Why.** One economy authority (server), one UI surface (existing HUD panel), one
packet registry plus the gate that must agree with it, and a panel rect the GUI
editor can move without code edits.

**Falsifiable check.** At the hub, F opens `rpg.shop.open`; X closes
`rpg.shop.close`; a purchase produces server `rpg.shop.purchase.applied` and a
client revision; duplicate/unaffordable/unknown requests are rejected without
changing state; the server survives every step; `openinventory` lists the owned
items from the profile revision.

## Changes

- `src/network/server-players.cpp`: RPG spawn prefers map-authored
  `spawnpoint` entities.
- `src/network/server-gamemode.cpp`: `enableRpgProfileSharingForCurrentWorld`
  at mode/community start.
- `src/network/server-rpg-shop.cpp` (new): `handleShopRequest` using the
  authored catalog and the server session profile.
- `src/network/multiplayer-shop.cpp` (new): client request + result apply.
- `src/network/packets.h`, `schema/packet-gamemode.h`,
  `schema/packet-header.h`: shop packets 87/88, protocol 55.
- `src/rpg/rpg-profile-store.*`: `purchaseSessionProfile` with a bounded
  idempotency cache, `applyServerPurchase`, `sessionProfileOwnsItem`.
- `src/network/multiplayer-tick.cpp`, `multiplayer-context.h`,
  `multiplayer-packets.cpp`, `server-packets.cpp`, `server.h`: dispatch, join
  seed publish with retry, shop packet gate.
- `src/terminal/rpg-profile-commands.*`, `weapon-commands.cpp`,
  `engine-tick-ui-game-hud.cpp`, `entities/player.h`,
  `interaction/world-interaction-runtime.cpp`, `config/gui/hud.json`: server
  request path, Shop/Inventory tabs, `rpgPanel` layout element, `X` close,
  `openinventory` selects inventory.
- Specs: decision logs in `data-saving/rpg-world-profile-sync.md`,
  `creators/npc-dialogue-and-shop.md`, `gui/guiv2.md`, `gui/inventory.md`.

## Evidence

- Build `build-request-3349efa789b4` -> generation 1127 (shop source).
- Run `20261209_011345`: `spawn.server-selected source=authored-spawnpoint`
  position `(0,-64,2.27)`; `rpg.shop.open` (target `shop_keeper`);
  `rpg.shop.close` (`reason: key_x`); `agent.move` accepted after close.
- `rpg_profile_sharing 1` on the same run produced
  `rpg.profile.sharing.changed` and `rpg.profile.sync.sent revision 171`.
- `packet_registry_codegen.py --check`: ok, 86 packets, protocol 55.

## Not proven / deferred

- The purchase matrix (valid/duplicate/unaffordable/unknown/replay) was not run
  because the server process in the 1127 run dropped `PACKET_SHOP_REQUEST` at
  `isKnownPacketType` before dispatch; the allowlist fix is in
  `build-request-29463c7bbd7a`, which was still building at handoff.
- Explosive-shotgun and homing-rocket ownership proofs remain blocked on that
  purchase path (server session profile must own the item).
- Drops/pickup and the full floating-window manager (multi-window snap/prevent)
  are not implemented; the panel now reads a layout rect and has tabs.
- Human visual acceptance of the panel is still separate.

## Workflow friction recorded

- `issue-8e6813073ea0` and `issue-4473b5c79eac` were both created from the same
  issue-add attempts (the first attempts failed on required fields after
  partially writing a doc); consolidate as duplicates. Content: build approval
  stays `peer_active` with three asks and `--no-response` despite no lease, no
  path conflict, and no active build; and `isKnownPacketType` silently drops new
  packet types that the generated registry routes.
- `build-request-29463c7bbd7a` remained `proposed` behind peer
  `rl-contact-plan` (`working=true`, phase review, no leases) until the peer
  idled; the documented no-response rule did not approve it.

## Risks

- Protocol 55 rejects mixed builds; both endpoints must run the same generation.
- The guild shop request is trusted only by session identity; it does not verify
  a per-request revision yet (idempotency is per request id).
- The inventory panel is read-only; equip/drop actions are not wired.
