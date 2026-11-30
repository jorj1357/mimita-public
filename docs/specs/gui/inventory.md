# Inventory screen

Status: **DRAFT — for review. No implementation is authorized until this spec
is agreed.**
Owner: RPG GUI / HUD. Companions:
[NPC dialogue, shops, interact, and drop/pickup](../creators/npc-dialogue-and-shop.md)
(transaction and world-entity authority),
[RPG world profile sync](../data-saving/rpg-world-profile-sync.md)
(profile owner and revisions),
[binds](../binds/binds.md) (input),
[interact system](../interact-system/interact-system.md) (shared interact
action),
[GUI](../gui/guiv2.md) (shell, focus, scaling).

## Purpose

Give the player one clear inventory screen: what they own, in stable
alphabetical order, with equip, inspect, drop, and search, usable with keyboard,
mouse, gamepad, and touch, without ever becoming the source of truth for item
ownership.

This spec owns the **screen, its data binding, input, and feedback**. The
profile owner owns item quantities and revisions; the interaction/shop spec owns
purchase, drop, and pickup transactions.

## Scope / does not

Does:

- open/close and pause presentation as configured (not gameplay);
- list items from the profile snapshot, sorted, searchable, paginated/scrollable;
- show item name, icon/placeholder, quantity, category, and description;
- focus/select/equip/drop through owner commands;
- show loading, empty, stale, and error states;
- support keyboard/mouse, gamepad, and touch navigation with one action model;
- report bounded events for every state change.

Does not:

- own item quantities, prices, gold, or revisions (profile/shop owners);
- allow the client to add/remove items locally;
- define shop layout (shop spec), drop/pickup world entities (dialogue/shop
  spec), or trading;
- define the hotbar binding itself (binds spec);
- define account-cloud inventory.

## Spec as a magic wand

Desired behavior: the player presses one bind, sees a stable, readable list of
what they really own, equips or drops an item, and the profile revision and
screen agree; a stale or failed operation is shown plainly and never leaves a
phantom item. Engineering chooses the widget/layout mechanism. If the good
events fire, the bad events are absent outside the failure path, and a human
confirms readability and control feel, this spec is implemented.

## Evidence contract

Bounded events (edge), common envelope.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `inventory.ui.opened` | screen opens | `player_id`, `profile_revision`, `item_count`, `input_mode` | the screen is bound to one revision |
| `inventory.ui.closed` | screen closes | `player_id`, `reason`, `duration_ms` | clean state transition |
| `inventory.ui.list` | first render of a snapshot | `player_id`, `profile_revision`, `item_count`, `sort`, `query` | what the player saw |
| `inventory.ui.selection` | focus/selection change | `player_id`, `slot`, `item_id`, `source` (`key`/`mouse`/`gamepad`/`touch`) | one action model across devices |
| `inventory.equip.requested` / `.applied` | equip flow | `player_id`, `item_id`, `slot`, `profile_revision` | client request vs server-applied result are distinct |
| `inventory.drop.requested` / `.applied` | drop flow | `player_id`, `item_id`, `position`, `profile_revision`, `event_id` | drop is a transaction, not a local delete |
| `inventory.ui.refreshed` | new profile revision arrives | `player_id`, `from_revision`, `to_revision`, `item_count` | the screen follows authority |
| `inventory.ui.tooltip` | hover/focus detail shown (sampled) | `player_id`, `item_id`, `fields` | inspect works without another data source |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `inventory.ui.stale_revision` | snapshot older than applied | `player_id`, `screen_revision`, `authority_revision` | the screen must refresh, not act |
| `inventory.ui.unknown_item` | item id not in the item registry | `player_id`, `item_id`, `quantity` | show an explicit unknown cell, never a silent blank |
| `inventory.ui.action_rejected` | owner rejects equip/drop | `player_id`, `item_id`, `action`, `reason` | no optimistic mutation survives |
| `inventory.ui.duplicate_confirm` | repeated confirm/activation | `player_id`, `item_id`, `action` | double input did not duplicate a transaction |
| `inventory.ui.layout_overflow` | content exceeds the screen | `player_id`, `rows`, `columns`, `item_count` | scroll/paging must handle it |
| `inventory.ui.input_conflict` | two input sources claim one action | `player_id`, `action`, `sources` | one action model failed |

