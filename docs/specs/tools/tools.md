# Tools, toys, and held items

**Status:** DRAFT — desired behavior. The current file was an intent note; this
replaces it with the tool ownership contract.
**Purpose:** define what a tool is, how it is held, used, picked up, dropped, and
how modes choose interaction methods.
**Audience:** inventory, interaction, weapons, animation, audio, network, and
gamemode contributors.
**Does not:** own the inventory screen (inventory spec), item quantities
(profile owner), or arbitrary Lua behavior.

## Scope / does not

This spec owns:

- tool identity and behavior classes;
- one held tool at a time;
- pickup methods and drop;
- tool action/use presentation;
- per-mode interaction method policy;
- server authority and idempotency.

It does not own:

- inventory layout/search/hotbar
  ([inventory](../gui/inventory.md));
- world pickup entity rendering and physical body
  ([moving physical objects](../moving-physical-objects/moving-physical-objects.md));
- the shared interact input
  ([interact system](../interact-system/interact-system.md),
  [binds](../binds/binds.md));
- damage formulas (weapons/damage owner).

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Inventory/hotbar | `docs/specs/gui/inventory.md`, `src/rpg/rpg-profile-store.*` |
| Interact action | `src/interaction/*`, `docs/specs/interact-system/interact-system.md` |
| Binds | `docs/specs/binds/binds.md`, `config/input/*` |
| World pickup/drop entity | `docs/specs/creators/npc-dialogue-and-shop.md`, `PhysicalEntitySystem` |
| Weapon/action animation | `src/combat/weapon-system*`, `src/entities/player-animation.*` |
| Spatial audio | `src/audio/*` |
| Tool runtime | none; this spec is the owner |

## Tool classes

| Class | Examples | Behavior |
|---|---|---|
| `weapon` | revolver, shotgun, sword | existing combat path |
| `movement` | skateboard, BMX, car | equip/spawn vehicle; see vehicle specs |
| `toy` | soda, food, ball, noise-maker | animation + effect + sound; no player damage by default |
| `utility` | gravity gun, medkit, flare | shared action path with a defined effect |
| `placeable` | block, trap, decal | spawns a world entity |

A tool definition is data, not a new C++ class. It references an existing
behavior owner.

**Authored Tool objects (2026-12-31, `R-MAP-EDITOR-ITEM-01`, contexts
`ctx-afe4c0e9fefc` / `ctx-f9d51469739a`).** In a creator project, a `Tool`
child under an authored `Model` is the inspectable data descriptor for a
reusable item. Its `value` JSON carries bounded configuration. Its client and
server behavior live in sibling `Script` children and execute through the
existing Luau world runtime; server scripts use existing capability owners
such as `actor.heal` for authoritative effects. Native tool/weapon registries
remain the execution owner for combat/hotbar tools; this authoring descriptor
does not create a second equipment store. Decision: author item behavior in
Luau scripts and reuse the shared object hierarchy. Rejected a native item
class because it duplicates Explorer, persistence, script reload and
multiplayer owners. Falsifiable check: Explorer shows the Model and Tool,
editing a Script document changes the live authoritative outcome on server
and a second client sees the client-script presentation after save/reopen.

## One held tool

- The player has exactly one `equipped_item_id`.
- Selecting a hotbar slot equips that item.
- Equipping another tool unequips the first.
- A tool can be in inventory without being in a hotbar.
- Dropping the held tool removes it from inventory/hotbar and creates one world
  pickup entity.
- Bots use tools through their actor preset/role loadout, not the player
  inventory.

## Use

- Primary attack/use uses the existing action input.
- A toy plays its authored animation, effect, and sound on all clients.
- A weapon uses the shared combat path.
- A movement tool enters/spawns the vehicle path.
- A utility tool calls its authored shared action.
- Tool use is server-authoritative for gameplay effects; cosmetic effects may be
  predicted but reconcile.
- Rate limits and cooldowns are tool data.

## Pickup methods

A mode selects which methods are enabled:

```json
"tools": {
  "pickup_methods": ["walk_over", "interact", "click"],
  "drop_bind": "backspace",
  "allow_player_damage": false
}
```

### Walk over

