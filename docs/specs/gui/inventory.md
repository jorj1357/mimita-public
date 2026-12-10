# Inventory screen

Status: **Approved for the RPG window slice (2026-12-09)**. Phases P0-P2
(read-only list, equip, drop) are authorized on the floating-window model;
gamepad/touch parity (P3) and shop/reconnect polish (P4) remain follow-ups.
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
| `inventory.equip.requested` / `.dispatched` | equip flow | `player_id`, `item_id`, `slot`, `profile_revision` | the inventory surface requested and dispatched to the shared weapon owner; `weapon.equip.*` owns the applied result |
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
- 2026-12-09 — Equip result ownership: the inventory emits `inventory.equip.requested`
  and `.dispatched`; the shared weapon owner (`equipweapon`) emits
  `weapon.equip.*` as the applied result. The inventory never claims an equip
  success it did not observe. Free-text search is deferred until the HUD text
  focus owner exists; v1 ships category filters. Rationale: one owner for
  weapon state and no second keyboard-capture path in gameplay.
  Context `ctx-e762f4bc77fc`, `issue-f671d8d149fd`.
- 2026-12-09 — Approved for the RPG window slice on the floating-window model
  (`R-GUI-WINDOW-01`). P0-P2 (read-only list, equip, drop) are authorized for
  the next implementation passes; gamepad/touch parity and shop/reconnect
  polish stay in P3/P4. Rationale: the user approved the RPG GUI plan and the
  existing shop tab only lists items, so the smallest usable screen is the
  windowed list plus equip/drop. Context `ctx-e762f4bc77fc`,
  `issue-f671d8d149fd`.

---

# Inventory, hotbar, and world pickup v2 — 2026-12-03

**Status:** DRAFT — desired behavior. This section supersedes the v1 “no
drag-to-drop” decision for modes that opt into the tools/inventory path.
**Owner:** inventory GUI + profile owner. Companions:
[tools](../tools/tools.md) (tool behavior, pickup/drop world entities),
[interact system](../interact-system/interact-system.md) (shared input),
[binds](../binds/binds.md) (hotbar/drop binds),
[Survive the Disasters](../gamemodes/survive-the-disasters.md) (mode use).

## Scope / does not

This section adds:

- infinite logical inventory storage with paginated/scrollable presentation;
- hotbar slots `1`–`0`;
- drag/drop between inventory and hotbar;
- search with matching-prefix highlight;
- walk-over, interact-key, and mouse-click pickup;
- `Backspace` drop of the held tool;
- one held tool at a time;
- server-authoritative pickup/drop and idempotent transactions.

It does not own:

- item quantity authority (profile owner);
- tool behavior (tools spec);
- world pickup entity ownership (tools/interaction owner);
- shop prices (shop owner).

## Data model

```text
Profile
  items: item_id -> quantity          (unbounded logical storage)
  hotbar[10]: item_id or empty
  equipped_item_id: item_id or empty  (one held tool)
```

- The inventory is logically infinite; the screen pages/scrolls.
- Hotbar has exactly 10 slots, bound to `1 2 3 4 5 6 7 8 9 0`.
- A hotbar slot is a reference to an owned item, not a second quantity.
- `equipped_item_id` is the one held item; changing hotbar selection changes it.
- Dropping/removing an item clears its hotbar references.
- A tool can appear in only one hotbar slot at a time (first assignment wins;
  moving it removes the old reference).

## Drag/drop and swap

- Drag an item from inventory to a hotbar slot:
  - empty slot: assign the item;
  - occupied slot: swap the two items/slots.
- Drag from inventory slot `565` to hotbar slot `3`:
  - hotbar `3` receives that item;
  - inventory slot `565` receives the item that was in hotbar `3` (or becomes
    empty).
- Drag from one hotbar slot to another: swap.
- Drag from hotbar to inventory: remove from hotbar; inventory retains the item.
- The UI never mutates quantity locally. It sends one owner command with a
  request id and renders the returned revision.
- A rejected drag snaps back and shows the reason.

## Search

- Case-insensitive prefix/substring search over display name and item id.
- Matching prefix characters render green; the rest remains white.
- Results sort by best match: exact prefix first, then prefix length, then
  alphabetical, then stable item id.
- Empty query shows all items in stable alphabetical order.
- No results shows exactly: `search returned no results :(`.
- Example: typing `m` may show `mace`, `molotov`, `money`; typing `ma` puts
  `mace` first; the matched `m`/`ma` characters are green.
- Hovering/selecting a world pickup shows the clickable cursor; clicking outside
  range is rejected.
- Search never mutates the profile.

## Pickup methods

A mode/config selects which methods are enabled:

```json
"inventory": {
  "pickup_methods": ["walk_over", "interact", "click"],
  "drop_bind": "backspace",
  "hotbar_slots": 10,
  "infinite_storage": true
}
```

### 1. Walk over

