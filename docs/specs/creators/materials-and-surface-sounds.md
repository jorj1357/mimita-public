// 2026-11-29
/* purpose
* define one material and surface model shared by blocks, GLB parts, avatars,
* and weapons: base color, ordered texture overlay layers, UV scale/rotation,
* and the surface identity used for footsteps and impact sounds
* let creators edit these values live in the game and persist them in the world
* project or the owning asset definition
* this file DOES NOT define texture painting, a shader language, or new render
* algorithms; it binds authored data to the existing texture/render owners
* this file DOES NOT own weapon damage, hitboxes, or NPC movement
*/

# Materials, per-part color, and surface sounds

**Status:** Desired behavior contract.

## Audience and authority

This specification is for map/material, avatar, weapon-render, audio, editor,
and asset-loading owners. It supplements
[map editor](../entity-editor/entity-editor.md),
[avatar editor](../avatar/avatar-editor.md),
[weapons](../weapons/weapons.md),
[effects](../effects/effects.md), and
[world projects](../world-projects/world-projects.md).

The material registry owns material identity and appearance data. The surface
registry owns the physical surface identity and its sound set. Block and GLB
render owners consume the same material identity, so a creator can apply the
same material to either. The audio owner plays sounds; this spec only selects
which surface sound set applies.

## Evidence contract

Bounded events only (edge/1 Hz), common envelope.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `material.assigned` | assignment changes | `target_kind`, `target_id`, `material_id`, `previous_id`, `revision` | explicit, revisioned assignment |
| `material.reloaded` | set reloaded/applied | `material_id`, `revision`, `base_rgba`, `layer_count`, `layers_hash`, `surface`, `valid` | the exact base channels and resolved overlay revision used by the game |
| `material.uv.applied` | UV transform resolved | `material_id`, `scale`, `rotation_deg`, `offset`, `target_kind` | UV is per assignment and rendered |
| `surface.sound.played` | footstep/impact sound chosen | `actor_id`, `surface`, `event` (`walk`/`land`/`impact`), `asset_id`, `revision` | one surface → one sound set |
| `surface.set.resolved` | surface set resolved for a surface | `surface`, `set_id`, `event_count`, `revision` | deterministic set identity |
| `surface.fallback.used` | unmapped surface falls back | `surface`, `default_set`, `object`, `once` | the fallback is reported, not silent |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `material.rejected` | invalid field/target | `material_id`/`target_id`, `field`, `reason`, `previous_revision` | last valid value stays |
| `material.asset.missing` | texture/layer asset absent | `material_id`, `reference`, `fallback` | authored appearance is incomplete |
| `material.resolve.over_budget` | per-tick resolution too slow | `ms`, `budget_ms`, `material_id` | caching/tick discipline broke |
| `surface.sound.missing` | surface maps to no asset | `surface`, `event`, `set_id` | audio fallback must be visible |
| `surface.second_source` | a second footstep source tries to play | `surface`, `sources` | **must never fire**: one owner |
| `material.collision_changed` | appearance edit changed collision/damage | `material_id`, `field`, `before`, `after` | **must never fire** |

### Accuracy indicators

- A block face and a GLB part assigned the same material resolve identical
  `material_id`, layers, UV, and surface in one run.
- Layer order and values round-trip exactly after save/reload.
- Base and overlay RGBA channels round-trip as exact integers from 0 through
  255; the resolved layer hash and base RGBA in `material.reloaded` match the
  saved revision.
- Footstep selection latency is within the same tick as the ground contact; no
  duplicate sound per contact edge.
- Resolve cache hit rate sampled 1 Hz; zero JSON/image reopen per draw or tick.
- Texture upload time stays within the editor budget and off the fixed tick.

## Model

A **Surface** is a stable id such as `wood`, `metal`, `ice`, `plastic`, `dirt`,
or `stone`. It owns an ordered impact/footstep sound set and optional physical
presentation hints (not collision physics). Surface identity comes from the
material, never from parsing an asset filename at runtime.

A **Material** is a stable id with:

- an exact 8-bit sRGB base color `(R, G, B, A)`, where every channel is an
  integer from 0 through 255; `A=255` is fully opaque and `A=0` is fully
  transparent;
- zero or more ordered **layers**, each an image asset with blend mode, tint,
  and alpha;
- UV **scale** and **rotation**;
- one **surface** id;
- optional emissive or tint animation for effects;
- an optional asset root-relative texture path.