Actor overlap with the world pickup. Server validates and adds one item. If a
hotbar slot is free, assign the next free slot and auto-equip it by default; the
mode may disable auto-equip. If not, inventory only.

### Interact

Look at the pickup within range and press the shared interact action (default
`F`). Uses the existing interaction target/prompt. Keyboard, gamepad, and touch
share the action.

### Click

Hover shows the clickable cursor; click within range picks up. Out-of-range
clicks are rejected by the server. Touch taps use the same range rule.

## Drop

- `Backspace` while holding a tool drops it.
- Server removes it from inventory/hotbar/equipped and creates one authoritative
  world pickup entity.
- The pickup is a physical entity when the mode requires it; otherwise a static
  pickup marker.
- Drop is idempotent by request/event id.
- A unique/undroppable tool is rejected with a reason.

## Per-mode interaction policy

Modes declare which methods are allowed. The shared interaction owner resolves
the input; the mode only selects the allowlist.

- A mode may allow all three.
- A mode may disable click for balance/accessibility.
- A mode may require interact only.
- A mode may disable pickup entirely.

Do not add a shop-only or skateboard-only pickup path.

## Food and toys

- A food/toy is a `toy` tool.
- Click/attack plays an animation and broadcasts one effect/sound event.
- Other clients see/hear the same event.
- No damage to players by default; mode data controls friendly fire.
- A consumed item is removed from inventory after the use transaction.
- A thrown item becomes a world physical entity; the same pickup methods can
  retrieve it.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `tool.equip` | hotbar/equip | `player`, `tool`, `slot`, `revision` | one held tool |
| `tool.use` | primary action | `player`, `tool`, `action`, `tick` | use path |
| `tool.pickup.walk` / `.interact` / `.click` | pickup | `player`, `tool`, `entity`, `method` | all pickup methods |
| `tool.drop` | backspace/drop | `player`, `tool`, `entity`, `request_id` | authoritative drop |
| `tool.effect` | toy/cosmetic action | `tool`, `effect`, `sound`, `position` | all clients see/hear |
| `tool.consume` | food/consumable | `player`, `tool`, `remaining` | inventory transaction |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `tool.pickup.out_of_range` | click/interact too far | `player`, `entity`, `distance` | range check |
| `tool.pickup.duplicate` | repeated request | `player`, `entity`, `request_id` | idempotency |
| `tool.drop.duplicate` | repeated drop | `player`, `request_id` | idempotency |
| `tool.use.rejected` | cooldown/ownership | `player`, `tool`, `reason` | authority |
| `tool.effect.client_only` | client-only effect | `tool`, `client` | presentation split |
| `tool.pickup.active_tool` | pickup while already holding | `player`, `tool` | one-held rule |

## Acceptance

1. Walk over a skateboard: it enters inventory and next free hotbar slot.
2. Look at a soda and press interact: it is picked up.
3. Click a tool within range: picked up; out-of-range click rejected.
4. Backspace drops the held tool; one world pickup appears; retry is idempotent.
5. Selecting hotbar `3` holds that tool; selecting `4` unequips `3`.
6. A toy plays its animation/effect/sound for every client.
7. A food item is consumed once and removed from inventory.
8. Bots can use tools from their actor preset.
9. A mode can disable click pickup without breaking interact pickup.
10. One tool is held at a time.

## Open decisions

- Exact tool definition schema and behavior registry.
- Whether food is consumed immediately or after an animation.
- Whether dropped pickups are physical bodies or static markers per mode.
- Whether tools can be thrown with the gravity gun later.
- How tool durability/quantity works.
- The clickable cursor asset and touch target size.

## Related specifications

- [Inventory](../gui/inventory.md)
- [Interact system](../interact-system/interact-system.md)
- [Binds](../binds/binds.md)
- [NPC dialogue, shops, and drop/pickup](../creators/npc-dialogue-and-shop.md)
- [Weapons](../weapons/weapons.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Skateboard](../vehicles/vehicles-skateboard.md)
- [BMX](../vehicles/vehicles-bmx.md)

## Decision log

- 2026-12-03 — Tools are data-defined held items with one held tool at a time,
  three pickup methods, backspace drop, per-mode pickup policy, and shared
  animation/effect/sound authority. Context `ctx-6914372d2adf`.