- Actor overlap with a world tool pickup.
- Server validates range/ownership and adds one item.
- If a hotbar slot is free, assign it to the next free slot and select it
  (auto-equip) by default; the mode may disable auto-equip.
- If no free slot, the item stays in inventory only.
- One pickup per item entity; duplicate overlap does not duplicate.

### 2. Interact key

- Look at the tool pickup, within range, press the shared interact action
  (default `F`).
- Uses the existing interaction target/prompt path.
- Keyboard, gamepad, and touch use the same action.

### 3. Mouse click

- Hovering a clickable world tool changes the cursor to the “clickable” cursor.
- Clicking within the allowed range picks it up.
- Clicking across the map does nothing; the server range-checks.
- Touch taps use the same target/range rule.

## Drop

- `Backspace` while holding a tool drops it.
- The server removes it from the hotbar/equipped state and inventory, then
  creates one authoritative world pickup entity at the drop position.
- The drop is one transaction with an event id; retry does not create duplicates.
- The dropped item can be picked up again by any enabled method.
- Dropping a non-droppable/unique item is rejected with a reason.

## Authority and reliability

- Server owns inventory quantities, hotbar assignment, equipped item, pickup
  entity spawn/removal, and drop creation.
- Client sends intent only; it never adds/removes items locally.
- Every pickup/drop carries `request_id`, `profile_revision`, and `event_id`.
- Duplicate requests are idempotent.
- A stale revision is rejected; the client refreshes.
- A reconnecting player receives the full profile/hotbar/equipped snapshot, not
  a partial delta.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `inventory.hotbar.assign` | item assigned/moved | `player`, `item`, `slot`, `from`, `request_id` | hotbar changed |
| `inventory.hotbar.swap` | two slots swapped | `player`, `a`, `b`, `request_id` | swap semantics |
| `inventory.search` | query changes (sampled) | `player`, `query`, `results`, `first_match` | search behavior |
| `inventory.pickup.walk` | walk-over pickup | `player`, `item`, `entity`, `slot` | method 1 |
| `inventory.pickup.interact` | interact pickup | `player`, `item`, `entity`, `slot` | method 2 |
| `inventory.pickup.click` | click pickup | `player`, `item`, `entity`, `slot` | method 3 |
| `inventory.drop` | held tool dropped | `player`, `item`, `entity`, `request_id` | authoritative drop |
| `inventory.snapshot` | reconnect/join | `player`, `revision`, `items`, `hotbar`, `equipped` | full state |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `inventory.pickup.duplicate` | same entity picked twice | `player`, `entity`, `request_id` | idempotency |
| `inventory.drop.duplicate` | same drop retried | `player`, `request_id` | idempotency |
| `inventory.pickup.out_of_range` | click/interact too far | `player`, `entity`, `distance` | range check |
| `inventory.hotbar.full` | no slot for walk-over | `player`, `item` | inventory-only fallback |
| `inventory.search.empty` | no results | `query` | expected empty state |
| `inventory.action.rejected` | owner rejects | `player`, `action`, `reason` | no local mutation |

## Acceptance

1. Walk over a skateboard tool: it enters inventory and the next free hotbar slot.
2. If all 10 hotbar slots are full, it stays in inventory; drag/drop can assign it.
3. Drag inventory slot 565 to hotbar 3: slot 3 swaps with 565.
4. Search `m` shows `mace` first and highlights the `m` green.
5. Search `zzzz` shows `search returned no results :(`.
6. Look at a tool within range and press interact: pickup succeeds.
7. Click a world tool within range: pickup succeeds; clicking far away fails.
8. Backspace drops the held tool; a pickup entity appears; retry does not
   duplicate it.
9. Only one tool is held at a time.
10. Reconnect restores inventory, hotbar, and equipped tool.
11. All modes use one action model for keyboard, gamepad, and touch.

## Open decisions

- Whether the first Survive slice uses the full inventory or only a minimal
  hotbar.
- Exact hotbar assignment when an item is already in a slot.
- Whether dropping a tool removes it from inventory entirely or moves it to the
  world entity (the requested behavior is remove).
- Item stack/quantity rules for tools vs consumables.
- Cursor asset and clickable highlight.
- Mobile layout for 10 hotbar slots.

## Decision log

- 2026-12-03 — v2 adds infinite storage, 10-slot hotbar, drag/drop swap,
  green-prefix search, walk-over/interact/click pickup, backspace drop, one
  held tool, and server-authoritative idempotent transactions. Context
  `ctx-6914372d2adf`.

- 2026-12-08 — The inventory is a floating window on the shared window model (snap + prevent overlap) rather than a single modal that closes another panel. Opening the inventory and the shop can coexist as separate non-overlapping windows; true modals (password, destructive confirm) keep the single-modal rule. Context `ctx-85f3a299ec15`, issue `issue-f671d8d149fd`.
