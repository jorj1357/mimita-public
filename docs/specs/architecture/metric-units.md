# Metric units for MiMITA

Status: ACTIVE policy (2026-12-10). Owner: shared architecture; per-owner
conversion work is tracked in each feature spec/issue.
Context: creator decision `ctx-b2ec594c8a99` (literal 0.01 m to 999,999 m grab
range; "the entire engine should use IRL metric units for everything").

## 1. Canonical units

| Quantity | Unit | Suffix in new names |
|---|---|---|
| Length / position / distance | meter | `_m` |
| Speed / velocity | meters per second | `_mps` |
| Acceleration | meters per second squared | `_mps2` |
| Mass | kilogram | `_kg` |
| Time | second (ticks only at the fixed boundary) | `_s` |
| Force | newton | `_n` |
| Energy | joule | `_j` |
| Angle | radian in math; degree only in UI labels | `_rad` / `_deg` |

## 2. Boundary rules

- Config files are authored in canonical units unless the field is explicitly
  named as a legacy/display unit (`*_deg`, `*_percent`).
- A legacy cm/feet/percent field is converted exactly once, at the owner that
  reads it, and the conversion and factor are recorded in a comment and the
  owning spec. Do not convert in two places.
- Events and logs use canonical units in the field name (`distance_m`,
  `speed_mps`, `mass_kg`, `force_n`). Keep old field names only while an
  existing consumer is migrated; add the canonical field at the same time.
- UI displays canonical values with the unit label; no hidden scaling.
- Network payloads may keep compact integer forms for bandwidth, but the
  receive owner converts to canonical units before gameplay.

## 3. Literal creator values

- Grab reach: default 10 m, minimum 0.01 m, maximum 999,999 m. These are
  configuration values, not implementation clamps; a mode may lower the maximum
  only with a recorded reason and a `range_clamped` event.
- Physical damage inputs are `mass_kg`, `speed_mps`, `angle`, contact feature.
- Tick rates stay 60 Hz authoritatively; seconds are the authoring unit and are
  converted to ticks at the boundary.

## 4. Precision and performance

- `float` at 999,999 m has roughly 0.06 m spacing; do not promise sub-centimeter
  attachment at that distance.
- Long-range queries must use the shared broadphase/segment path and a bounded
  step count; no per-frame whole-world scan and no per-query allocation.
- Large-authority distances are for selection/tools, not for simulating every
  object at full precision.

## 5. Audit and acceptance

- [ ] Enumerate fields whose name or value implies cm/feet/percent; convert or
  document each.
- [ ] Add canonical suffixes to new fields and events.
- [ ] Golden checks: player height 1.8 m, gravity 9.81 m/s^2, starter floor
  60 x 60 m, grab range 0.01/10/999,999 m, part size in meters.
- [ ] A single event sample proves each converted unit in `events.jsonl`.
- [ ] No field is silently interpreted in two unit systems.

### Audit list (first pass, 2026-12-10 review)

| Area | Files/configs to audit | Unit risk |
|---|---|---|
| Map/entity sizes | `config/maps/*.json`, map editor entity size | cm vs m in authored sizes |
| Movement | `config/movement/*.json`, `src/physics/movement` | speed/jump/gravity |
| Camera | `config/cameras/*.json`, `src/camera*` | distances, offsets |
| Vehicles | `config/vehicles/*.json`, `src/vehicles` | dimensions, speed, boost |
| Ragdoll | `config/ragdoll.json`, `src/ragdoll` | mass, grab proximity |
| Weapons | `config/weapons/*.json`, `src/combat` | range, impulse, hitbox |
| Effects/audio | `config/effects/*.json`, `src/effects`, `src/audio` | sizes, lifetimes, falloff |
| Grab/carry | this program | literal 0.01–999,999 m, mass, force |
| Events | `events.jsonl` field names | `_m`, `_mps`, `_kg`, `_s` |

Each row lands as a per-owner conversion or a recorded exception with an owner
and reason. The full phase review is in
[`docs/specs/moving-physical-objects/physics-playground-phase-review.md`](../moving-physical-objects/physics-playground-phase-review.md).

## 6. Decision log

### 2026-12-10 — metric is the engine unit

Decision: meters, m/s, m/s^2, kg, seconds, newtons, joules; degrees only in UI.
Rationale: the creator wants real-world intuition and literal ranges, and the
physics core already reads as metric (1.8 m capsule, gravity, 60 m starter
floor). Conversion happens at the owner boundary, not in gameplay code.
Context: `ctx-b2ec594c8a99`; see also `docs/specs/moving-physical-objects/`.