A material is defined in `config/materials.json` (shipped defaults) or in the
owning world project (overrides). That file today stores destruction properties
(`density`, `strength`, `cutResistance`, …) by material id; appearance data is an
`appearance` object per material id and MUST NOT change those destruction
fields. Texture image import, per-face assignment, and UV authoring are owned by
[the model and texture editor](../creators/model-and-texture-editor.md); this
spec owns the material/layer/surface identity they assign to. A block face or a
GLB part stores a material id. Solid color is the degenerate material with a base
color and no layers. A GLB part and a block face with the same material render
identically, including UV scale and rotation.

The in-game material controls expose both a color picker and numeric RGBA
fields. Numeric input such as `(255, 0, 0, 255)` remains that exact authored
value through save/reload; renderer color management may change its displayed
appearance but MUST NOT rewrite the stored channels. An overlay has its own
RGBA tint and alpha, and ordered layers composite over the base color using the
declared blend mode.

An action phase may reference an optional **phase tint** (for example a red
right arm during the `active` phase). The tint is authored on the action as a
material/color reference and resolved by the render owner; it is not a
renderer-only special case and never changes damage. The same reference works
for player weapons, NPC claws, and monster attacks.

## Invariants

- Blocks and GLB parts MUST use the same material registry and the same
  material-assignment model. There MUST NOT be a block-only material path.
- A material MUST name exactly one surface. A surface MUST resolve to exactly
  one sound set; there MUST NOT be two competing footstep sources.
- A solid color MUST be expressible as a material with no layers, not as a
  separate color-only field that can drift from the texture path.
- Base-color and overlay RGBA channels MUST be integers in `[0,255]` in the
  project document and round-trip exactly. Out-of-range or fractional numeric
  input MUST be rejected with `material.rejected` and leave the last valid
  revision active.
- Layer order MUST be deterministic and persisted; adding a layer MUST preserve
  existing layers and values.
- UV scale and rotation MUST be stored per material assignment and MUST NOT
  rewrite the source asset's UVs.
- An unknown material or surface id MUST produce a field-level validation error
  and keep the last valid assignment; it MUST NOT silently substitute a
  different texture as if the authored one loaded.
- A missing optional texture MAY fall back to the base color with a warning; the
  failure MUST be reported against the owning object.
- Material edits MUST NOT change collision geometry, damage, or movement.
- Material application MUST NOT run file decoding on the fixed 60 Hz simulation
  tick.
- Diagnostic logs MUST NOT include secrets; material events carry ids, paths,
  and revisions only.

## Behavior

### Assignment

The Map Editor material picker lists every available material alphabetically
and assigns it to the selected block face or GLB part. The same picker and the
same validation apply when a node of an imported GLB is selected. A part shows
its current material, base color, layers, UV scale, and surface. Selecting the
node exposes the full property set (position, rotation, scale, material,
collision, visibility) exactly as blocks do.

The Avatar Editor uses the same material identity for per-part body color and
overlays. A per-part solid color is a layer-free material bound to that part.

### Live edit

A valid edit is applied at a safe boundary and reports the new revision. A local
test applies through the local authoritative runtime; a shared session applies
through the server and replicates the assignment revision. A client that joins
later resolves the current revision before presenting the world.

A material set reload replaces appearance only; it MUST NOT force a level
geometry rebuild for unedited objects.

### Surface sounds

The footstep owner queries the surface under the foot or supporting triangle
and selects that surface's sound set. Players and NPCs share the query and the
selection. Weapon and projectile impacts query the surface at the contact point
and use the same surface sound set for that surface's impact group. A surface
without a mapped set falls back to the default set and reports a warning once,
not per step.

Optional layering over the default walk sound is allowed and MUST be authored,
not hardcoded.

## Events and commands

- `material_apply <target> <material_id>` — assign a material to a block face,
  GLB part, avatar part, or weapon part.
- `material_set <material_id> <field> <value>` — edit a material.
- `material_layer_add|move|remove <material_id> ...` — edit ordered layers.
- `material_save` — persist the working revision.
- `material_show <target|material_id>` — report resolved values and surface.
- `surface_show <surface>` / `surface_play <surface> <event>` — inspect and
  audition a surface sound set.

Structured events:

- `material.assigned` — target kind/id, material id, previous id, revision.
- `material.reloaded` — material id, revision, layer count, surface, valid.
- `material.rejected` — material id, field, reason, previous revision.
- `surface.sound.played` — actor id, surface, event (`walk`, `land`, `impact`),
  asset id, revision.
