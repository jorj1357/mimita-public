# 2026-12-10 Rocket League remaining-work pass: freeze, ball, seam, visual

## Task

- Session: `rl-full-remaining-20261210`
- Issues: `issue-76c1a6c2ff82` (backlog), `issue-2beb0d13af90` (ball), `issue-3a955ae11568` (wall seam), `issue-136d4553ff92` (build friction), `issue-9a83c12db29a` (1:1 contract).
- Scope: execute the 2026-12-10 remaining-work handoff end to end, without claiming creator feel acceptance.
- Starting point: published generation 1158; the handoff's P0 was a 4-5 m ball `snap_divergence`.

## What changed and why

The handoff attributed the gen1158 handoff snap to a missing server ball-contact phase. The journals show a different first cause: the client main thread froze for 3.7-4.7 s in a blocking `std::ifstream` open on the dev-loop command file, queued about 4 s of ball snapshots, then drained them at one local tick and snapped 4.281/4.339/5.665 m to the fresh snapshot. Client and server velocities were nearly identical at the snap (`-0.36,1.11` vs `-0.33,1.02`), and the server ball moved smoothly through the window. A missed contact cannot leave velocity identical while position jumps metres. Evidence: runs `20261210_010036`, `010056`, `010115`; stack `NtCreateFile -> CreateFileA -> _sopen_s -> fsopen -> basic_filebuf::open -> basic_ifstream`, resolved with the DLL DWARF to `tickWholeGame / whole-game-entry.cpp:228 / executeAgentCommandFile`.

## Source and config changes

- `src/engine/whole-game-entry.cpp`: `MIMITA_GAME_AGENT_COMMAND_FILE` is now read by a 25 ms worker thread; the game thread only drains complete parsed lines. The worker leaves an incomplete trailing line in place so a partially written command is never executed. `shutdownAgentCommandReader()` joins the worker on unload.
- `src/network/multiplayer-physical-entities.cpp`: rejects ball snapshots older than the server tick expected for the elapsed wall time (0.058 ticks/ms, 45-tick window), emits `arena.ball.snapshot.stale`, and labels the first fresh snapshot after a local-tick gap as `correction_mode=resync_stall` (separate from `snap_divergence`). Adds `client_stall_resync` to `arena.ball.soft_correct`.
- `src/engine/engine-tick.cpp`, `src/main-systems.cpp`, `src/engine/screenshot-at-tick.h`: implements `screenshot_at_tick <tick|now> [name]` as a real framebuffer read after the UI pass and before swap (`r::readPixels`), with a PNG and an identity sidecar under `logs/<date>/<run>/<instance>/screenshots/`.
- `docs/specs/vehicles/rl-freeplay-1to1.md`: amends R-RL-BALL-CORRECTION-01 (stale snapshot, `resync_stall`), R-RL-WALL-SEAM-01 (seam normal aligned; envelope belongs to the shell bow), and the Decision log (ball freeze, profile parity, seam/envelope).
- `docs/specs/dev-loop/visual-proof-screenshots.md`: implementation status for `screenshot_at_tick`.
- `devscripts/scenarios/rocket_wall_seam_block_v1.json`: controlled authored-block/GLB seam route (`va_pose 0 40.6 8 0 0 90`, then drive +X across the block end).
- `devscripts/scenarios/rocket_screenshot_visual_v1.json`, `rocket_screenshot_visual_set_v1.json`: captured/missed and trail/wheels/ball-cam captures.
- `devscripts/scenarios/rocket_ball_moving_perf_v1.json`: explicit visible launch for the frame/tick budget measurement.

## Build identity

