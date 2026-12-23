// 2026-11-29
/* purpose
* define authored NPC dialogue driven by a fixed emotion list, optional ambient
* random-JSON lines, and the shop/interact/inventory/drop/pickup loop that RPG
* players use to buy, carry, drop, and pick up items
* keep one server-authoritative profile owner for gold, XP, and items and reuse
* the shared interaction, chat-bubble, GUI, physical-object, and profile owners
* this file DOES NOT define distribution, trading between players, real-world
  currency, monetization, an LLM, or arbitrary downloaded scripts
* this file DOES NOT own NPC movement or pathing
*/

# NPC dialogue, shops, interact, and item drop/pickup

**Status:** Desired behavior contract.

## Audience and authority

This specification is for RPG profile/economy, NPC/actor-preset, interaction,
GUI, chat, physical-object, networking, and audio owners. It supplements
[RPG](../gamemodes/rpg.md),
[world profiles](../data-saving/rpg-world-profile-sync.md),
[inventory](../gui/inventory.md),
[in-game chat](../ingame-chat/ingame-chat.md),
[world projects](../world-projects/world-projects.md),
[weapons](../weapons/weapons.md), and the shared interaction owner in
`src/interaction/`.

The RPG profile owner is the single source of truth for gold, XP, and inventory.
The actor preset owns dialogue pools and emotion selection. The shop definition
is world/project data. The interaction owner selects and activates targets. The
chat-bubble owner displays lines. The physical-object owner represents dropped
items. This spec does not create a second economy, inventory, chat, or
interaction system.

## Evidence contract

Bounded events only (edge/1 Hz), common envelope. The structured event names
below are the contract; the "Events and commands" section lists the commands.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `npc.dialogue.line` | an authored line is shown | `actor`, `emotion`, `line_id`, `channel` (`local`/`chat`), `rate_state` | emotion/line data resolved |
| `npc.dialogue.emotion` | emotion changes | `actor`, `previous`, `next`, `reason`, `tick` | emotion is a bounded state |
| `rpg.shop.open` / `.close` | shop UI/physical shop opens/closes | `shop_id`, `actor_id`, `player_id`, `mode` | one shop transaction surface |
| `rpg.shop.purchase.applied` | purchase commits | `shop_id`, `item_id`, `quantity`, `price`, `currency`, `gold_before`, `gold_after`, `profile_revision`, `event_id` | exact debit + item grant |
| `rpg.item.dropped` | drop commits | `instance_id`, `definition_id`, `actor_id`, `position`, `profile_revision`, `event_id` | inventory leaves with a world entity |
| `rpg.item.picked_up` | pickup commits | `instance_id`, `player_id`, `position`, `profile_revision`, `event_id` | world entity returns exactly once |
| `rpg.inventory.changed` | profile items changed | `player_id`, `revision`, `item_count`, `reason` | one inventory authority |
| `rpg.shop.stock.resolved` | stock/prices resolved | `shop_id`, `entries`, `revision` | authored stock, not hardcoded |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `rpg.shop.purchase.rejected` | insufficient/unknown/full | `shop_id`, `item_id`, `reason`, `profile_revision` | no balance or item change |
| `rpg.shop.price.missing` | entry has no valid price | `shop_id`, `item_id` | authored data incomplete |
| `rpg.item.duplicate_detected` | conservation would break | `instance_id`, `definition_id`, `player_id`, `copies` | **must never fire** |
| `rpg.item.drop.failed` | drop transaction fails | `item_id`, `reason`, `profile_revision` | inventory must remain unchanged |
| `rpg.item.pickup.failed` | pickup transaction fails | `instance_id`, `reason` | world entity must remain |
| `npc.dialogue.line_missing` | emotion has no line | `actor`, `emotion`, `channel` | fallback is explicit |
| `npc.chat.rate_limited` | line suppressed by budget | `actor`, `channel`, `lines_in_window` | rate limit held |
| `npc.dialogue.authority.attempt` | client tried to author line/emotion | `actor`, `field` | **must never succeed** |

### Accuracy indicators

