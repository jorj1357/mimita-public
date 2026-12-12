# Gravity gun, object presets, physical impact damage, and hit-flinch

Status: IN IMPLEMENTATION (2026-12-10). The creator explicitly asked to build the
whole feature now, including the newer beam/hand/hum/scroll interaction, literal
metric ranges, any-valid-target grabbing, mutual actor carry (arcade mode 1),
and live Luau authoring. The earlier "do not implement during the Rocket League
proof" note is superseded by the 2026-12-10 decision log entry below.
Owner: creator-studio-physics-playground (implementation), spec owner shared.
Issue: `issue-5534074d9309` (authoring umbrella), with a dedicated grab/carry
issue to be opened when the first slice lands.
Companions: `docs/specs/moving-physical-objects/moving-physical-objects.md`,
`docs/specs/vehicles/rocket-league-physics-and-glb.md`,
`docs/specs/camera/camera.md`, `docs/specs/effects/effects.md`,
`docs/specs/weapons/weapons.md`.

## 1. Purpose

Define a Garry's-Mod-style gravity gun and a physically derived damage model for
arbitrary imported `.glb` objects, with material presets and a camera hit-flinch.
The target is: import anything, set its material and mass, pick it up, throw it,
and have the impact read and feel physically correct.

## 2. Scope and what this spec does not own

In scope:

- a dedicated gravity-gun weapon/tool: hold, carry, release, throw;
- inherited momentum when the camera moves and the player releases;
- grabbing and throwing actors (players and NPCs);
- object presets: glass, wood, stone, obsidian, steel, anchored,
  indestructible;
- mass-, density-, edge-, and corner-derived impact damage;
- camera flinch: white flash, blackout intensity, disorientation, recovery;
- arbitrary GLB support through the existing import tiers.

Not owned here:

- the Rocket League vehicle/ball physics proof; that is
  `docs/specs/vehicles/rocket-league-physics-and-glb.md`;
- the generic GLB import/collision tiers; that is the same document and
  `moving-physical-objects.md`;
- weapon balance, ammo, reload, or the existing gun framework;
- networking topology; the gravity gun uses the existing server-authoritative
  entity and damage paths.

## 3. Spec as a magic wand

If this spec is implemented 1:1:

- look at any allowed object, hold left click, and it floats toward the gun;
- release left click and it drops with its current momentum;
- right click and it is thrown; turning the camera before release gives it that
  momentum and it keeps going;
- a glass crate shatters, a wood crate splinters, a stone crate cracks, an
  obsidian crate breaks harder and sharper, a steel crate dents/bends but does
  not shatter, an anchored crate never moves, and an indestructible crate is
  never damaged;
- a heavy dense corner hitting a player does far more damage than a flat face;
- a hard hit produces a white flash, then a blackout whose strength matches the
  damage, plus a disoriented camera that recovers over a configurable time
  (default about 5 seconds, measured in ticks).

If that is not observed and felt, the spec is wrong.

## 4. Terms

- **Gravity gun**: the dedicated tool that holds and throws a physical body.
- **Hold constraint**: the spring/point constraint between the gun's aim anchor
  and the held body.
- **Throw**: release the constraint and apply an impulse along the aim direction.
- **Inherited momentum**: the held body keeps the camera/aim velocity at the
  moment of release.
- **Feature**: the part of the collider that hit: face, edge, or corner.
- **Fracture mode**: how a material fails: shatter, splinter, crack, bend, none.
- **Flinch**: the client-side camera and screen response to a confirmed hit.
- **Blackout**: the black vignette/overlay whose strength scales with damage.

## 5. Evidence contract

### 5.1 Good events

