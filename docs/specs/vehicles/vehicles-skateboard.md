# Skateboard and BMX Vehicles

**Purpose:** define the arcade trick-vehicle direction for skateboards and BMX
bikes.
**Audience:** vehicle physics, animation, input, map, and gamemode contributors.
**Status:** DRAFT — desired behavior and tool integration are specified;
implementation, tuning, and visual acceptance are deferred. Skateboards and BMX
are not part of the first online car slice (2026-11-03) or the first Survive
playable.
**Does not:** require simulation-grade skateboarding, define a complete trick
scoring system, or make a separate physics engine for each vehicle.

## Design goal

Skateboards and BMX bikes should be fast to understand and fun to ride. The
initial feel is an arcade movement playground inspired by Tony Hawk Pro Skater,
Skate, and the playful handling of Roblox vehicles. It should support ramps,
gaps, bowls, rails, and improvised tricks without requiring advanced controls.

The skateboard and BMX are assemblies in the general vehicle system. Shared
physical entities, collision, constraints, fixed-tick simulation, and
replication remain the foundation. Each template has separate balance,
traction, gravity, steering, and jump tuning.

## Initial keyboard controls

| Input | Grounded behavior | Airborne behavior |
|---|---|---|
| W | Accelerate forward | Maintain or influence forward drive as tuned |
| S | Brake; continue input to reverse | Brake/air control as tuned |
| A / D | Steer and lean left/right | Rotate about world Z (up) |
| Space held | Crouch/compress and charge a jump | No extra action in the first profile |
| Space released | Jump; a longer grounded hold produces a higher jump | No extra action in the first profile |

The same action map applies to skateboard and BMX at first. Tuning may make
pedaling, braking, balance, and jump response feel different without changing
the input contract. All actions must be remappable and accessible through
controller or touch bindings on supported platforms.

## Handling and tricks

- Keep the rider attached to the board or bike during ordinary riding.
- Use the shared actor animation and pose systems for leaning, crouching, and
  airborne poses.
- Preserve enough air control to make ramps and jumps expressive; gravity and
  rotation are tunable rather than dictated by simulation realism.
- Basic steering and jump release should work without a trick-combo input.
- Future mode-specific tricks may add score or timed power, but the vehicle
  physics system does not award points or special-case a mode.
- Collisions with scenery use the shared physical collision world.

The Skatepark mode is the tuning and practice home. It should make repeated
spawn, ride, jump, fall, and restart cycles easy.

## Acceptance criteria

1. A new player can accelerate, steer, brake, and jump without reading a
   control manual.
2. A short and long Space hold produce visibly different jump heights.
3. Board and rider remain aligned through ordinary ground riding and jumps.
4. A/D produces clear ground lean and controllable airborne rotation.
5. The player can ride ramps and cross triangle seams without persistent
   snagging or uncontrolled bounce.
6. All tuning runs through the shared fixed-tick vehicle owner and can be
   observed and adjusted without changing mode-specific physics code.

## Future work

Trick combinations, rail grinding, manuals, spins, scoring, replays, NPC
riding, and recorded-input NPC performances are later slices. A long recorded
performance matching across machines is an aspirational replay research goal,
not an acceptance requirement for the first board or bike.

## Related specifications

- [Vehicles](vehicles.md)
- [BMX](vehicles-bmx.md)
- [Skatepark](../gamemodes/skatepark.md)
- [Replay](../replay/replay.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Inventory](../gui/inventory.md)
- [Tools](../tools/tools.md)

## Shared vehicle-platform requirements (2026-11-04)

The skateboard is a future assembly on the same general vehicle platform as the
car. The online-car slice established these requirements for it:

- Wheels remain analytic suspension units with scalar spin; do not model a
  skateboard wheel as an ordinary body primitive.
- The board/rider assembly must use server-authoritative motion and the shared
  physical-entity replication path.
