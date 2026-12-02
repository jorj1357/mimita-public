# Horde 60 Hz / 240 FPS program: client animation LOD, weapon pose reload gate, server attribution

- Recorded: 2026-12-02T13:30Z
- Agent: `horde-perf-1`
- Issue: `issue-8bfc1ca56222` (client + server horde performance)
- Handoff: `docs/handoffs/2026-12-02-horde-60hz-240fps-continuation-handoff.md`
  (sections 2, 3, 4c, 4d, 4b and 5 updated with the numbers below)
- Configuration: dev-loop debug build (`-Og -g1`), per the user's decision.
  Every number here is a debug-build number; release `-O2` is unmeasured.

## Changed files

- `src/network/multiplayer-interpolation.cpp` (gen 966): remote replica
  animation now advances at the documented presentation cadence
  (<25 m every tick, 25-75 m stride 2, 75-150 m stride 4, >150 m frozen).
  Tick-locked NPC clips advance by the authoritative tick delta they skipped
  (clamped 1..6) so a strided update does not play clips at 1/stride speed.
- `src/perf/perf.cpp` (gen 966): `performance.fps` now reports `display_hz` and
  `measurement_class` from GLFW's primary monitor; this host is 144 Hz ->
  `visual_144`, so 240 FPS here is the render-rate engineering metric.
- `src/combat/weapon-pose.cpp`, `src/combat/weapon-pose.h` (gen 969): the pose
  JSON write-stamp check is gated to 1 Hz per weapon entry. It was a
  `std::filesystem::last_write_time` call on **every** `forWeapon()`, which runs
  once per rendered remote actor per frame through `WeaponViewModel::update`.
  `save()`/`invalidate()` stay immediate.
- `src/combat/weapon-system.cpp` (gen 968): `Combat::RemoteWeaponUpdate` scope
  around the remote viewmodel animation advance (the remote weapon had no scope).
- `src/engine/engine-tick-render.cpp` (gen 968/969): `Combat::RemoteWeapon`
  scope, and `client.actors.budget` now reports `near`/`mid`/`far` drawn counts.
- `src/physics/movement/physics-collision-glb-sweep-slide.cpp` (gen 970):
  `collision.capsule-world.solve` samples every 100 ms (hit and no-hit solves)
  and reports `broadphase_ms`, `body_extra_ms`, `sweep_ms`, `initial_candidates`.
- `src/npc/npc.cpp` (gen 971): NPC decision sub-phase marks are now
  unconditional prefixes of the decision span.

Reverted inside the same session: a remote weapon animation LOD stride
(gen 967). `engine-tick-render.cpp` already owns that cadence via
`remoteWeaponFrameCounter & 1` (30 Hz), so the stride duplicated an existing
owner and moved its target only ~12 % per drawn actor, below the 20 % keep bar.

## Source, build, runtime evidence (separate claims)

Builds: gen 966 `build-request-0d85545075ea`, 967 `9a1898e2d68a`,
968 `e10baaf08845`, 969 `641bf39e2cdd`, 970 `b2459c255b7e`,
971 `95a29cc5693e`. All published with `success: true` postmortems; the
weapon-pose header change had the predicted 4-source fanout.

Runtime (pinned visible horde runs, `networking-validation`, mode 44,
`dust2cyberiav4`, 99 replicated NPCs):

- Animation LOD stride (gen 966, run `20261202_124813`), matched drawn band
  50-75: `PlayerAnimation` 4.65 -> 2.04 ms/frame (-56 %), animation updates
  per frame 86.2 -> 33.5. No other scope regressed >= 10 %.
- Weapon pose reload gate (gen 969, run `20261202_131128`):
  `Combat::RemoteWeaponUpdate` 0.1907 -> 0.0186 ms/call (-90 %);
  `Combat::Viewmodel` 0.768 -> 0.474 ms/frame.
- Server quiet-host baseline (gen 970/971, runs `20261202_132057`,
  `20261202_132627`): tick p50 48.4-49.0 Hz, tick_avg 19.72 ms with no other
  agent build/test active. Per tick: physics 4.97 (collision 4.08),
  decision span 3.46, navigator 1.29 (inside the decision span), sense 0.64,
  path 0.45, untimed tail 0.99.
- Collision split (1 094 samples): solve 0.018 ms p50, broadphase 0.005,
  sweep 0.007, initial candidates p50 2 (max 50).
- Decision attribution: `decision_nav_ms` 165.8 vs `decision_ms` 167.5 ms/s,
  i.e. 99 % of the decision span is before the dash divide; dash+cover+state
  is ~0.04 ms/tick.

## Findings that changed the plan (corrections, not opinions)

- The handoff's client "scope ranking" used per-second row sums, so it
  mis-ranked owners. The correct per-frame owner order is in the handoff §3.
- `npcs_active` in `performance.fps` is the client-local NPC system and reads
  0-5 with 99 replicated actors; it cannot classify a workload.
- Resource windows carry no focus flag: focused frame p50 ~30 ms vs unfocused
  ~16 ms in the same run. All band tables must be focus-filtered.
- `decision_ms` contains `navigator_ms` and everything up to the state machine
  (`npcSlowMark` resets only after sense and after the decision). Summing
  decision + navigator double counts. `decision_nav_ms`/`decision_dash_ms` were
  zeroed by branch-local marks, which produced the earlier wrong "dash block is
  the cost" conclusion.
- Collision is **not** candidate-bound (p50 2 candidates). The candidate
  reduction plan in the earlier handoff/issue entries is wrong; the cost is
  fixed per-solve setup at ~18 us across ~2 solves per actor per tick.
- The 29-37 Hz server numbers were measured while other test pairs/builds were
  alive; the quiet-host baseline is 48-49 Hz. The gate is ~3.1 ms/tick away.
- Server journal volume is ~640 events/s at 99 NPCs because five diagnostic
  families are rate-limited per actor at 1 Hz. Filed as
  `issue-1bb242d61fb0` (observability owner decision, not silently changed).

## Falsifiable hypothesis and result

Hypothesis (weapon pose): the per-call filesystem stat in `forWeapon()` is the
per-actor cost hidden in `NetworkEntities` self time. Prediction: per-call cost
drops by an order of magnitude when the stat is gated. Result: 0.1907 ->
0.0186 ms/call (-90 %). Prediction held, change kept.

## Open items / next steps

- Client: remote-actor draw path is now the owner (~0.18 ms per drawn actor;
  PlayerBody 2.56, NetworkEntities loop 2.41, PlayerAnimation 2.18, Cosmetics
  1.15, RemoteWeapon draw 0.95 at 53.6 drawn). Next: split the NetworkEntities
  loop self time further, then batch identical NPC bodies (spec item 3).
- Server: ~3.1 ms/tick from the gate. Levers: collision per-solve fixed cost
  (4.08), pre-dash decision span other than navigator (2.2), navigator (1.29),
  journal volume. Each needs its own bounded change and a quiet-window measure.
- Visual checks still human-pending: animation LOD stepping at 25-150 m, the
  150 m far-cull pop-in, and the horde acceptance run.
- Acceptance is still far: client ~30 ms focused vs 4.167, server 19.72 vs
  16.667 ms. No gate was lowered; the debug-build configuration is recorded.

## Verification run here

No compile/link outside the root dev-loop; all builds were agent-build requests
through the dev-loop with build notes and auto-approval decisions recorded.
Every test run was started, measured and stopped by this agent; none left
running.