- Published **1159**: attempt `game-dll-20261210T022626620896Z-b2b9e1`, DLL `build/game/generation-1159/game-g1159.dll`, sha256 `b39bb08ec6fe4898051ed110d42488e4d9571feff8b8cfbe713b79f4ebdf3801`, note `4cf78dd4af7c`, 3 TUs (`whole-game-entry.cpp`, `multiplayer-physical-entities.cpp` + docs), 104.7 s. This is the P0 proof build.
- Published **1160**: attempt `game-dll-20261210T023831877969Z-66722e`, DLL `build/game/generation-1160/game-g1160.dll`, sha256 `7e264ced73ea757aad69a4199494d2c7f18d19daf736ded608a0b0063ad3d5b7`, note `a70897874ee9`, 2 TUs (`engine-tick.cpp`, `main-systems.cpp`) + new header `screenshot-at-tick.h`, 39.8 s. This is the seam/visual build.
- Published **1165**: attempt `game-dll-20261210T030431006016Z-33c9bc`, DLL `build/game/generation-1165/game-g1165.dll`, sha256 `20869a29048feba45a9cba357e6f1b196996de7f3ea763991f5abeb5c6ee2056`, 65 compiled / 674 skipped, 565.2 s. It contains `whole-game-entry.cpp` (compiled 41.1 s) and `engine-tick.cpp` (cache hit) in `generation-1165/link.rsp`, but `changed_sources` lists only `src/luau/luau-script-host.cpp`; the attribution gap is appended to `issue-136d4553ff92`. This is the first published generation with the partial-line reader and screenshot run-dir/identity fixes, proved by `20261210_031925`.
- Final request **9b534dde224b** was a no-op: attempt `game-dll-20261210T031455142897Z-849dd4`, 7.6 s, 0 compiled, reused generation 1165 because the tree revision already matched. The separately published **1166** (attempt `game-dll-20261210T031956576836Z-84779f`, DLL `build/game/generation-1166/game-g1166.dll`, sha256 `ae922d2e15e0f5bc99ff7bb9f2b82ceec2b24026e2cab52f9c07ab6bf1d19ad2`, unrelated Luau request `e45ecf76786b`) carried our two TUs forward via the cache. `changed_sources` still lists only `src/luau/luau-script-host.cpp` on both, so the attribution gap is confirmed a second time.
- Attempt **1161** (`game-dll-20261210T024654233616Z-2496bc`) failed at compile on a concurrent Luau change: `src/luau/luau-script-host.cpp:452` includes `luau/luau-script-host-impl.inc`, which does not exist. The failure cancelled 8 in-flight TUs including `engine-tick.cpp`; the published generation stayed 1160. Owner signalled twice with exact evidence and appended to `issue-136d4553ff92`.
- Source-ready but not published: the screenshot run-directory/identity fix and the partial-line command-reader fix (`src/engine/whole-game-entry.cpp`, `src/engine/engine-tick.cpp`). Two retry attempts failed on the same foreign Luau file (`luau-script-host-impl.inc` missing, then `WorldProjectStore` not declared at `luau-script-host.cpp:1051`); a newer Luau build attempt `game-dll-20261210T030431006016Z-33c9bc` was already running. If that batch compiles our two TUs, its generation will carry the fixes.

## Runtime evidence

All runs are `rl_arena`, `vehicle-freeplay`, scenario assertions only; not creator feel acceptance.