### Accuracy indicators

- Equip/drop results match the profile owner exactly: quantity delta and
  `profile_revision` agree; no local item count differs from authority.
- One transaction per input: repeated confirm within the same revision applies
  once (idempotent `event_id`).
- Sort is stable and alphabetical by display name; the listed order hash matches
  after refresh.
- Open and refresh p95 under the UI frame budget; no per-frame profile read.
- Gamepad-only and touch-only paths reach every action; keyboard coverage equal.
- Zero phantom items after reconnect: the screen shows only the loaded revision.

## Current state (facts)

- The RPG profile owner exists (`src/rpg/rpg-profile-store.*`) with
  `revision`, `gold`, `xp`, and `items` (string id → quantity), saved/loaded
  through the async profile store; terminal commands are `data_profile`,
  `data_save`, `data_load`.
- There is no inventory screen or `inventory_*`/`item_drop`/`item_pickup`
  command yet; `docs/specs/gui/inventory.md` was a 31-line intent note and this
  spec replaces it as the behavior contract.
- The shared interaction action exists (`src/interaction/`) and is the single
  press/hold route for world interactions.
- Item drop/pickup as a world entity is specified in
  `npc-dialogue-and-shop.md`; shops own purchase transactions.
- The network packet budget is tight (`SnapshotPacket` exceeds the 32768 B
  receive buffer today); the inventory screen must render from profile/app
  state, not add a per-frame snapshot payload.

## Terms

- **Profile snapshot**: an immutable `(revision, items, gold, xp)` view.
- **Slot**: a UI position; not an ownership record.
- **Action**: `select`, `equip`, `unequip`, `drop`, `search`, `close`.
- **Input mode**: keyboard/mouse, gamepad, touch.

## Design

### Open/close

One bind (default from binds) toggles the screen. Opening requests the current
profile snapshot and renders only that revision; the game does not pause the
server. Closing restores focus to gameplay. Opening while another modal is open
closes/replaces it through the GUI shell's single modal rule.

### Layout

- Header: title, gold, profile revision (small/optional), close affordance.
- Search field and category filter (All/Weapons/Tools/Consumables/Other).
- Grid or list of slots: icon or deterministic placeholder, display name,
  quantity, equipped marker, category color.
- Detail panel: name, description, stats, actions (`Equip`/`Unequip`, `Drop`,
  `Close`). Drop asks for confirmation when the item is unique or costly.
- Empty state: "No items yet" with the source of items (shop/monster reward).
- Error state: explicit message plus retry; never an empty list pretending
  success.

### Sorting, search, paging

Alphabetical by display name, stable tie-break by item id. Search is
case-insensitive substring over name and id. The list scrolls/pages; the focused
slot stays visible. Sorting/searching never mutates the profile.

### Input and focus

One action model shared by keyboard/mouse, gamepad, and touch: navigate, confirm,
back, search, detail. Mouse hover sets selection; click confirms. Gamepad focus
is visible and never trapped; the back action always closes. Touch targets meet
the minimum size; drag is not required for v1 (no drag-to-drop in v1; use the
Drop action). Text entry (search) is explicit and dismissible.

### Data flow and transactions

The client sends actions (`equip`, `drop`) to the owner; the owner validates
against the current revision, applies atomically, and returns the new revision.
The screen never decrements locally. On rejection, the screen refreshes to the
authoritative revision and shows the reason. Drop creates a world entity through
the dialogue/shop spec's authoritative drop path; pickup is not an inventory
screen action (world contact).

### Equip semantics

Equipping sets the active equipment for the profile's active slot set and may
change held tools; it is a profile mutation with an idempotent operation id.
Unequip is the inverse. The hotbar (binds) reflects the result; the inventory
does not own weapon runtime state.

## Ordering / authority / ownership

