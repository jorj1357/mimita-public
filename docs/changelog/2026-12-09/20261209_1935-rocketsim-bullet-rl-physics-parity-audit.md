# 2026-12-09 RocketSim/Bullet Rocket League physics parity audit

## Task

- Task ID: codex-rl-parity-audit-20261209
- Session ID: session-1534513be97e
- Status: completed, read-only audit and issue routing
- Scope: compare MiMITA Rocket League contact/vehicle/ball path with RocketSim and Bullet; inspect the available live journal; preserve the future gravity-gun idea in workflow tracking.
- No code, config, or spec behavior changed.

## Source comparison

- `src/physics/physical-entity.cpp` already has accumulated sequential impulses, 8 solver iterations, two-axis Coulomb friction, and a quantized per-entity/triangle/body-local contact impulse cache. Cached impulses warm-start the next tick and entries older than two ticks are pruned. So the system is not missing all Bullet-style warm starting.
- `src/vehicles/vehicle-system.cpp` has a separate custom wheel-suspension path. Explicit differences include three contact rays across wheel width; a 0.20 m extended ray reach for non-upright wall/ceiling states; and two swept previous-pose samples when a wheel was grounded. These may solve real geometry/seam issues, but need a measured comparison before being called defects.
- Other RL-specific intervention points: an input-gated wall-drive assist maintains at least 10 m/s tangent speed; `containArenaVehicle` projects escaped cars into field/goal bounds and clips velocity. Both can mask a collision failure and should be attributed in evidence.
- MiMITA's checked-in `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md` is a draft; `external/rocketsim` pins a reference commit but the external source checkout is not present in this workspace. The comparison therefore uses MiMITA source, the checked-in parity notes, and public upstream source; exact pinned RocketSim/Bullet source parity remains unverified.
- Public RocketSim source shows two-phase vehicle wheel updates and ground state based on three or more wheel contacts. Bullet's public raycast vehicle uses wheel hardpoint rays, and its sequential impulse solver supports cached warm-start impulses. Citations are in the response.

## Historical runtime evidence

- Run: `20261209_184824_01`
- Build: `2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610`
- RL journal interval: through `2026-12-09T19:16:10Z`; later run metadata changed to RPG.
- Journal root: `logs/2026-12-09/20261209_184824_01/` (`client-01/events*.jsonl`, `server-01/events*.jsonl`).
- `arena.ball.soft_correct`: 3,524 rows; error p50 0.0545 m, p95 0.2049 m, max 1.3317 m; 149 errors exceeded 0.25 m and five visible steps exceeded 0.25 m. This crosses the current spec threshold outside an attributed reset/goal path; exact causes were not established in this audit.
- `vehicle.landing`: client/server 171/170; wheel-first 136/135 and chassis-first 35/35. `vehicle.physics.bounce_detected`: 48/46; samples exceed the spec's 0.05 m/s limit. These totals need correlation by vehicle/tick and landing orientation before identifying a first bad physics owner.
- `vehicle.stick`: client/server 401/399 and all rows report `source=wheel`, a useful positive control.
- `vehicle.special_case`: zero rows despite explicit assist/reach/sweep/containment paths. This is an observability gap to resolve in the next pinned trial.
- `evidence-watch list --json` returned no current processes. A historical run manifest later switched to RPG, so this is journal evidence, not a live-session proof or human acceptance.

## Next proof

Run one pinned RL free-play session and add bounded, owner-level event attribution for ball correction cause/contact IDs and each intervention (wall assist, extended reach, sweep recovery, containment). Correlate the rear-wheel landing, wall seam traction loss, and dodge-cancel reports with the exact tick and contact owner. Compare against `docs/specs/vehicles/rl-freeplay-1to1.md`; do not remove a special case until its role and replacement behavior are proven.

## Workflow recurrence

- User context `ctx-d8ed21e965d6` is linked to Rocket League backlog `issue-76c1a6c2ff82`.
- Audit evidence was appended to that issue.
- The gravity-gun request already exists in `docs/specs/moving-physical-objects/gravity-gun-and-materials.md`; its recurrence was appended to workflow issue `issue-fdaeea93b8bb`, linked to roadmap issue `issue-bf0c615a0c1c`. It remains future scope; Rocket League stays the current focus.

## Validation and limitations

- Read-only source and journal review; no build or runtime launched.
- `python devscripts/evidence-watch.py list --json`: no running MiMITA process.
- `python devscripts/measure-events.py --help`: confirmed journal measurement options; the summarized event values were extracted from the pinned RL interval in the run journal.
- `git rev-parse --abbrev-ref HEAD`: `codex/creative-studio`.
- `git rev-parse HEAD`: `efe18126ccb1e4bc3b987a2cda47040166220a5d`.
- `git status --short` was blocked by permission denied while Git entered submodule `external/libjuice`; no status claim is made.
- No source/config decision record applies because there was no source/config change.