| Area | Generation | Result | Evidence |
|---|---|---|---|
| Ball handoff x5 | 1159 | PASS, 0 snaps | `20261210_023305`, `023402`, `023426`, `023452`, `023516`: 0 `snap_divergence`, 0 visible step, 0 `arena.ball.snapshot.stale`; 1 Hz handoff p95 0.0435-0.0455 m |
| Ball car-hit | 1159 | PASS | `20261210_023539`: 0 snaps, max visible step 0, p95 0.0791 m |
| Wall seam route | 1160 | PASS | `20261210_024119`: 50 `vehicle.wall.seam` rows, `authored_block` solid 4294967294 -> `glb` solid 0, `normal_dot 0.9991`, 1-4 wheel contacts, 0 penetration |
| Wall climb/ceiling | 1160 | PASS | `20261210_024447`, `20261210_024513`; `wall_extra_reach` factor 1.015-1.412 (p50 1.254), so the envelope belongs to the shell bow, not the seam |
| Seam placement negatives | 1160 | FAIL as expected | `20261210_024416` (y=40.85) and `024845` (y=40.70) both fail `vehicle.out_of_world` with 0 penetration; the wall-attached pose is y=40.6 |
| Framebuffer capture | 1160 | PASS | `20261210_024230`: `agent.screenshot.captured` at tick 187 and `agent.screenshot.missed` at tick 305; 1024x768 PNG, 786423/786432 non-black, camera pitch -7, fov 110 |
| Visual set | 1160 | PASS with one open item | `20261210_025752`: near-ball ball-cam capture at pitch -11.289 (base -7 + -4.289 extra), ball top-third/car bottom-third; trail event has 10 samples but the 10-physics-tick history is ~0.45 m at 5.4 m/s and hidden in the ball radius; the freecam wheel-side capture is not accepted. Durable copies + manifest: `docs/measurements/20261210-rl-visual/`. |
| Visual capture identity | 1165 | PASS | `20261210_031925`: every command delivered after the partial-line fix; PNG+sidecar under `logs/2026-12-10/20261210_031925/client-01/screenshots`, `run_id=20261210_031925`, `instance_id=client-01`, `headless=false`, `visible=true` |
| Performance | 1160 | measured | `20261210_025052`: clean window (t=5.4-18.5 s) client FPS median 225.5, frame median 4.28 ms, p95 5.08 ms; server total avg 2.357 ms, p95 4.562 ms at 60 Hz. The first window includes the 2358 ms first-render stall. |
| Wall seam (original) | 1160 | PASS | `20261210_030006`: `vehicle.wall.seam`, `vehicle.special_case`, every stick row has 1+ contacts; no out_of_world/penetration |
| Ball trail event | 1160 | PASS | `20261210_030031`: 10 samples, alpha 0.5 -> 0.0 (event-only; the visible trail finding is below) |
| Camera visual | 1160 | PASS | `20261210_030833`: deterministic `va_ball_reset` + `va_pose -2.2` with virtual ball-cam held; configured -7 and non-zero `ball_cam_extra_pitch_deg`; the framebuffer sidecar shows actual pitch -11.289 |
| Camera rate | 1160 | PASS on rerun | `20261210_030709` PASS; the earlier `030134` INCONCLUSIVE had a `turn_left` command delivery timeout (reader race) and `surface_up_from_world_up_deg` max 78.6 only after the missing turn |
| Profile parity | 1159 | harmless | `20261210_023305`: client fallback 6.140 s, freeplay profile applied 6.912 s, first throttle 8.489 s; no input used the fallback |

## What is proven

- The gen1158 handoff snap is a client command-file freeze plus stale-snapshot replay, not a missing server contact phase.
- Moving the command reader off the main thread removes the mid-run 3.7-4.7 s freeze; five consecutive handoff runs have no divergence snap and no visible step.
- The stale-snapshot guard distinguishes a post-freeze catch-up (`resync_stall`) from a contact divergence.
- The authored-block/GLB seam normal is aligned; the extra-reach envelope is used for the wheel-hub-to-shell distance and the GLB bow, not to hide a seam step.
- `screenshot_at_tick` reads the real client framebuffer (not a desktop copy) and writes a PNG + identity sidecar; the chase image shows the car, ball, pads and pitch -7.
- The near-ball camera applies the -7 base plus extra downward pitch (actual -11.289 in the framebuffer sidecar) with the ball top-third and car bottom-third; the deterministic `rocket_camera_visual_v1` and `rocket_camera_rate_v1` reruns pass.
- The original `rocket_wall_seam_v1` and the ball-trail event scenario still pass on gen1160.

## What is not proven / still failing

