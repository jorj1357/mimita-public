# Metric unit audit — first pass (2026-12-10)

Status: audit report. No config value was changed. This is the phase-5 evidence
pass; each owner confirms or converts its own fields.

## Method

- Walked every `config/**/*.json` file.
- Flagged numeric keys whose name contains `cm`, `centimet`, `feet`, `foot`,
  `inch`, `percent`, `pct`, excluding keys already named `_m`, `_mps`, `_kg`,
  `_s`, `Meters`, `_meters`, `Seconds`, `seconds`.
- A hit is a *unit-risk candidate*, not a defect. Percent/ratio and UI-layout
  fields are expected to stay percentages or pixels.
- Checked metric anchors against the physics owners.

## Result

- 37 candidate keys in 5 files. None is a length in centimeters, feet, or
  inches. All are ratios/percentages or UI layout values:
  - `config/melee.json` force percentages (`percent` = normalized melee force).
  - `config/networking/presets/default.json` packet loss/reorder percentages.
  - `config/weapons/captain_falcon_moveset/config.json` melee damage
    percentages.
  - `config/size_scaling.json` audio volume/pitch exponents.
  - `config/dev-loop/dashboard-resource-policy.json` whole-host CPU percent.
- No silent cm/feet/inch field was found in this pass.

## Metric anchors confirmed by reading the owning code/config

| Value | Evidence |
|---|---|
| Player capsule 1.8 m | `src/physics/movement/actor-triangle-solver.cpp` boxes 0.7 × 1.8 |
| Gravity m/s² | `src/physics/movement/physics-gravity.cpp` uses `PHYS.gravity` |
| Starter floor 60 × 60 × 0.5 m | `src/mapeditor/map-editor-projects.cpp` `starterMapJson` |
| Material density kg/m³ | `config/materials.json` wood 700, concrete 2400, steel 7800 |
| Melee distances in meters | `config/melee.json` `distance_m` |
| NPC distances in meters | `config/npc-difficulty.json` `*_m`, `*Meters` |
| Grab range literal 0.01–999,999 m | `src/luau/luau-script-host.cpp` clamp |

## Remaining ambiguity (owner confirmation, not a blind rewrite)

- Bare `height`, `radius`, `distance`, `size`, `speed` in UI/config may be
  world meters or UI pixels/normalized units. Examples: `config/mapeditor.json`
  `row_height 26` and `config/main_menu_character_preview.json` `height 700`
  are UI layout, not world length. Do not convert these.
- `config/collision-lod.json` `renderLod.distance 60` reads as meters but needs
  the renderer owner to confirm.
- New fields and events must use `_m`, `_mps`, `_kg`, `_s`; the new physics
  events already do (`mass_kg`, `speed_mps`, `distance_m`, `angle`).
- A per-owner conversion table is in
  [`metric-units.md`](metric-units.md#audit-list-first-pass-2026-12-10-review).

## Acceptance for phase 5

- [x] No silent cm/feet/inch fields found in the first config pass.
- [x] Metric anchors confirmed for physics, materials, starter floor, grab.
- [ ] Each remaining bare-name field is confirmed by its owner (or documented
  as UI/normalized).
- [ ] A sample event per converted unit appears in `events.jsonl` (new physics
  fields already satisfied).
- [ ] No field is interpreted in two unit systems.