| Event | When | Fields that prove it | Proves |
|---|---|---|---|
| `gravity.grab` | grab accepted | `gun_id`, `entity_id`, `target_kind`, `mass_kg`, `distance_m`, `feature`, `tick` | A valid object was picked |
| `gravity.hold` | 1 Hz while held | `entity_id`, `distance_m`, `speed_mps`, `constraint_force_n`, `tick` | The object is actually held, not teleported |
| `gravity.distance` | scroll changes hold distance | `entity_id`, `distance_m`, `tick` | Wheel distance is applied server-side |
| `gravity.release` | release/drop | `entity_id`, `velocity_mps`, `angular_velocity`, `reason` | Momentum is preserved |
| `gravity.throw` | right-click throw | `entity_id`, `mass_kg`, `impulse`, `velocity_mps`, `camera_velocity_mps` | The throw is mass-aware and inherits aim momentum |
| `gravity.reject` | grab refused | `entity_id` or `reason`, `mass_kg`, `distance_m`, `motion`, `tick` | Limits are explicit (too heavy, anchored, out of range) |
| `impact.body_contact.applied` | entity hits actor/world/part | `part_id`, `actor_id`/`other_part_id`, `mass_kg`, `speed_mps`, `feature`, `feature_scale`, `angle`, `angle_scale`, `damage`, `tick` | Damage is derived from the physical contact (implementation event name; the draft's `physical.impact.damage` row is superseded by this shared event) |
| `material.fracture` | material fails | `entity_id`, `material`, `mode`, `fragment_count`, `impact_energy`, `feature` | The preset produced the intended failure |
| `material.bend` | steel yields | `entity_id`, `stress`, `strain`, `dent_depth`, `tick` | Steel deforms instead of shattering |
| `camera.flinch.begin` | confirmed hit | `intensity`, `damage`, `direction`, `flash_ticks`, `blackout_alpha`, `recovery_ticks` | Flinch strength matches the hit |
| `camera.flinch.end` | recovery done | `intensity`, `duration_ticks`, `tick` | The camera returns to normal |
| `actor.thrown.impact` | thrown player/NPC hits world | `actor_id`, `speed`, `mass`, `damage`, `wall_normal`, `tick` | Thrown actors take collision damage |

### 5.2 Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `gravity.hold.lost` | constraint breaks or target despawns | `entity_id`, `reason`, `force` | The hold is unstable or over limit |
| `gravity.teleport` | held body snaps more than the allowed step | `entity_id`, `delta`, `tick` | The hold is teleporting instead of pulling |
| `physical.impact.ignored` | contact below threshold | `source_id`, `target_id`, `speed`, `mass` | Tuning or threshold mismatch |
| `camera.flinch.desync` | client flinch without confirmed damage | `intensity`, `tick` | Presentation is inventing hits |
| `material.invalid` | preset missing/unknown | `preset`, `entity_id` | Data error; fall back to default |

### 5.3 Accuracy indicators

| Indicator | Target |
|---|---|
| Grab range | config value; no grab beyond it |
| Held-object step | no teleport; max pull speed config |
| Throw speed | `throwSpeedMps` ± 5% for a reference mass |
| Mass response | heavy object visibly slower than light object |
| Feature damage | corner > edge > face for the same mass/speed |
| Material failure | glass/wood/stone/obsidian/steel match their preset |
| Flinch | blackout alpha and recovery match the damage curve |
| Recovery | default 300 ticks (5 s at 60 Hz), config editable |
| Performance | no per-frame entity work; fixed-tick only |

## 6. Gravity gun design

### 6.1 Tool and input

Dedicated weapon/tool, not a console-only command.

- **Left click hold**: while aimed at an allowed object, grab and hold it.
- **Left click release**: stop holding; the object keeps its current velocity.
- **Right click**: throw along the aim direction with the configured impulse.
- **Camera turn before release**: the held object inherits the aim velocity and
  continues forward after release.
- **Mouse wheel / secondary**: adjust hold distance (optional).
- **F key / interact**: alternative grab/release bind.

Input is sampled on the fixed tick. No input buffer, no cooldown timer.

### 6.1a Creator refinement (2026-12-10, literal)

- **Left mouse button held** while looking at a valid target is the grab input.
  Release drops; the object keeps its current velocity. Right click throws.
- On grab, draw a **white beam from the object to the hand**, show the hand
  extended forward holding it, and play a **low magical hum** loop while held.
- **Mouse wheel** moves the target closer/farther. Distance is literal meters:
  minimum **0.01 m**, default reach **10 m**, maximum **999,999 m**. The limit is
  configuration, not an implementation clamp; the ray/query must use the shared
  broadphase and record `range_clamped` only when a mode intentionally lowers it.
- **Any valid target**: crates, monsters, rockets, projectiles, players, NPCs,
  ragdolled actors, dead actors, actor parts, dropped tools, and bullets. One
  grabbable contract resolves kind + stable id; do not add a grab path per kind.
- The beam, hand pose, and hum are client presentation driven by replicated grab
  state. The server owns target choice, hold constraint, and distance.
- The held body must not teleport; it is pulled by a spring/constraint and still
  collides with the world.

### 6.1b Mutual carry (arcade mode 1)

- Players and NPCs can grab each other in **arcade mode 1**; if two ragdolled
  actors grab each other, both holds compose and both may lift/fly. This is the
  intended fun.
- **Mode 2 (realistic)** keeps the same input but does not allow self-lift from
  mutual holds; holds break under counter-force. Mode selection is world/mode
  config, not a second physics path.
- The hold is force/spring based so mutual holds compose; a kinematic tow is only
  allowed for a single holder in a mode that explicitly opts in.

### 6.2 Grab rules

- Ray from the eye/camera through the aim direction.
- Pick the nearest dynamic `PhysicalEntity` within `grabRangeM`.
- Reject if `mass > maxHoldMassKg`, `motion != Dynamic`, `anchored`, or
  `indestructible`.
- Reject actors unless `canGrabActors` is enabled; actor grab uses the same mass
  limit and a shorter range.
- Grab point is the exact ray hit point, so the object hangs from the hit
  feature, not its center.

### 6.3 Hold model

Use the existing `ConstraintSystem` (`src/physics/constraints/`), not a new
physics system.

- Create a slider/point constraint between a world anchor and the held entity.
- `localAnchorA` is the aim point in world space; update it every fixed tick.
- `localAnchorB` is the grab point in the entity's local space.
- Spring stiffness/damping are mass-scaled so a light crate and a heavy barrel
  both feel controlled.
- Cap the constraint force; if it exceeds `breakForce`, drop the object and fire
  `gravity.hold.lost`.
- The held body still collides with the world; the gun pulls, it does not
  disable collision.
- Do not teleport the body. If the player turns too fast, the spring lags.

### 6.4 Throw

- Remove the constraint.
- `throwVelocity = aimDirection * throwSpeedMps` plus the camera/aim velocity
  at release, capped by `maxThrowSpeedMps`.
- Apply `impulse = throwVelocity * mass` so the body reaches the intended speed
  regardless of mass, but heavier objects get a lower cap.
- Add optional angular impulse from camera yaw/pitch or mouse wheel spin.
- The throw is server-authoritative; the client predicts the release presentation
  only.

### 6.5 Actors

- If `canGrabActors` is enabled, the same constraint can hold a player or NPC.
- A held actor is not damaged by the hold itself.
- When thrown, the actor becomes a projectile: on world contact, apply the
  physical impact damage and the camera flinch below.

### 6.6 Presentation (2026-12-10 refinement)

- Reuse the shared beam primitive from
  [`decals-and-beams.md`](../effects/decals-and-beams.md); the hold beam is
  presentation-only (no damage), white, from the hand bone to the target hit
  point, with bounded client jitter.
- Replicate one compact hold record per holder (holder, target kind/id +
  generation, distance, state, tick, seed) on change and at 5 Hz; clients
  derive the beam and hand pose locally from replicated target poses.
- One additive hand/arm pose while holding; it must not move the authoritative
  aim ray.
- A humming loop plays on the holding client and nearby clients, starts on
  grab, and stops within 100 ms of release/lost. One loop per holder.
- Impact audio is one bounded `impact.surface.sound` event per physical impact
  (position, normal, material, speed, sound key, seed), played by the client
  audio owner; do not call client `sound.play` from a server script.
- Good events: `gravity.present`, `gravity.hum.start/stop`,
  `impact.surface.sound`. Bad: `gravity.present.desync`, `gravity.hum.orphan`,
  `impact.sound.over_budget`, `effect.beam.client_hit`.
- Acceptance: two clients show the same target/distance (endpoint ≤ 5 cm from
  the authoritative hold point), wheel distance updates within 100 ms, hum
  stops with the hold, one sound per impact, and no client-created hit.
  The full contract is in
  [`physics-playground-phase-review.md`](physics-playground-phase-review.md).

### 6.7 Controlled damage A/B (2026-12-10)

- Configurable `k`, `min_speed_mps`, `min_mass_kg`, `min_damage`,
  `max_damage_per_hit`, feature scales, pair cooldown, and per-mode
  `damage_scale`.
- Required measurement: same source mass and speed against the same target gives
  face < edge < corner with a raised clamp. The current 1..80 clamp hides the
  difference on heavy hits and must be mode-configurable before that claim.
- The full matrix and acceptance are in
  [`physics-playground-phase-review.md`](physics-playground-phase-review.md).

## 7. Object presets

Two layers:

1. **Material** (`config/materials.json`): density, strength, hardness,
   fracture threshold, cut resistance, restitution, friction, sound.
2. **Preset** (`config/object-presets.json`): material + motion + damage mode +
   mass/COM overrides + fragment style + grab limit.

### 7.1 Preset table

| Preset | Density | Strength | Fracture mode | Behaviour |
|---|---|---|---|---|
| glass | low (~2500) | very low | shatter | many small sharp shards, loud break, low grab mass |
| wood | ~700 | low/medium | splinter | long thin fragments, grain direction, medium grab mass |
| stone | ~2400 | high | crack | chunky fragments, heavy, hard to grab |
| obsidian | ~2600-3000 | very high | shatter (sharp) | denser and harder than stone, conchoidal sharp shards |
| steel | ~7800 | extreme | bend/tear | dents and bends, never shatters into small pieces, very hard to grab |
| anchored | material | material | material | never moves; still damageable/cuttable |
| indestructible | material | infinite | none | never moves, never damaged |

### 7.2 Fracture modes

- **Shatter**: many small fragments, high impulse spread, sharp feature damage.
- **Splinter**: fewer long fragments along the material grain; anisotropic.
- **Crack**: medium chunks; cracks propagate before separation.
- **Bend/tear**: steel yields, dents, and only tears at extreme energy.
- **None**: indestructible; no cuts, no fragments.

### 7.3 Steel v1 (bend, not shatter)

Steel is the elaborate one:

- **Elastic**: below `yieldStress`, the impact is absorbed and the object returns
  to shape.
- **Plastic**: between `yieldStress` and `ultimateStress`, the mesh gets a
  permanent dent. Displace vertices near the contact point along the impact
  normal, with a falloff radius. Reduce local stiffness. No fragments.
- **Tear**: above `ultimateStress`, create a crack/tear at the impact and split
  off a small number of large pieces; never the many small shards of glass.
- **Visual/audio**: metal creak, spark, paint scrape, dent highlight.
- **Data**: `yieldStress`, `ultimateStress`, `strainHardening`, `dentRadiusM`,
  `dentDepthMaxM`, `tearThreshold`, `tearPieceCount`.
- Events: `material.bend`, `material.tear`.

This requires a deformable steel mesh path. The first implementation may ship
the elastic + dent-decal + no-shatter part and keep `material.tear` for a later
slice; the spec remains the target.

### 7.4 Anchored and indestructible

- **Anchored**: `motion = Static` (or Kinematic), `canBeMoved = false`; still
  damageable and cuttable; the gravity gun rejects it.
- **Indestructible**: `motion = Static`, `destructible.enabled = false`,
  `strength = infinity`; the gravity gun rejects it and all damage is ignored.
- Both still provide collision and can be used as world geometry.

## 8. Physical impact damage

### 8.1 Trigger

A dynamic entity contacts a player, NPC, or world surface with enough relative
speed. The same rule applies to a thrown actor hitting the world.

Rule-owned gameplay bodies are not loose damaging parts and never enter this
path, for actor damage or part-part impact: vehicle chassis
(`vehicleChassis`) and the arena ball (`persistenceId == "arena-ball"`).
Vehicle modes have no health (`docs/specs/gamemodes/vehicle-arena.md`
section 18); chassis and ball contacts are physics and scoring only. A
chassis carries its driver inside its own volume, so treating it as a
loose part dealt repeated self-damage to the seated driver while merely
driving (`issue-d1f8fbc9e984`). Loose authored parts and props remain
damaging under this section.

### 8.2 Formula

```text
v        = relative speed at the contact point (m/s)
m        = source mass (kg)
E        = 0.5 * m * v^2
p        = m * v
feature  = face 0.5, edge 1.5, corner 3.0
hardness = clamp(sourceMaterial.surfaceHardness /
                 max(targetMaterial.surfaceHardness, 0.1), 0.1, 5.0)
damage   = (kEnergy * E + kMomentum * p) * feature * hardness
```

- Ignore below `minSpeedMps` (~3 m/s) or `minMassKg` (~5 kg); still push.
- **No damage cap (creator decision 2026-12-10).** Damage is fully derived from
  mass, speed, contact feature, and impact angle; a fast enough heavy corner hit
  may one-shot. Do not clamp the maximum. The minimum is only the physics gate
  above; a zero-energy contact does no damage.
- Cooldown per source/target pair (~0.25 s) so one contact is one hit.
- Friendly fire and PvP/PvE follow the mode's existing damage rules.
- Knockback: `deltaV = p / (m + targetMass) * knockbackScale`.

### 8.3 Feature classification

For a box or convex hull, transform the contact point into the shape's local
space and measure its distance to the face planes:

- near one face plane: **face**;
- near two face planes: **edge**;
- near three face planes: **corner**.

For an arbitrary mesh, use the contact triangle feature: face interior, shared
edge, or shared vertex. The `feature_scale` is part of the event so tuning is
visible.

### 8.4 Thrown actor into a wall

When a player/NPC is thrown and hits world geometry:

- use the actor's mass and the pre-impact velocity;
- apply the same damage formula with the wall material as the target;
- apply the camera flinch below;
- do not double-apply damage from the throw and the wall in the same tick.

## 9. Camera hit-flinch

### 9.1 Presentation

On a confirmed hit:

1. **White flash**: a short white full-screen flash (`flashTicks`, default 2).
2. **Blackout**: a black overlay/vignette whose peak alpha scales with damage.
   More damage = more black. Less damage = less black.
3. **Disorientation**: camera yaw/pitch/roll offset plus shake. The view rotates
   as if hit, then recovers.
4. **Recovery**: all effects return to normal over `recoveryTicks` (default 300
   ticks = 5 s at 60 Hz), config editable.

### 9.2 Intensity

```text
intensity = clamp(damage / referenceDamage, 0, 1)
blackoutPeak = intensity * blackoutMaxAlpha
disorientationDeg = intensity * disorientationMaxDeg
shakeAmplitude = intensity * shakeMax
```

Use an ease-out decay (fast initial recovery, slow tail). The head/weapon model
follows the camera; do not fight the bodycam/ragdoll camera smoothing.

### 9.3 Config

`config/camera/hit-flinch.json` (hot reload):

```json
{
  "enabled": true,
  "flashTicks": 2,
  "blackoutMaxAlpha": 0.85,
  "blackoutCurve": "ease-out",
  "recoveryTicks": 300,
  "disorientationMaxDeg": 12.0,
  "disorientationYawScale": 1.0,
  "disorientationPitchScale": 0.7,
  "disorientationRollScale": 0.4,
  "shakeMax": 0.08,
  "shakeFrequency": 18.0,
  "referenceDamage": 100.0,
  "minDamage": 1.0
}
```

### 9.4 Authority

- The server confirms damage and sends the flinch event/intensity.
- The client applies the presentation and never invents a hit.
- A client-only mode may predict a small local flash for responsiveness, but the
  authoritative blackout/disorientation waits for the server event.

## 10. Arbitrary GLB

This feature reuses the GLB tiers in
`docs/specs/vehicles/rocket-league-physics-and-glb.md`:

- closed convex -> convex hull;
- closed concave -> hull now, decomposition later;
- open/non-manifold -> static mesh, or explicit hull fallback with a warning;
- mass/COM overrides per asset;
- the gravity gun holds any dynamic body under the mass limit, regardless of
  render mesh complexity.

The import event records the tier, hull count, volume, derived mass, and applied
overrides.

## 11. Acceptance

1. Grab a light crate, move it, release it, and throw it; it never teleports.
2. Turn the camera before release; the crate inherits the aim momentum.
3. Heavy objects move slower and are harder to hold; anchored/indestructible
   objects are rejected.
4. Glass/wood/stone/obsidian/steel produce visibly different failure:
   shatter, splinter, crack, sharp shatter, bend/tear.
5. A corner hit does more damage than an edge, and an edge more than a face, for
   the same mass and speed.
6. A thrown actor takes wall-impact damage, knockback, and a camera flinch.
7. A hard hit produces a white flash, a strong blackout, disorientation, and a
   ~5 s recovery; a light hit produces a weak version.
8. Journal events in §5 fire with the expected fields; no `gravity.teleport`,
   `camera.flinch.desync`, or `material.invalid` outside the defined failure
   path.
9. Human acceptance: the creator uses the gun, throws objects, and confirms the
   feel.

## 12. Open decisions

1. Actor grabbing: allow players/NPCs from the start, or props only first?
2. Steel: full deformable mesh now, or elastic + dent decal + no shatter first?
3. Damage coefficients: `kEnergy`, `kMomentum`, `minSpeed`, `minMass`, and the
   per-material hardness values.
4. PvP friendly fire and self-damage from your own thrown object.
5. Whether the gravity gun is a weapon slot item or a separate tool slot.
6. Blackout style: full-screen black or vignette; how much of the screen.
7. Whether camera flinch applies in bodycam/ragdoll modes unchanged.

## 13. Review checklist

- `docs/specs/moving-physical-objects/moving-physical-objects.md` §11-16.
- `docs/specs/vehicles/rocket-league-physics-and-glb.md` (GLB tiers, mass
  overrides).
- `docs/specs/camera/camera.md` (flinch, bodycam, smoothing).
- `docs/specs/weapons/weapons.md`, melee grab input, weapon/tool slots.
- `src/physics/constraints/`, `src/impact/`, `src/network/server-damage.cpp`,
  `src/network/server-physical-contact.cpp`,
  `src/config/material-config.*`, `config/materials.json`,
  `src/terminal/crate-commands.cpp`, `src/terminal/object-commands.cpp`,
  `src/input/input-frame.h`.
- Live visible run only; no headless, no scenario-only proof.

## 14. Migration phases

1. **Phase 0 — data.** Materials + presets + docs; no behavior change.
2. **Phase 1 — grab/hold/release.** Constraint-based hold, terminal commands,
   live visible test; no damage.
3. **Phase 2 — throw + inherited momentum.** Mass-aware throw, camera momentum,
   actor grabbing optional.
4. **Phase 3 — impact damage.** Mass/feature/hardness formula, cooldown,
   knockback, events.
5. **Phase 4 — fracture modes.** Glass/wood/stone/obsidian; steel bend/tear.
6. **Phase 5 — camera flinch.** White flash, blackout, disorientation, recovery,
   config.
7. **Phase 6 — arbitrary GLB.** Reuse tiers, test imported models.

## 15. Decision log

### 2026-12-02 — future feature, spec only

Decision: keep the gravity gun, material presets, impact damage, and camera
flinch as a future spec; do not implement them during the Rocket League physics
proof.
Rationale: the creator wants Rocket League handling fixed and proven first; the
gravity-gun feature depends on the same physical bodies but is a separate
gameplay layer.
Evidence/context: creator direction in chat; `issue-e5a086b0a441`; no live
Rocket League acceptance yet.
Agreed by: creator.

### 2026-12-02 — dedicated tool input

Decision: dedicated weapon/tool; left hold grabs, release drops, right click
throws, camera momentum is inherited.
Rationale: creator's exact requested interaction.
Agreed by: creator.

### 2026-12-02 — steel is bend/tear, not shatter

Decision: steel yields and dents, then tears in large pieces; it never shatters
like glass. The full deformable mesh may land after the elastic/dent slice.
Agreed by: creator; implementation depth open.

### 2026-12-10 — implement now, literal metric interaction, any target, mutual carry, live Luau authoring

Decision: build the whole feature now instead of keeping it as a future draft.
The creator answered the open questions directly:

- grab input is left mouse held while looking at a valid target, with a white
  beam from the object to the hand, an extended hand pose, and a low magical hum;
- mouse wheel changes distance; range is literal metric (0.01 m to 999,999 m,
  default 10 m);
- valid targets are any valid object (parts, actors, ragdolls, dead actors, actor
  parts, dropped tools, projectiles, bullets), through one grabbable contract;
- players and NPCs can both grab each other; two ragdolled actors grabbing each
  other may both fly in arcade mode 1; realistic mode 2 disallows self-lift;
- damage is physical: mass × speed × contact feature (corner > edge > face) ×
  angle, with corner most concentrated and face least;
- script authoring is live (edit `.luau`, read the same `events.jsonl`, edit
  again) and AI agents may drive project/script/UI actions; in-game AI is later.

Rationale: the creator wants the fun interaction and the live authoring loop,
not a further deferred spec. The gravity gun's constraint-based hold and the
physical damage model already exist as owners; this decision changes priority,
not the ownership model.

Evidence/context: `ctx-b2ec594c8a99`, `ctx-e1a26f9a2525`,
`ctx-90dee7515d0a`, `issue-5534074d9309`; implementation is pinned to the
generation that first compiles the new capability and proven with the run
journal. This entry supersedes the 2026-12-02 "future feature, spec only"
entry.

### 2026-12-10 — remaining phases review (presentation, damage A/B, carry)

Decision: the next implementation phases are specified in
`docs/specs/moving-physical-objects/physics-playground-phase-review.md`:
presentation reuses the shared beam primitive and adds one compact replicated
hold record plus hum/impact audio; damage gets a configurable per-mode clamp and
a controlled face/edge/corner A/B; actor carry is spec-first with arcade
mutual-hold composition (mode 1) and realistic break/no-lift (mode 2).

Rationale: the foundation proved part grab/raycast/damage on generation 1176;
the creator asked for the full interaction including beam, carry, and sound,
and for honest state. These phases are design-only until their owners agree and
a build/proof lands.

Context: `ctx-b2ec594c8a99`, `issue-5534074d9309`; foundation proofs
`task-proof-ac5e70370565`, `task-proof-45ae339dcdae`.

### 2026-12-10 — no damage cap; pure physics can one-shot

Decision: remove the maximum damage clamp. Damage is derived only from source
mass, relative speed, contact feature (corner/edge/face), impact angle, and the
mode damage scale. A fast enough heavy corner hit may one-shot. The minimum
speed/mass gate is only to decide whether a contact is a hit; it is not a
damage ceiling. Context `ctx-b2ec594c8a99` (creator: "no cap ... 100% driven
from the physics ... yes u can 1 shot if its fast enough"); issue
`issue-5534074d9309`.

