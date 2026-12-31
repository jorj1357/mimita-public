# Luau Aim Trainer creation

Status: **implemented proof slice** (2026-12-22), Gate 1 runtime evidence recorded in `issue-b70e4edead79`; Gate 2 human visual/playability review pending.
Owner: creation script + existing world-project store, physical entity owner, raycast owner, UI/weapon input owners.
Issue: `issue-b70e4edead79`.

## Purpose

Provide a playable, creator-editable Aim Trainer as a Luau-authored world-project creation that runs through the existing creation-owned mode and Play Test workflow. No C++ or networking change was made. The creation is shared-arena: all players see the same targets and each player has an independent score record.

## Existing owners and reuse

| Responsibility | Existing owner reused |
|---|---|
| Creation files, map, mode | `config/world-projects/templates/aimtrainer/*`, `creator_template`, `MapEditor::playTest` |
| Target parts and replication | `entity.spawn_part`, `entity.remove_part`, existing `PhysicalEntity` replication |
| Target motion | `part.apply_force`, `part.get_state` fixed-tick force control |
| Aim / hitscan | `world.raycast` camera-eye/forward query; no new combat path |
| Fire input | normal client weapon attack -> server magazine decrement read through `player.weapon_state` |
| Session input/state | `on_tick`, `player.input`, `world.find_actors`, `actor.get_state` |
| Persistence | `project.file_read`, `project.file_write` in the project working directory |
| Environment | `environment.set` plus authored black map blocks |
| Config/interaction pads | `interaction.add`, `interaction.on_activate` |

## Rules

### R-AIMTRAIN-01 — Shared arena, individual scores

One server owns one target set and session clock. Every player has an independent record for shots, hits, misses, accuracy, headshots, eliminations, tracking, acquisition, and reacquisition. One accepted shot decrements one magazine signal and produces at most one score event. One-shot target elimination removes the shared target and creates its replacement once.

### R-AIMTRAIN-02 — Six scenarios

`precision_wall`, `static_micro_headshots`, `dynamic_headshots`, `reactive_3d_tracking`, `target_switching_360`, and `chaos_3d` are scenario definitions in the same Luau file. Every parameter is in the project config; the script validates and rejects malformed or out-of-range values and retains a default instead of crashing.

Presets `beginner`, `intermediate`, and `advanced` scale size, speed, acceleration, and direction-change interval. Fixed difficulty is the default. Adaptive difficulty is opt-in and uses a shot window, high/low thresholds with hysteresis, a minimum interval, a step, and clamps.

### R-AIMTRAIN-03 — Continuous tick-based simulation

All timers, cooldowns, movement, target reversals, session duration, and results restart are computed on fixed 60 Hz ticks. Targets move continuously through force-controlled physical parts; they are never respawned per frame to fake motion. Reversals are logged and drive the reacquisition window.

### R-AIMTRAIN-04 — Statistics

Clicking and tracking are separate. Shots/hits/misses/accuracy measure trigger events. Tracking percentage is `on_target_ticks / eligible_ticks` over all active session ticks, independent of firing. Acquisition is spawn-to-first-valid-hit; reacquisition is the first on-target tick after a sign reversal. Failed reacquisition before another reversal/removal is counted separately as `reacq_failed`. Every session end writes one `aim.stats` line.

### R-AIMTRAIN-05 — Editable files and cleanup

Decision log 2026-12-29, user context user-20261229-1740-aimtrainer-settings.
Expose the working trainer's settings through an always-available client screen
button while its world server is running. The server validates requests and
owns shared target settings. Reuse the Luau GUI and session request APIs so
creators can edit the menu and rules live. Keep Play Test available for starting
a session; saving an active world's script should reload it. Public hosting
uses the existing creation hosting flow. The existing interaction pads remain
available. Verify with `gui.button.clicked`, server settings application and
`luau.script.reloaded` on the running project, followed by a second-client
join for public hosting.

Decision log 2026-12-29, user context `user-20261229-ideal-aimtrainer`.
The creator hosts from My Creations using Host Public. The first player joining
an idle shared arena starts a randomly selected practice mode. Include Precision
Wall with six moving targets, tracking, headshot and the other existing modes.
The menu lists modes and settings and applies the selected mode through the
server. Record clicks, accuracy and the mean time between eliminations.
Later joiners share the active arena under the existing shared-arena rule.
Public discovery should let players select a listed server without typing a
room code. Private per-player modes remain covered by the multiplayer spec.

Scripts and mode come from the creation template; `aim_trainer/config.json` and `aim_trainer/presets.json` are created in the project working directory and persist. Four interaction pads near spawn restart the session, cycle scenario, cycle preset, or save a custom preset. Session restart removes all target parts before replacing them, and the Luau host owns leftover part cleanup on script stop.