- `material.asset.missing` — material id, reference, fallback used.

## Performance and resource rules

- Material resolution MUST be cached by material id and revision; render code
  MUST NOT re-parse JSON or reopen images per draw or per tick.
- Layer count per material is bounded by a documented limit; exceeding it is a
  validation error, not an unbounded draw cost.
- Footstep surface queries MUST reuse the existing ground/contact query and
  MUST NOT add per-step allocation or a second collision query.
- Texture upload for a live edit is off the fixed tick and outside the render
  stall budget.

## Migration

1. Add `config/materials.json` and the surface-to-sound mapping.
2. Route block rendering and the material picker through it.
3. Route GLB part material selection and per-part color through the same ids.
4. Add layered materials and UV scale/rotation.
5. Add the shared surface footstep/impact query.

## Acceptance

- Assign a wood material (brown base plus wood overlay, rotated UV) to a block
  and to a GLB part; save, reopen, and confirm both look and resolve the same
  material id.
- Walk on the wooden block and observe the wood footstep set; walk on an
  unmapped surface and observe the default set with one warning.
- Add a second overlay layer and reorder it; confirm the visible result and the
  persisted order change, and that existing values are preserved.
- Enter `(255, 0, 0, 255)`, `(123, 123, 123, 255)`, `(10, 10, 10, 255)`, and
  `(0, 255, 0, 255)` as solid RGBA values on separate primitives; verify exact
  stored channels after save/reload. Add a translucent image/material overlay
  and verify its tint, alpha, order, and visible composite without changing the
  base-color record.
- Submit an unknown material id and confirm a rejection event with the previous
  assignment still active.
- Confirm a material edit does not change collision or damage in the same run.
- Human visual acceptance of the look is reported separately.

## Non-goals

This spec does not define texture painting, procedural texture generation, a
custom shader language, or per-texel authoring. It does not own weapon damage
values, hitbox timing, or NPC movement. It does not replace the existing
collision material/physics owner.

## Decision log

- 2026-11-29 — Appearance materials share the existing material id namespace and
  live in an `appearance` object in `config/materials.json`; destruction fields
  stay owned by the destructible-world spec. Rationale: one identity for block,
  GLB, avatar, and weapon appearance without a second material id space.
  Context `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
- 2026-11-29 — Texture import, per-face assignment, and UV authoring move to
  `creators/model-and-texture-editor.md`; materials owns the identity/layers/
  surface those assignments target. Rationale: one owner per concern, no
  duplicate picker. Persistence: layers and UV values are authored per
  assignment and never rewritten into the source asset.
- 2026-12-14 — base colors and overlay tints use exact 8-bit sRGB RGBA channels
  with separate persisted alpha. Rationale: creators need predictable pure
  colors on primitives before layering textures/materials. Evidence/context:
  `issue-f671d8d149fd`.

## Placeholder walking sounds (2026-12-20)

Issue `issue-1fde7fee00b1` requests these temporary surface sound assignments.
Grass uses `assets/sound/surfaces/grass.mp3`, metal and steel use
`assets/sound/surfaces/metal.mp3`, and wood and plastic use
`assets/sound/surfaces/woodplastic.mp3`. Use explicit surface assignments in
the material data. The audio owner plays the selected asset for the actual
supporting surface. Keep the generic sound as a bounded fallback for unknown
surfaces. Verify local, remote and NPC steps, with one sound per step.

The files are staged for integration. Runtime selection remains unproven.
The user supplied these files from a local material collision sounds folder.
Review asset distribution rights before shipping the placeholders.

### Material physical properties and shared walk selector (2026-12-20)

`config/materials.json` entries now own `density`, optional explicit `mass`,
`friction`, `restitution`, `surface` and `walk_sound`. `default`, `wood`,
`steel`, `concrete`, `foundation`, `grass`, `plastic` and `metal` entries exist.
Authored blocks carry per-object overrides and persist them under the existing
blocks array. The shared `playSurfaceFootstep` owner resolves the supporting
block/material at the foot and is called by local player and remote/NPC
interpolation footsteps; it emits `surface.sound.played` once per step with the
selected asset and falls back to the generic walk set when unmapped. Decision
log: keep the placeholder filenames and configurable surface mapping rather
than hardcoding audio playback in each actor path. Falsifier: two actor paths
emit different assets for the same supporting surface or one contact edge plays
two footsteps. Human audible acceptance remains open.