- Seat/attachment occupancy, entering, and exiting must use the shared
  occupancy and interaction owners, not a skateboard-only seat path.
- The primitive builder (`box`, `slope`, `sphere`, `cylinder`) provides the
  visual/collision body; wheels and trucks are authoring attachments.
- The map editor places board instances; the builder edits the reusable
  template. Neither path may create a second physics world.
- A client mirror never simulates authoritative board forces. It interpolates
  the replicated chassis and visual wheel/truck state.
- A missing template or malformed board spawn fails closed with a diagnostic.

These requirements prevent the skateboard/BMX work from duplicating networking,
seat, or collision code when their first playable slice begins.

## Tool and disaster integration — 2026-12-03

The skateboard is also a **tool** in the inventory/hotbar system.

### Controls

| Input | Grounded | Airborne |
|---|---|---|
| `W` | accelerate forward | limited forward influence |
| `S` | brake, then reverse | brake/air control as tuned |
| `A` | rotate about Z left / lean | rotate about Z left |
| `D` | rotate about Z right / lean | rotate about Z right |
| `Space` | jump if grounded; longer hold = higher | no extra action first pass |

The first pass is intentionally the old-Roblox-skateboard feel: low friction,
easy spin, forgiving landing, arcade momentum, not simulation-grade
skateboarding.

### Pickup, inventory, and hotbar

- An unridden/unheld skateboard is a physical entity in the world.
- Walk over it, press the shared interact key, or click it (per mode) to pick
  it up.
- Pickup adds one `skateboard` tool to inventory and the next free hotbar slot.
- If no hotbar slot is free, it stays in inventory only.
- Selecting the hotbar slot holds the tool.
- Using the held skateboard spawns/enters the board.
- Dropping it (`Backspace` while held) exits/spawns the world entity again.
- A mode may drop 50 skateboards at random authored points; each is one world
  pickup with idempotent pickup identity.
- Bots may use skateboards from their actor preset/role loadout.

### Physics and networking

- The board is a chassis physical entity; wheels/trucks are analytic/visual
  attachments, not a second physics world.
- Server owns spawn/despawn, board motion, wheel state, seat occupancy, jump, and
  pickup/drop.
- Clients send the shared vehicle input and interpolate the authoritative mirror.
- A client joining mid-ride receives the authoritative spawn/seat state.
- A missing template or malformed board fails closed with a diagnostic.

### Round reset

- At disaster end, despawn spawned boards and restore authored board placements.
- Remove pickup entities created by the disaster.
- Restore any inventory/hotbar state that the mode says is session-local; do not
  silently delete a player's earned tool.

### Evidence

| Event | When | Fields | Proves |
|---|---|---|---|
| `skateboard.spawn` | board created | `board`, `template`, `position`, `source` | board exists |
| `skateboard.pickup` | tool picked up | `player`, `board`, `slot`, `method` | inventory route |
| `skateboard.enter` | rider enters | `player`, `board`, `seat` | occupancy |
| `skateboard.ride` | sampled | `board`, `speed`, `grounded`, `tick` | motion |
| `skateboard.jump` | jump release | `board`, `charge`, `height` | control |
| `skateboard.drop` | tool dropped | `player`, `board`, `request_id` | authoritative drop |
| `skateboard.despawn` | cleanup/reset | `board`, `reason` | cleanup |

Bad events: `skateboard.pickup.duplicate`, `skateboard.seat.desync`,
`skateboard.spawn.invalid`, `skateboard.orphan`, `skateboard.input.rejected`.

Acceptance: pickup by all enabled methods, next-free hotbar assignment, ride,
jump, spin, drop, second client agreement, bot use, and clean per-round reset.

## Decision log

- 2026-12-03 — Skateboard is a tool + vehicle: W/S/A/D/Space old-Roblox feel, low
  friction, physical when unridden, pickup/hotbar/drop, server-authoritative
  network, per-round reset. Context `ctx-6914372d2adf`.
