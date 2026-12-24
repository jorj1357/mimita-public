# Deathball

**Status:** Desired behavior contract for the placeholder implementation.

## Purpose

Deathball is a slow, fading projectile weapon that passes through world
geometry. It is not an exploding rocket.

## Firing and ammunition

- **999 rounds per clip** (`magazine_size: 999` in the per-weapon config).
- **1.0 second fire delay** and **1.0 second reload**.
- One round is still fired per trigger pull; "clip" is a large magazine, not a
  burst.
- Projectile speed is 9 m/s (5x slower than the current rocket launcher speed).
- Projectile lifetime is 10 seconds.
- Use `assets/objects/weapons/mimita-deathball-v.glb`.
- Use the raygun equip, reload, and shoot sounds.

## Movement and wall interaction

- The deathball passes through walls instead of exploding or bouncing.
- While the projectile is intersecting world geometry, its lifetime decays at
  3x the normal rate on that tick.
- World contact does not create an explosion.

## Damage

- There is no explosion.
- On each tick that the ball intersects a player, apply one damage event:
  - near the outer edge of the ball: 1 damage
  - near the center of the ball: 10 damage
  - interpolate between those values by the contact distance
- Knockback is 0.1 per point of damage applied on that tick, pushing outward
  from the victim's origin.
- Damage repeats on later ticks while the ball continues to intersect the
  victim.
- Player/NPC attacks must continue through the shared damage, knockback,
  hit-marker, damage-number, and health-update paths.
- World pass-through and actor contact are independent on the same tick. A ball
  that overlaps world geometry and an actor at the same time must still report
  the actor contact, apply that tick's damage and outward knockback, and also
  apply the world lifetime decay. A world overlap must never mask an actor
  contact.
- The authoritative contact point is the nearest point on the victim's body,
  not the center of the ball, so hit markers, impact effects, and damage numbers
  appear on the victim.

## Presentation

- Every Deathball projectile is rendered as a textured 3D sphere, not a flat
  debug-volume fill or the weapon's launcher model. The sphere uses the
  `assets/textureshq/colorful2.png` surface texture tinted by its friendly or
  enemy color. Its textured surface is visible from both outside and inside.
- A projectile is friendly when its owner is on the local player's team. When
  the match roster does not provide both teams, the local player's own
  projectile is friendly and another player's projectile is hostile.
- Friendly spheres are blue (`0.20, 0.55, 1.00`); hostile spheres are red
  (`1.00, 0.20, 0.16`). The sphere opacity is `0.5` for its full lifetime.
- The same classification, tint, texture, and opacity apply to locally
  predicted and remotely replicated projectiles.

### R-DEATHBALL-PRESENTATION-TEAM-01 - Team-colored translucent sphere

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Deathball local and network projectile presentation | Deathball spec; `src/network/multiplayer-projectiles.cpp`, `src/combat/projectile-render.cpp` | - | 2026-12-24 |

Render each Deathball as a textured sphere using the owner identity and the
local match roster to resolve friendly versus hostile. Friendly is blue,
hostile is red, and the textured surface is double-sided and translucent at
0.5 opacity. Owner-relative classification is the fallback when the local
roster cannot resolve both teams. Do not fade the sphere by projectile age.

Numbers: `projectileVisualFriendlyR`, `projectileVisualFriendlyG`,
`projectileVisualFriendlyB`, `projectileVisualEnemyR`,
`projectileVisualEnemyG`, `projectileVisualEnemyB`, and
`projectileFillAlpha` (`config/weapons/deathball/config.json`).

Good events: `deathball.presentation.resolve` with projectile ID, owner ID,
local team, owner team, resolved relation, texture path, and opacity.
Bad events: `deathball.presentation.resolve` with missing owner identity,
missing texture, incorrect relation/tint, or opacity other than 0.5.
Falsifier: a same-team projectile is red, an enemy projectile is blue, a
textureless sphere is drawn, or a sphere has opacity other than 0.5.

## Scale: configured radius is not world-size proof

The per-weapon config currently sets `projectile_radius` and
`projectileVisualRadius` to 5.0. The engine consumes these as a world-space
radius, so the configured diameter is 10 world units. Do not assume that value
matches what players see.

Before changing target scale, measure and record the real runtime values:

- configured collision radius,
- effective visual radius and rendered diameter,
- player capsule height as the reference,
- local/offline hit radius,
- first expected/actual divergence.

The runner emits `deathball.config.resolve` at publication, and
`deathball.local_scale` on the first local update. If collision and visual
radii disagree, it emits `deathball.scale.first-divergence`. Use the dev loop
and the exact published executable's `events.jsonl`; a log line is not visual
acceptance.

The offline path must use the weapon's projectile radius for contact tests. It
must not keep a separate hardcoded player-sized threshold that disagrees with
the authoritative server.

## Acceptance

Runtime evidence must show 999-round clip behavior, 1.0 second fire delay,
1.0 second reload, slower travel, wall pass-through with faster lifetime decay,
edge/center damage, outward knockback, and the friendly/enemy textured sphere
presentation defined by R-DEATHBALL-PRESENTATION-TEAM-01. Measure the visual and
collision scale before tuning it. Build success alone is not acceptance.


## Decision log

### 2026-12-23 — Use team identity for translucent Deathball spheres

Decision: Replace the cyan age fade and flat debug sphere with a double-sided
textured sphere at 0.5 opacity. Resolve blue friendly and red hostile tint from
the owner and local match roster, with owner-relative fallback when team data
is unavailable.

Rationale: the user requested distinct friendly/enemy colors, a textured 3D
sphere visible from inside and outside, and 0.5 alpha (issue
`issue-8e70cf883b42`, context `ctx-76a6bc71e3ba`). Existing Deathball sphere
rendering bypasses textures and its config fades cyan to dark, so the current
contract cannot produce the requested appearance.

Falsifiable check: a pinned team-match run emits the presentation resolution
event for one friendly and one hostile projectile with their corresponding
blue/red tint, the Deathball texture path, and opacity 0.5; framebuffer review
confirms both sides of the textured sphere are visible.

### 2026-12-06 — Keep Deathball projectile cost as an independent target

Decision: Continue reducing authoritative Deathball projectile simulation CPU
cost as its own measured target, even when NPC, collision, or overall tick-rate
improvements also occur. Preserve actor contact/damage and world pass-through
lifetime behavior while optimizing.

Rationale: the user said “i think we should cut projecitle cost regardless”
(context ctx-416e03b712b1, linked to issue-2be3a893dc5e). In run
20261206_170635, three one-second samples measured projectile phase at about
6.31, 7.28, and 7.71 ms per simulated tick while server tick rate was 46-51 Hz.
These miss the issue's current <=3 ms/tick and >=59 Hz targets. The issue owns
mechanism and proof details; this decision records priority and does not claim
an optimization is complete.