- Creator feel acceptance (driving the controller path) is not performed.
- The ball trail event has 10 samples and alpha 0.5->0.0, but at 5.4 m/s the 10-physics-tick history is ~0.45 m and sits inside the 0.9 m ball radius, so the framebuffer capture does not read as a continuous fading trail. The creator selected 10 physics ticks; a visible trail needs a longer or distance-spaced history, which is a creator decision.
- The freecam wheel-side capture is not accepted: the car is small and a white sphere occludes it. The side-landing scenario and the `vehicle.wheel.visual` event remain the source of the outward-hub evidence; a human visual review is still open.
- The GLB shell collision bow (~0.24 m) is the remaining owner of the `wall_extra_reach` envelope; it was not changed.
- The 240 FPS target is near (225.5 median) but not a clean 240 in the measured window; the first-render 2.3 s stall is separate and still present.
- The partial-line command-reader fix and the screenshot run-directory/identity fix are published in gen1165 and proved by `20261210_031925`; `current.json` still omits them from `changed_sources` (provenance gap in `issue-136d4553ff92`), and the gen1166 attribution build is the final attempt to record them correctly.
- The `authored_block` solid id is the sentinel `4294967294`, not a human-readable block id; that is recorded as evidence, not fixed.

## Decision record

- **Problem and observed evidence.** Gen1158 handoff runs `20261210_010036/010056/010115` each had one 4.281/4.339/5.665 m `snap_divergence`. Each had a 3.7-4.7 s `performance.stall-watchdog` with a blocking `basic_ifstream::open` stack. The client drained queued `server_tick` 608-640 snapshots at `local_tick` 868-880 and then snapped to `server_tick` 868 while client/server velocities matched. The server ball moved smoothly.
- **Options considered.** (A) authoritative reliable ball-contact event; (B) client ball replay with a 120 Hz ring; (C) fix the blocking file read and reject stale snapshots. A would still require a metre-scale jump when the client resumes after a freeze and costs a ~192-source packet-header fanout. B is larger and does not remove the freeze. C addresses the observed first cause and keeps server authority.
- **Chosen option.** C: asynchronous command-file reader + stale-snapshot age guard + `resync_stall` attribution, followed by a re-evaluation of a contact event only if a genuine contact-phase divergence remains.
- **Why.** The observed signature is a freeze, not a contact; the fix removes the cause and the acceptance metrics pass without a protocol change. The spec's guardrails forbid hiding the snap with a larger cap or more smoothing.
- **Falsifiable check.** Five consecutive `rocket_ball_handoff_v1` runs on the pinned generation must have 0 `snap_divergence`, max visible step 0/<=0.005, handoff p95 <0.05 m, and `rocket_ball_hit_v1` 0 snaps. The 1159 set meets this (handoff p95 0.0435-0.0455 m). If a contact-phase divergence appears with no client-tick gap and no stale rows, the contact-event option is back in scope.
- **Seam decision.** The authored-block/GLB seam is normal-aligned; do not remove the 0.20 m envelope as a seam fix. The envelope is owned by the wheel-hub-to-shell distance and the GLB shell bow. Falsifier: a seam crossing with a real normal step or zero wheel contacts, or a wall climb that passes without the envelope.
- **Visual decision.** Implement `screenshot_at_tick` on the existing `r::readPixels`/`stbi_write_png` path; never use `agent.screenshot` (desktop) as visual proof. Falsifier: a capture whose PNG is a desktop copy, or a sidecar whose tick/run/build does not match the journal.
- **Profile decision.** Keep the `rl_soccar` fallback for the stationary pre-mode spawn window; no Welcome/Join packet field. Falsifier: a first throttle input before `client.vehicle.profile.applied`.

## Validation and limitations

- Build evidence is separate from runtime evidence; a successful DLL build is not behavior proof.
- The visual captures are framebuffer PNGs with sidecars, but the first visual set's trail/near-ball framing is not accepted; the improved set is pending a tree-clean build.
- Human acceptance remains open and must be recorded separately by the creator.
- The shared tree remains unbuildable until the Luau owner adds `luau/luau-script-host-impl.inc` or removes the incomplete file; our source-ready fixes are waiting on that.
