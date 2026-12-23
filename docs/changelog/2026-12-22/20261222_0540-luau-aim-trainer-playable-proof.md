# Playable Luau-authored Aim Trainer creation (proof slice)

- Task ID: aimtrainer-luau-impl
- Session ID: session-ab870712d61d
- Owner: aim-trainer-luau
- Issue: `issue-b70e4edead79`
- Status: Luau creation implemented and runtime-proven on game DLL generation 1480; Gate 1 passed; Gate 2 human visual/playability review pending and not claimed. No C++ or networking source was changed.

## Summary

Implemented a reusable world-project creation template `aimtrainer` using only existing Luau/creator capabilities:

- `config/world-projects/templates/aimtrainer/scripts/main.luau` owns JSON config parsing/codec, validation, five scenario definitions, beginner/intermediate/advanced presets, target spawning/removal, fixed-tick force-steered movement, reversals/bounds, paired visual/hit volumes, raycast hit classification, semi/automatic fire-rate state, shared-arena per-player stats, acquisition/tracking/reacquisition counters, opt-in adaptive difficulty, session timers, auto-restart, and interaction pads.
- `template.json` supplies the creation-owned mode and script; `map.json` supplies the near-black arena, black floor/ceiling/walls, player spawn, and stairs/platform; `mode.json` supplies the creation-owned `aimtrainer` mode using the existing FFA lifecycle shell with friendly fire disabled.
- New GLB target assets under `assets/objects/things/aimtrainer/` provide white/colour sphere variants and a black paired scoring volume. `assets/textureshq/aimtrainer_black.png` supplies a plain matte-black map material.
- Project files `aim_trainer/config.json` and `aim_trainer/presets.json` are created/read in the creation working directory through `project.file_read`/`project.file_write`. Interaction pads restart, cycle scenario, cycle preset, and save a custom preset config.
- Scenarios: `static_micro_headshots`, `dynamic_headshots`, `reactive_3d_tracking`, `target_switching_360`, `chaos_3d`.

## Confirmed Luau-only limitations

1. Runtime target colour/opacity/material and direct pose setters are not exposed. Appearance uses authored GLB variants and force-steered physical parts.
2. `world.raycast` starts 0.372 m below the local camera (`player.pos + 1.5 m` vs camera `player.pos + 1.872 m`). The script pairs each white visual volume with a black scoring volume offset 0.372 m downward; standing aim aligns, crouch alignment is not compensated.
3. No general replicated HUD/results state or client-to-server UI action is exposed. Results are logged through `aim.stats` and attempted through `ui.announce`; in-game restart/config uses four world-space interaction pads. Native HUD remains.
4. Attack callback state is drained before the script phase, so accepted native shots are detected from `player.weapon_state` magazine decrement. A firing weapon must be equipped; the creation does not own native weapon damage.
5. Tracer/crosshair styling is not server-Luau controllable; tracer config is validated/persisted only. Native weapon visuals remain.
6. Private per-player target sessions are not supported by existing replication; the default is the requested shared arena with individual score records. Adaptive difficulty is aggregate across the shared arena.
7. No humanoid limb/separate body hitbox hierarchy. Capsule/humanoid shapes use a single ellipsoid pair; diameter is bounded to 0.36 m so visual/hit pairs remain physically separated.

Full details and alternatives are in `docs/specs/gamemodes/aim-trainer-luau.md`.

# Decision record

## Change: Deliver a playable proof slice entirely in Luau and report API limits

- Problem and observed evidence: the task requires a playable Aim Trainer without C++/network changes and requires reporting genuine API gaps before expanding scope. The existing `world.raycast` eye-height mismatch, force-only part control, missing replicated HUD/UI action, and missing attack callback visibility prevented a direct 1:1 port of every requested feature.
- Options considered:
  1. Add generic C++ kinematic volumes, raycast binding, HUD replication, and input callback changes - rejected because the user explicitly required Luau-only implementation and a limitation decision before scope expansion.
  2. Build targets/HUD only on the client - rejected because scoring and target presence would not be server-authoritative or multiplayer-safe.
  3. Build a Luau-only proof slice using existing physical parts, magazine-decrement shot detection, paired visual/black scoring volumes, force steering, log stats, native HUD, and interaction pads, and document every gap - chosen.
- Why this option: it delivers a runnable creation without recompiling MiMITA and isolates the exact API limitations for a later human scope decision.
- Falsifiable check: root dev-loop static run `20261222_051352` must show `aim.shot hit=1 region=head` and target replacement with no `luau.script.failed`; run `20261222_051518` must show `aim.session.end`, `aim.stats`, and auto-restart; run `20261222_052152` must show 7 hits, `aim.adaptive` steps, and tracking/reacquisition stats; dynamic/360/chaos runs must initialize targets and move/reverse without script failure.
- Rollback: delete `config/world-projects/templates/aimtrainer/`, the added target GLB/texture assets, the aimtrainer scenario files, and the spec/changelog; no C++ or global behavior was changed except this task's added config was reverted before completion.