- Gold delta equals the price exactly; a replayed `event_id` changes nothing.
- Buy/sell/drop/pickup keep item conservation: total copies (inventory + world)
  are unchanged; a reconnect shows no duplicate and no loss.
- Each shop entry resolves one price and one stock source; a purchase decrements
  stock at most once.
- Dialogue lines per actor per minute stay under the configured budget.
- Profile writes are one aggregate transaction; no per-tick writes.
- Dropped-entity replication is bounded (1 Hz aggregate), not per frame.

## Model

### Dialogue

An **Emotion** is one of the fixed ids `calm`, `friendly`, `angry`, `scared`.
Each actor preset MAY define a **dialogue block**:

- a default emotion and rules that change it (for example damage taken, low
  health, shop greeting, quest state);
- a line pool per emotion (greeting, idle, shop-open, purchase-success,
  purchase-rejected, farewell);
- an optional ambient pool and an ambient interval range in fixed ticks;
- an optional reference to a random-JSON line file for unscripted chatter.

An **NPC line** is a short authored string with optional placeholders for the
player name, item name, price, or gold. Lines are rate-limited per actor and per
session. Ambient chatter requires no LLM; it selects from authored data.

### Shop and items

A **ShopDefinition** is world/project data: stable id, owning actor/role or
interaction target, greeting lines, a currency id (default `gold`), and a
catalog of entries. An entry names an item-definition id, price, optional stock
or restock rule, and optional level gate. It never embeds a private copy of the
item's stats; stats come from the item definition.

An **ItemDefinition** is a stable id with display name, icon or model, slot,
stats, weapon/action reference, effects reference, rarity, and description. An
**ItemInstance** carries a stable instance id, the definition id, quantity, and
instance attributes. Inventory operations are profile-owner transactions.

Shops render in one of two authored modes:

1. **2D GUI**: interact opens a panel with the catalog, item name, stats,
   damage/type/effects, price, gold, and a preview (2D image or a non-damaging
   3D rig viewport playing the item's idle/attack animation).
2. **Physical walk-up**: interact teleports or walks the player into a shop area
   where each item has a purchasable stand; interacting at the stand confirms
   the purchase.

Both modes call the same purchase transaction.

### Drop and pickup

A dropped item is a real world entity owned by the physical-object system, not a
detached GUI icon. Dropping the held tool removes it from the profile inventory
and creates one authoritative drop entity at the actor's release position.
Touching the entity (or interacting with it) picks it up as a profile
transaction and removes the world entity. Item count is conserved across drop,
pickup, disconnect, and reconnect.

## Invariants

- Gold, XP, inventory, purchases, and drops MUST be mutated only by the RPG
  profile owner. UI, NPC, shop, and interaction code MUST NOT write balances or
  inventory directly.
- A purchase MUST be one atomic transaction: debit currency and grant the item
  succeed or fail together. A failure MUST NOT debit gold or grant a partial
  item.
- A purchase or reward event MUST carry a unique event id; replaying the same id
  MUST apply once.
- The server MUST own the accepted profile revision in a shared session. A
  client MAY predict the UI but MUST reconcile to the server revision.
- The local test profile MAY be edited freely, but it MUST be labeled unverified
  test data and MUST NOT be accepted as a shared-session fact.
- A dialogue line MUST be rate-limited per actor and per session; ambient
  chatter MUST NOT flood chat or the journal.
- Emotion selection MUST be deterministic from authored rules and the current
  actor/session state; it MUST NOT depend on an LLM or network service.
- Interaction MUST use the one shared interaction owner and the bindable
  interact action. The prompt MUST display the currently bound key, not a
  hardcoded `F`.
- A dropped item MUST exist in exactly one place: the profile inventory or the
  world entity set, never both and never neither after a completed transaction.
- Position replication for a dropped item MUST be authoritative and bounded
  (about 1 Hz is acceptable); the item MUST NOT be duplicated by client claims.
- Pickup eligibility MUST be server-checked (range, alive, permission). A
  client cannot pick up an item it cannot reach.
- Adding a new emotion, shop field, or item field MUST preserve existing values
  and the previous profile revision MUST remain readable.
- Shop and dialogue data MUST be validated as a whole; an invalid shop MUST NOT
  half-load or grant items.
- Diagnostics MUST NOT log passwords, tokens, or private inventory attributes
  beyond safe counts.

**`R-ITEM-DROP-01` — one-copy session drop and touch pickup** (profile owner +
physical entity owner)
- Dropping removes exactly one copy from the server session profile and creates
  exactly one physical world entity at the release position in the same
  transaction. A failed spawn rolls the profile change back.
- The world entity is replicated through the existing physical-entity owner; no
  second item-entity network owner is created. A recapture delay prevents an
  instant same-frame re-pickup.
- Pickup is server range-checked (1.6 m), requires an active living player, adds
  exactly one copy, removes the entity, and broadcasts the accepted revision.
  Drops despawn after 60 s or on world reset.
- Gameplay Backspace edge drops the held weapon when no gameplay window,
  terminal, or chat owns input. The edge logs `rpg.backspace.drop.requested`
  with the held item id, then the normal `item_drop` transaction decides.
- Good: `rpg.item.dropped` with `instance_id`, `network_id`, `item_id`, player,
  position, revision; client `physical_entity.mirror_spawned`; `rpg.item.picked_up`
  with the same instance; `rpg.profile.sync.applied` for the new revision;
  `rpg.backspace.drop.requested` before a Backspace drop.
- Bad: `rpg.item.duplicate_detected`; a drop or pickup that leaves the copy in
  both places or in neither; a pickup accepted from outside range; a drop that
  survives a world reset.
- Evidence: `issue-f671d8d149fd`, scenario `rpg_item_drop_pickup_v1`.

## Behavior

### Interact to talk or open a shop

Walking near an NPC or shop target registers one interaction target. The prompt
shows the bound interact key and a short label from the target. Pressing the
action opens dialogue; if the NPC owns a shop, dialogue shows its greeting and
the shop surface opens according to the shop's authored mode. Closing the shop
returns to normal input and emits a farewell line when authored.

The same interaction path is used for pickups, seats, doors, and future
machines; RPG code registers an action id rather than adding an input path.

### Purchase

The shop UI shows price, the player's current currency, and the item's stats and
effects. A purchase request names the shop entry, item definition, quantity, and
the current profile revision. The server validates: entry exists, currency is
sufficient, any level/stock gate passes, and the item definition is valid. On
success it debits, grants, increments the profile revision, persists off the
simulation thread, and broadcasts the profile change to session members. On
failure it returns a specific reason (insufficient funds, out of stock, level
too low, invalid item) and changes nothing. In a physical shop, insufficient
funds also pushes the player away from the stand.

A player who is offline when another player buys does not need the retail
transaction; on reconnect the profile sync path delivers the player's own
current revision. Live player-to-player trading is out of scope here.

### Drop

While holding a tool, the drop action removes that tool instance from the
profile inventory and creates one world entity with its own instance id at the
release position. The drop is one authoritative event. If the profile write
fails, the world entity MUST NOT be created.

The dropped entity has a stable identity, the item instance id, an authored
pickup radius, and optional despawn rules. Its position is replicated
authoritatively and MAY be interpolated by clients. It is subject to the
physical-object and collision owners.

### Pickup

Touching the dropped entity (or interacting with it, whichever the map authors)
requests a pickup. The server checks range and eligibility, then performs one
profile transaction that adds the instance and removes the world entity. If the
inventory cannot accept it (full/restricted), the server rejects and leaves the
entity in the world with a visible reason.

### Reconnect and conservation

On reconnect the server loads the last completed profile revision before
accepting new transactions. A dropped entity that still exists in the world is
not in the profile; a picked-up entity is in the profile and gone from the
world. The server MUST reconcile this boundary so a crash between the two steps
does not duplicate or delete an item.

## Events and commands

Terminal and GUI actions share the owner services.

- `inventoryshow 1|0` — open or close the inventory UI (see inventory spec).
- `inventory_list`, `inventory_equip <n>`, `inventory_search <query>` — list,
  equip, and search inventory through the profile owner.
- `data_save`, `data_load`, `data_status` — profile persistence.
- `rpg_give <item_id> [qty]` / `rpg_gold <delta>` — admin-gated manual edits.
- `item_drop [slot]`, `item_pickup` — drop and pickup requests.
- `npc_emotion <actor_id> <emotion>` — set an actor's current emotion for
  authored/testing use.
- `shop_open <shop_id>` — open a shop through the shared interaction action.

Structured events:

- `npc.dialogue.emotion` — actor id, previous/next emotion, reason, tick.
- `npc.dialogue.line` — actor id, emotion, line id, channel (`local`/`chat`),
  rate-limit state.
- `rpg.shop.open` / `.close` — shop id, actor id, player id, mode.
- `rpg.shop.purchase.applied` — shop id, item id, quantity, price, currency,
  gold before/after, profile revision, event id.
- `rpg.shop.purchase.rejected` — shop id, item id, reason, profile revision.
- `rpg.item.dropped` — instance id, definition id, actor id, position,
  profile revision, event id.
- `rpg.item.picked_up` — instance id, player id, position, profile revision,
  event id.
- `rpg.inventory.changed` — player id, revision, safe item count, reason.
- `rpg.profile.apply` / `rpg.profile.sync.*` — owned by the profile sync spec.

## Performance and resource rules

- Purchase, drop, and pickup are aggregate profile transactions, never per-tick
  writes. Profile I/O runs off the fixed 60 Hz tick.
- Dialogue and shop data are parsed and validated at load, not per interaction.
- Ambient chatter is timer-driven on fixed ticks with a per-actor budget; it MUST
  NOT wake every actor every tick.
- Dropped-entity replication is bounded and rate-limited; it MUST NOT stream a
  full inventory per frame.
- Interaction selection reuses the existing range/priority query; RPG targets
  MUST NOT add a second per-frame scene scan.

## Migration

1. Extend actor presets with the dialogue block and fixed emotion list.
2. Wire the shared interaction action to open dialogue and shops.
3. Add the 2D shop GUI and purchase transaction on the profile owner.
4. Add physical walk-up shops.
5. Add drop/pickup world entities and conservation.
6. Add ambient chatter and the optional random-JSON pool.

## Acceptance

- Two actor presets with different emotion rules produce different greeting
  lines for the same interaction; ambient chatter stays within its rate limit.
- Interact near a shop opens it, shows the bound key, price, gold, item stats,
  and a preview; the GUI mode and physical mode both use the same purchase.
- Buying with enough gold debits exactly the price, adds the item, persists, and
  replicates to a second client; a replayed event applies once.
- Buying without enough gold is rejected with a reason and changes no balance;
  the physical shop pushes the player away.
- Drop a tool: it leaves the inventory and appears as a world entity at the
  release position; touching it returns it; reconnect shows no duplication or
  loss.
- A profile save failure during a drop or pickup leaves exactly one copy of the
  item and reports the failure.
- Human visual acceptance of the shop layout and the 3D item preview is
  reported separately from the runtime events.

## Continuation 2026-12-23 — reward profile publish and fresh-profile RPG loop

- **R-REWARD-PUBLISH-01:** Applying a server-confirmed `RpgRewardPacket`
  reward to the local world profile publishes the updated local profile
  snapshot (`rpg.profile.sync.sent trigger=committed_change`, revision/gold/xp
  included in `rpg.reward.applied` as `profile_published:true`). The session
  host therefore accepts the same earned revision for server-validated shop
  purchases and broadcasts it to peers with `local_profile=false`, without
  mutating their local profiles.
- Good evidence: on a fresh starter profile (100 gold, no `data_profile` gold
  edit), `kill.reward` -> `rpg.reward.applied gold=25` ->
  `rpg.shop.purchase.applied` for Mace cost 400 after 12 kills, buyer gold 25
  and item Mace, peer `rpg.profile.sync.applied player_id=1
  local_profile=false local_applied=false` while the peer's own local profile
  remains its own revision, and `data_save`/reopen preserves gold and items.
- Bad evidence: `rpg.shop.purchase.rejected reason=insufficient gold` after
  locally applied reward gold (server session snapshot stale), peer gold
  mutated by the buyer's purchase, or a duplicate/retried reward applied twice.

## Creator GUI objects and two-client RPG loop (2026-12-23)

The creator may author persistent project GUI objects (`ScreenGui`, `Frame`,
`Label`, `Button` map attachments) that render over playtest and the live map
without a script. The playable RPG loop remains one server-owned chain:
interaction opens the shop window, the shop button or `rpg_buy` sends a
server-validated purchase request, insufficient funds/unknown/duplicate offers
are rejected with no balance change, accepted purchases debit gold, grant the
profile item, update the client HUD/inventory, persist through `data_save`/load
or process restart, and broadcast the accepted revision to peers without
mutating the peer's local profile. Good evidence: `rpg.shop.open`,
`rpg.shop.purchase.request.sent`, server `rpg.shop.purchase.applied` /
`rpg.shop.purchase.rejected` / `rpg.shop.purchase.replayed`, buyer
`rpg.shop.purchase success=true applied_locally=true`, peer
`rpg.profile.sync.applied local_profile=false`, `rpg.profile.save.complete`,
`rpg.profile.load.complete applied=true`, and a second client showing its own
unchanged local inventory. Context `issue-848a5ba01470`.

## Non-goals

This spec does not define player-to-player trading, real-world-value currency,
paid loot boxes, cross-world item transfer, or an LLM dialogue generator. It
does not own NPC movement, combat damage, or quest scripting. It does not
execute or own arbitrary scripts. World scripts may request approved,
allowlisted dialogue/profile operations under
`docs/specs/mods/luau-scripting.md`; that spec owns sandbox validation, and
unapproved shared/downloaded scripts remain disabled.

## Decision log

- 2026-11-29 — Profile/world authority stays with the RPG profile owner; this
  spec's transactions are one idempotent operation per confirmed action. The
  inventory screen (`gui/inventory.md`) renders the profile revision and never
  mutates locally. Rationale: one source of truth, safe reconnect.
  Context `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
- 2026-11-29 — Drop/pickup is a real world entity reusing the physical object
  system with bounded (approximately 1 Hz) authoritative replication, and drops
  are committed through the same profile transaction path. Rationale: no
  duplication/loss and no new per-frame snapshot payload.
- 2026-12-08 — RPG shop offers include authored weapon prices/unlocks and
  composable upgrades; confirmed monster rewards split by direct server-owned
  damage contribution and are shown to all clients. Shop GUI styling is
  editable and closing/canceling it always restores normal input and console
  access. Context `ctx-1e88c5f7b76c`, issue `issue-f671d8d149fd`.
- 2026-12-08 — The purchase is a server-accepted transaction, not a client
  mutation: the server validates and applies it, assigns the event id, bumps the
  accepted revision, and broadcasts it. Shop/inventory panels are floating,
  live-editable windows with snap-and-prevent overlap; a drop is a session-only
  world entity with a configured despawn, and pickup is the same idempotent
  profile transaction. Rationale: one economy authority, no upload-rejection
  blind spot, no duplicate or lost items. Context `ctx-85f3a299ec15`, issue
  `issue-f671d8d149fd`.
- 2026-12-09 — Drop/pickup mechanism chosen for the RPG slice: the client sends
  `item_drop <item_id>` through the existing `PACKET_SERVER_COMMAND` owner; the
  server removes one profile copy, spawns one physical entity through
  `PhysicalEntitySystem`, replicates it with the existing spawn/despawn events,
  and auto-picks-up when an active living player is within 1.6 m after a 1.5 s
  recapture delay. Rejected: a new drop/pickup packet pair (duplicate owner and
  registry churn) and client-local drops (two item authorities). Rationale:
  smallest correct transaction on existing owners and one copy at all times.
  Falsifiable check: `rpg_item_drop_pickup_v1` shows drop, client mirror spawn,
  pickup, and profile sync with no duplicate event. Context `ctx-e762f4bc77fc`,
  `issue-f671d8d149fd`.