| Concern | Owner |
|---|---|
| items, quantities, gold, xp, revision | RPG profile store |
| purchase/price/stock | shop owner |
| drop entity, pickup, conservation | dialogue/shop + physical entity owners |
| active equipment / hotbar | profile + binds owners |
| screen, input, focus, tooltips | this spec |
| item registry (names/icons/stats) | item/config owner |

Order: request → revision check → owner transaction → new revision → screen
refresh. No client-authoritative mutation at any step.

## Failure modes

- Snapshot request fails: show error + retry; do not show stale items as current.
- Item id unknown to the registry: render an explicit unknown cell with quantity
  and an error detail; do not hide it.
- Action rejected (full/unique/invalid/insufficient): report reason, refresh.
- Repeated input: dedupe by operation id; one transaction.
- Revision advances while open: refresh; preserve selection by item id when it
  still exists, otherwise focus the nearest valid slot.
- Reconnect: discard the old snapshot, request the loaded revision; never merge.
- Overflow: page/scroll; report `layout_overflow` once per resize, not per frame.

## Performance budgets and evidence

- Render from the cached snapshot; no profile read per frame or per draw.
- Open to first interactive frame within the UI budget (proposed ≤ 100 ms for
  200 items); refresh ≤ 50 ms.
- No per-frame allocation growth while open; list virtualization for large
  inventories.
- No additional network snapshot payload; profile state uses its existing path.

## Acceptance

1. Open the screen on a profile with known items; the list is alphabetical, shows
   quantities, and the revision matches `data_profile`.
2. Equip an item; the held tool and hotbar change, and the profile revision
   advances exactly once.
3. Drop an item; it appears as a world entity, the quantity decreases by one,
   and touching it returns exactly one copy.
4. Buy an item in a shop while the screen is closed, then open: the item is
   present at the new revision.
5. Reject path: attempt to drop with the owner refusing (for example during a
   save failure); the screen shows the reason and no item disappears.
6. Gamepad-only and touch-only runs reach open, select, equip, drop, close.
7. Unknown item id renders an explicit cell and one `unknown_item` event.
8. Human visual acceptance of layout, readability, and control feel is recorded
   separately.

## History: attempts and related regressions

- The original `gui/inventory.md` note defined only `inventory_*` command names
  and alphabetical ordering. No screen or authority model existed.
- Profile persistence now exists; the screen must consume it, not a parallel
  item map.

## Open decisions

1. **Grid vs list** — resolved 2026-11-29: grid is the default; slot page size
   still to confirm (proposed 6×5 per page).
2. **Drag-to-drop** in v2 vs the v1 Drop action (proposed v1 action only).
3. **Equip slot model** (single held tool + quick slots) — confirm against binds.
4. **Item icons** — resolved 2026-11-29: deterministic placeholders are the
   first release; authored icons come later.
5. **Touch layout** at small resolutions.

## Review checklist

- [ ] Read npc-dialogue-and-shop, profile sync, binds, interact, GUI shell.
- [ ] Confirm every action routes through one owner command.
- [ ] Confirm stale/rejected/duplicate paths are visible and safe.
- [ ] Confirm gamepad/touch coverage for every action.
- [ ] Confirm no new per-frame network payload.
- [ ] Resolve the open decisions or mark them blocking.

## Migration phases

- **P0 — read-only screen**: profile snapshot → list, sort, search, tooltip,
  empty/error states. No mutations.
- **P1 — equip**: owner command, hotbar reflection, revision refresh.
- **P2 — drop**: authoritative drop entity and confirmation; conservation test.
- **P3 — input modes**: gamepad and touch parity; focus and minimum targets.
- **P4 — shop refresh + reconnect**: revision sync with shop and reconnect.

## Decision log

- 2026-11-29 — The inventory screen reads the RPG profile owner and performs no
  local mutation; equip/drop are profile transactions. Rationale: one source of
  truth and idempotent recovery after reconnect. Context `ctx-ca79fa5a6f79`.
- 2026-11-29 — v1 uses one action model for keyboard/mouse, gamepad, and touch,
  with a Drop action instead of drag-to-drop. Rationale: ship a usable screen
  before drag interactions.