## Specification alignment

- Current specification: `docs/specs/gamemodes/aim-trainer-luau.md` (`R-AIMTRAIN-01..05`).
- Follows the shared-authority model for scoring, fixed-tick timing for movement/timers, and creation-owned mode launch. Does not claim the unverified visual/feel items.

## Exact implementation changes

- `config/world-projects/templates/aimtrainer/scripts/main.luau` - server Luau implementation.
- `config/world-projects/templates/aimtrainer/template.json` - creation script/mode manifest.
- `config/world-projects/templates/aimtrainer/map.json` - black arena and stairs map.
- `config/world-projects/templates/aimtrainer/mode.json` - creation-owned `aimtrainer` mode.
- `assets/objects/things/aimtrainer/target_{white,red,green,blue,yellow,orange,black}.glb` - target visual and scoring volumes.
- `assets/textureshq/aimtrainer_black.png` - matte-black material texture.
- `docs/specs/gamemodes/aim-trainer-luau.md` - contract, reuse map, limitations, proof ledger.
- `devscripts/scenarios/aimtrainer_e2e_v1.json`, `aimtrainer_session_end_v1.json`, `aimtrainer_adaptive_v1.json`, `aimtrainer_project_run_v1.json`, plus helper create/probe scenarios used during iteration.

## Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/world-projects/templates/aimtrainer/*` | absent | creation template | editable Luau mode/map/config | remove directory |
| `assets/objects/things/aimtrainer/*` | absent | target GLBs | visual/scoring volume pairs | remove directory |
| `assets/textureshq/aimtrainer_black.png` | absent | black texture | matte-black map blocks | remove file |
| `docs/specs/gamemodes/aim-trainer-luau.md` | absent | spec and limits | durable behavior/proof record | remove file |
| `devscripts/scenarios/aimtrainer_*.json` | absent | root dev-loop proof scenarios | reproducible runtime evidence | remove files |
| `config/weaponsets.json`, temporary test weapon | briefly touched during iteration | restored/removed | no longer used | already reverted |

## Validation and runtime evidence

- Source/config: Luau only; no C++ compile or build request was required for this task. Root dev-loop ran the current published build generation 1480, DLL SHA-256 `ca432c45fd63f330d0d9537c8cf97191c0ef7d4fd1554549854827927c50b965`.
- Static e2e: scenario `aimtrainer_e2e2_v1` run `20261222_051352` **PASS 9/9**; client journal `logs/2026-12-22/20261222_051352/client-01/events.jsonl`; observed `aim.session.start ... duration_s=60.0`, `aim.input.attack ... weapon_shot=true`, `aim.shot player=1 target=1 region=head hit=1 shot=1 hits=1 acc=1.000`, then target 2 spawn; screenshots `4130-aimtrainer_before_shot.png`, `4680-aimtrainer_after_shot.png`.
- Short session/results/restart: run `20261222_051518` **PASS 6/6**; observed duration 10.0s, `aim.session.end`, `aim.stats player=1 ... shots=1 hits=1 accuracy=1.000 headshots=1 eliminations=1 tracking_pct=0.023 acquisitions=1 acquisition_avg_ms=466.7 ... duration_s=10.0`, then target respawn and serial-2 `aim.session.start`; no Luau failure.
- Adaptive tracking: run `20261222_052152` **PASS 4/4**; 7 shots/7 hits, `aim.adaptive avg=1.000 old=1.000 new=1.080`, then `old=1.080 new=1.160`; `aim.stats ... tracking_pct=0.312 ... acquisition_avg_ms=19016.7 ... difficulty=1.160 duration_s=30.0`.
- Dynamic: run `20261222_045428`; target pair spawned, reversals logged every ~63 ticks, crouch/strafe positions changed, no script failure.
- Reactive 3D tracking: run `20261222_045631` **PASS 7/7**; X/Y/Z target motion and reversals logged.
- 360 target switching: run `20261222_045954` **PASS 7/7**; 4 target pairs spawned independently and reversed.
- Chaos 3D: run `20261222_050051` **PASS 7/7**; 5 target pairs spawned independently in all-axis motion.
- Issue coordinator: Gate 1 `level1` milestone `milestone-ae6750538b4e` with runtime evidence `evidence-6c6b1384624d` and regression attempt `1971`; technical review finding `finding-9045474f321e`. Gate 2 remains pending.

## Not verified / remaining gaps

Stair traversal and slide behavior, custom visible HUD/results screen, exact alignment while crouched, native weapon damage/tracer suppression, crosshair colour, multi-client per-player score display, explicit leave cleanup, long-duration memory soak, and human visual feel/playability were not verified. Gate 2 human review is intentionally left open.