## Confirmed API limitations and current Luau workarounds

1. **Visual target styling/opacity is not exposed at runtime.** Target appearance uses authored GLB variants (`target_white`, `target_red`, ...); arbitrary hex colors, material changes, and opacity are not live-editable. `target_white_soft.glb` is not used by presets.
2. **No direct pose set or collision filter for target parts.** Targets are force-steered physical parts. A safe default diameter range of 0.06–0.36 m keeps each visual/hit pair separated. Shape `sphere` is a round volume; `capsule`/`humanoid` is an ellipsoid variant, not a multi-limb humanoid skeleton. Separate head/body hitboxes per humanoid are not provided.
3. **`world.raycast` eye origin is 1.5 m while the local camera is at 1.872 m.** The same view direction lands about 0.372 m below the camera aim point at the target plane. The creation spawns a black paired hit volume 0.372 m below each white visual volume and maps only that lower part as scoring. Standing aim aligns; crouched/local camera height changes are not compensated and remain an API limitation.
4. **The client settings menu and score HUD use Luau GUI and session requests.** Shared changes require the host. The server returns individual score data to the requesting player. The world-space interaction pads remain available.
5. **No Luau shot callback reliably sees network attack edges in the script phase.** The script detects accepted native shots by polling `player.weapon_state` magazine decrement. A firing weapon must therefore be equipped. The creation's mode uses weapon set 38 and the script does not remove native weapon damage; shared friendly fire is disabled by mode policy. The test scenario equips `ffatest_rifle` through `equipweapon`.
6. **Tracer and crosshair styling are not exposed to server Luau.** Tracer config is validated and persisted but currently presentation-only/off; custom crosshair color is not implemented. Native weapon tracers/effects remain.
7. **Adaptive difficulty is shared-arena aggregate**, not per-player private difficulty, because targets are shared. Per-player adaptive sizing would require private target instances that the current replication path does not provide.
8. **`player.grant_weapon`/`equip_weapon` server grants did not update the test client's local equipped weapon.** The creation therefore relies on normal client loadout/equip input rather than script-granted local weapons. This is the main input-integration caveat.

## Proof events (Luau log messages)

| Message prefix | Meaning |
|---|---|
| `aim.session.start` | scenario, preset, serial, tick duration, difficulty, count |
| `aim.target.spawn` / `aim.target.reversal` | target identity, parts, position, direction reversal |
| `aim.pose.target` / `aim.pose.player` | 1 Hz sampled physical pose and player position |
| `aim.input.attack` | accepted weapon-shot signal and firing readiness |
| `aim.shot` | hit/miss with target, region, cumulative stats |
| `aim.adaptive` | aggregate accuracy and old/new difficulty |
| `aim.session.end` / `aim.stats` | summary metrics and duration at end |
| `aim.config.invalid` | rejected persisted config, defaults retained |

## Runtime evidence

Gate 1 passed on game DLL generation 1480 (`ca432c45fd63f330d0d9537c8cf97191c0ef7d4fd1554549854827927c50b965`). Pinned root dev-loop runs:

- Static e2e: run `20261222_051352` PASS 9/9; `aim.shot ... region=head hit=1`, one target replaced, no `luau.script.failed`. Screenshots: `logs/2026-12-22/20261222_051352/client-01/screenshots/*aimtrainer_before_shot.png` and `*aimtrainer_after_shot.png`.
- Short session and results/restart: run `20261222_051518` PASS 6/6; duration 10s, `aim.session.end`, `aim.stats ... shots=1 hits=1 accuracy=1.000 acquisition_avg_ms=466.7`, immediate serial-2 restart.
- Adaptive tracking: run `20261222_052152` PASS 4/4; 7 shots/7 hits, `aim.adaptive` 1.000->1.080->1.160, `tracking_pct=0.312`, acquisition 19016.7ms in the stationary tracking test.
- Dynamic headshots: run `20261222_045428` initialized target pair, strafe/crouch/reversals and no script failure.
- Reactive 3D tracking: run `20261222_045631` PASS with X/Y/Z movement and reversals.
- 360 target switching: run `20261222_045954` PASS with four independently moving targets.
- Chaos 3D: run `20261222_050051` PASS with five independently moving targets.

Four project-scenario runs used temporary projects under the user's `WorldProjects` directory and persisted `aim_trainer/config.json`; they are evidence runs, not checked-in user projects. Stair traversal, visible custom HUD/results, exact visual/hit alignment while crouching, multiplayer per-score display isolation, crosshair/tracer appearance, and long-duration memory soak were not verified and remain open Gate 2/engineering follow-ups.
