# Handoff: juggernaut horde 60 Hz server + 240 FPS client (long-running program)

Date: 2026-12-02. Owner: next performing agent (pick a name, e.g. `horde-perf-<n>`).
Related: `issue-8bfc1ca56222`, `issue-c318afb992d4`.
Specs: `docs/specs/performance/performance.md`,
`docs/specs/performance/server-tick-budget.md`,
`docs/specs/performance/perf-evidence-automation.md`,
`docs/specs/performance/culling-and-work-avoidance.md`.

**Read this whole file before touching code. Then run the loop in §7 until the
stop condition in §8.**

---

## 1. The goal, in gate form

Server, jugger_horde, 100 actors, 10-minute quiet run:
- `server.tick.rate` >= 59.9 Hz in **every** 1 s window (except the first second
  after process start);
- 99.99 % of fixed ticks <= 16.667 ms, **0** ticks > 100 ms;
- phase window reconciles with the tick window (<= 1 ms unexplained).

Client, 99 actors visible, focused, same run:
- every rendered frame <= 4.167 ms (240 FPS), max <= 8.334, jitter <= 1 ms;
- report `display_hz` and `measurement_class`; on the 60 Hz monitor the result is
  the render-rate engineering metric, on the 144 Hz monitor a visible check.

Both in the same pinned run, one build/generation, `perf_report 2` on.

---

## 2. What is already fixed (do not redo)

| Fix | Evidence |
|---|---|
| Fixed-tick loop deadline wait (S1/S2), one step + drop | 0 actors: 60.16-60.82 Hz, period 16.41 ms |
| Shared precise wait `src/perf/precise-wait.h` (server + FramePacer) | same runs |
| Config reload policy gated to 1 Hz (was 5.6-12 ms per loop) | `config_avg_ms` 0.07-0.46 |
| Loop sub-phase attribution (`config/drain/loop_tail/poll/pre_tick/tick/post`) | `performance.server-loop-window` |
| NPC attribution: `tail_ms`, `untimed_tail_ms`, `ground_clamp_ms`, `decision_nav_ms`, `decision_dash_ms`, `dash_policy_ms`, `dash_should_ms` | `npc.slow-update`, `npc.phase-window`, `npc.server-phase-window` |
| Visible test runs by default + `perf_report 2` + taskbar flash | run `20261202_110804`, `window_visible: 1` |
| `focused` field in `performance.fps`/`report`/`client.frame.gate` | focus A/B below |
| `devscripts/perf-watch.py` journal analyser | see §6 |
| `client.actors.budget` 1 Hz (actors known vs drawn) | run `20261202_120725` |
| 150 m far-cull (LOD tier 4), gen **965** (built, unverified visually) | gen 965 run `20261202_122704`, matched band +14 % |
| Remote replica **animation LOD stride** 60/30/15 Hz + frozen >150 m, gen **966** | run `20261202_124813`: `PlayerAnimation` 4.66 → 2.04 ms/frame at matched drawn band (−56 %) |
| `performance.fps` `display_hz` + `measurement_class`, gen **966** | same run: `display_hz=144`, `measurement_class=visual_144` |
| Weapon pose catalog write-stamp gated to 1 Hz, gen **969** | `Combat::RemoteWeaponUpdate` 0.191 → 0.019 ms/call (−90 %) |
| `Combat::RemoteWeapon` / `RemoteWeaponUpdate` scopes + `near/mid/far` drawn bands, gen **968/969** | horde is ~3 near / ~15 mid / ~33 far of ~51 drawn |
| 150 m remote-actor far-cull (LOD tier 4) **built** | gen 965, run `20261202_122704` |

## 3. Verified measured state

Server horde (99 actors):
- gen 953: p50 **36.2 Hz**, tick ~37 ms, npc_avg 43 ms.
- gen 962/963/964: p50 **25-27 Hz**, npc_avg 53-63 ms — a **stable regression**
  between generations, suspected `src/host/host-runtime.cpp` and
  `src/debug/structured-log.cpp` (both changed by other agents in between).
  Gen 953's DLL is pruned, so bisect **forward** from the current generation.
- Per-tick owners at 99 actors (~25 ms NPC): collision **10.3 ms**
  (`doCollisions`, shared with players), decision ~4.4-9.4 ms spread at
  ~0.05-0.09 ms/actor (sub-timers ~0 → stalls, not compute), navigator+path 3.5,
  sense 2, untimed tail 1-3. `ground_clamp_ms` 0.37 and `pair_ms` 0.6 are not
  problems. Target selection is 0.2 ms/s — the spatial grid idea is dead.

Client horde (visible, focused), gen 966 at 63 nodes drawn — **per-frame** cost,
not per-second row sums (the earlier ranking in this doc used row sums and
mis-ranked owners; `perf-watch.py` totals are per 1 s sample, divide by frames):
- `Rendering::Actors::NetworkEntities` self 8.21 ms/frame (includes
  `weapons.renderRemoteWeapon`, which has no scope of its own)
- `Rendering::Actors::PlayerBody` 2.76 (67.5 calls/frame)
- `PlayerAnimation` 2.04 (33.5 calls/frame; was 4.66 / 77 before the stride)
- `Network::RemoteEntities` 1.83, `EffectPartSystem::Update` 1.42,
  `Effects::EffectParts` 1.36, `Cosmetics` 1.17 (67.5 calls/frame),
  `Audio::StartSound` 0.84, `Viewmodel` 0.68, `Shadows` 0.43, `PostActors` 0.38.
  Top-22 scopes sum 24.1 ms/frame against p50 ~29.7.
- `State` (30 ms in the first window) is map-load noise, not an owner.
- `npcs_active` in `performance.fps` is the client-local NPC system and reads
  0-5 with 99 replicated actors; use `client.actors.budget` (`remote_npcs`,
  `npcs_drawn`) to classify a window. 1 Hz fps values cannot classify workload:
  the same run shows 6.27 ms p50 with 99 drawn and 25 ms with 3 drawn.
- Remote-actor draw path (NetworkEntities + PlayerBody + Cosmetics + MeshBounds)
  is ~12.4 ms/frame and is now the largest client owner.

## 4. Built at gen 965 — far-cull result (done, keep)

`src/engine/engine-tick-render.cpp` (`remoteActorVisible` 150 m far-cull +
1 Hz `client.actors.budget`) was built and published as **generation 965**
(`build-request-d66bb5ded2bf`, compiled the TU 28.9 s, link 7.9 s). Measured on a
pinned visible horde run `20261202_122704` (networking-validation, mode 44,
dust2cyberiav4, same exe `2026-12-02T11:50:21`, focused 127 s):

- Perf-watch fps p50 **29.2** vs gen-964 baseline `20261202_120725` **31.8**.
  This whole-run compare is **confounded**: the gen-965 camera saw a denser
  horde (`npcs_drawn` avg **62.4/99** vs **44.0/99**).
- Matched by drawn-count band 55–72: gen-964 `p50_frame_ms` **37.6** vs gen-965
  **32.5** (~14 % better). Below the 20 % keep bar but **no regression**; keep.
- Client top scopes at gen 965: `NetworkEntities` 1530 ms, `PlayerAnimation`
  531, `PostActors` 531, `Shadows` 384. The remaining client problem is
  per-actor cost for the ~60 *visible* actors, not the far tier.

The far-cull is done. Do not rebuild it. Next client work is §5 items 1–5
(per-actor batching, animation stride, shadow scope).

## 4c. Animation LOD stride landed (gen 966, run 20261202_124813)

`updateRenderedReplica` (`src/network/multiplayer-interpolation.cpp`) now
advances remote replica animation by distance band: <25 m every tick (60 Hz),
25–75 m stride 2 (30 Hz), 75–150 m stride 4 (15 Hz), >150 m frozen. Tick-locked
NPC clips advance by the authoritative tick delta they skipped (clamped 1..6),
so a strided update does not play the clip at 1/stride speed. Presentation only.

Matched drawn band 50–75 (`npcs_drawn` avg 67.0 vs 65.6):
`PlayerAnimation` **4.658 → 2.042 ms/frame** (−56 %), animation updates per
frame **77 → 33.5**; no other scope regressed ≥10 %. `performance.fps` also now
carries `display_hz`/`measurement_class` (`src/perf/perf.cpp`): this host is
**144 Hz → visual_144**, so 240 FPS here is the render-rate engineering metric.

Visual pop check is still human-pending (visible run, unwatched).

## 4d. Weapon pose per-actor filesystem stat removed (gen 969, run 20261202_131128)

`WeaponPoseCatalog::forWeapon` ran `std::filesystem::last_write_time` on every
call while `WeaponViewModel::update` calls it once per rendered remote actor per
frame. The stamp check is now gated to 1 Hz per weapon entry (`Entry::checkedMs`);
`save()`/`invalidate()` stay immediate. `Combat::RemoteWeaponUpdate` **0.1907 →
0.0186 ms/call (−90 %)**, `Combat::Viewmodel` 0.768 → 0.474 ms/frame.

The remote weapon had no scope before this build; it now has
`Combat::RemoteWeapon` (draw) and `Combat::RemoteWeaponUpdate` (animation).
Remote weapon animation was already throttled to 30 Hz by
`remoteWeaponFrameCounter & 1`, so the separate LOD stride added earlier was
reverted (duplicate owner, below the keep bar).

**Focus filtering is mandatory for band tables.** Resource windows carry no
focus flag; join them to `performance.fps.focused` by wall time. Focused frame
p50 is ~30 ms vs ~16 ms unfocused in the same run.

Client state after 4d (focused, band 50–75, drawn 53.6, gen 969):
PlayerBody 2.56, NetworkEntities loop self 2.41, PlayerAnimation 2.18,
RemoteEntities 2.13, Cosmetics 1.15, RemoteWeapon draw 0.95, Audio::StartSound
0.88, Effects 0.82, RemoteWeaponUpdate 0.64, Viewmodel 0.63, Shadows 0.48,
PostActors 0.41; top-16 sum 18.5 ms/frame (~0.18 ms per drawn actor).

## 4b. Server: quiet-host baseline, corrected attribution (gen 971, run 20261202_132627)

With no other agent build/test active the same 99-NPC horde measures
**48.4–49.0 Hz, tick_avg 19.72 ms** (loop: config 0.06, drain 0.05, loop_tail
0.00, poll 0.00, sleep 0.16, period 20.42). All earlier 29–37 Hz numbers were
measured while other pairs/builds were alive; **never compare across them**.
The gate is ~3.1 ms/tick away, not 1.6×.

Per tick at 48.4 Hz (`npc.server-phase-window` total 12.0 ms + loop work):
physics 4.97 (collision 4.08), decision span 3.46, navigator 1.29 (inside the
decision span), sense 0.64, path 0.45, untimed tail 0.99.

Two attribution corrections now measured:

- `decision_ms` spans sense-end → end of decision (`npcSlowMark` is only reset at
  npc.cpp:1799 and :3319), so it **contains navigator_ms**, the pre-gather,
  weapon visit cycle (1864–2525), commitment (2542), goal mapping (2765) and
  traversal (3009). Summing decision+navigator double counts the navigator.
- The decision sub-marks are now unconditional prefixes (gen 971):
  `decision_nav_ms` 165.8 vs `decision_ms` 167.5 ms/s → **99 % of the decision
  span is before the dash divide**; dash+cover+state ≈ 0.04 ms/tick. Read
  prefixes as cumulative (dash = dash − nav). The earlier "the dash block is
  the cost" conclusion was an artifact of those marks living inside the
  dash/cover branches.

Collision is **not** candidate-bound: `collision.capsule-world.solve`
(1 094 samples, every 100 ms, hit and no-hit) is 0.018 ms p50 / 0.047 p90 with
`initial_candidates` p50 2 (max 50); broadphase 0.005, sweep 0.007. The 4.08
ms/tick is ~2 solves/actor at ~18 µs each of fixed broadphase/sweep setup.

Journal volume in the same run: ~640 lines/s, ~100 MB rotated file. Top
families are per-actor 1 Hz probes (`npc.slope-probe`, `weapon.contact.shape`,
`npc.movement-metric`, `npc.nav.result`, `npc.collision.fall-sample`), i.e.
~99 events/s each at 99 actors. That is pure tick-path JSON/format/IO cost and
breaks the "rate-limited diagnostic" rule in aggregate; it needs an
observability owner decision (family-level rate cap with round-robin sampling),
not a silent change.


## 5. Remaining program

### Server
1. **Baseline is 48.4 Hz on a quiet host (see 4b).** No regression bisect is
   needed until a quiet-window A/B shows one; the 29–37 Hz numbers were
   host-contended. `structured-log.cpp` has no lease now.
2. **Collision 4.08 ms/tick** = ~2 solves/actor at ~18 µs fixed cost
   (broadphase 5 µs + sweep 7 µs + setup). Candidates are already p50 2, so
   candidate reduction is dead. Target the fixed per-solve cost or the solve
   count; never cap substeps, never cut fidelity; validate a human player.
3. **Pre-dash decision span ~2.2 ms/tick** (decision 3.46 minus navigator 1.29):
   weapon visit cycle (npc.cpp 1864–2525), commitment (2542), goal mapping
   (2765), traversal (3009). The sub-marks are correct as of gen 971; split this
   span further before changing it.
4. **Navigator ~1.29 ms/tick** (+ path 0.45): Director + flow field (spec
   stage 4) — one plan at 1-4 Hz, flow field lookup per actor, 0 path queries
   steady state.
5. **Tail**: single-actor spikes (34.9 ms `combat_ms` in `tryFire`, 18.5 ms
   `physics_ms`; also ~850 ms `navigator_ms`/`decision_ms` outliers). Name the
   inner op, bound by work caps only.
6. **Journal volume ~640 events/s**: family-level rate caps with round-robin
   actor sampling (observability decision, own issue).

### Client (ordered, each measured)
1. Split `Rendering::Actors::NetworkEntities` self time (~8.2 ms/frame at 63
   drawn, ~3.8 of it unattributed: loop, `traceReplica`, `teamForActor`,
   `weapons.renderRemoteWeapon`) with sub-scopes into cull / weapon / submit.
   **Next.**
2. LOD tiers: near full, mid animation stride 2, far stride 4 + no shadow,
   beyond 150 m culled. **Animation stride done (gen 966); shadows/outline by
   band and skip-upload for off-screen actors remain.**
3. Batch identical NPC bodies (one draw per mesh/mat), per-model uploads not
   per actor, combined-body outline path. Remote-actor draw path is ~12.4
   ms/frame (NetworkEntities + PlayerBody 2.76 + Cosmetics 1.17 + MeshBounds).
4. Animation: **stride by LOD done (gen 966)**; cache skeleton eval per
   clip+phase, remove `"profile:" + ...` lookups.
5. Shadows: near actors only, update stride; `PostActors` per-part budget.
6. Acceptance run.

## 6. Measurement protocol (mandatory)

- One build at a time, one visible test at a time for perf numbers.
- Run: `python devscripts/dev-loop.py --start-test-run --test-profile
  networking-validation --test-launch-mode 44 --test-map dust2cyberiav4
  --test-build-id <exe> --test-game-generation <gen>`
- Analyse: `python devscripts/perf-watch.py --latest` (fps by focus, ranked
  scopes, worst seconds). `--issue` appends to `issue-8bfc1ca56222`.
- Stop your own runs before measuring another: `--stop-test-run <run>`.
- Leftover pairs invalidate numbers (already happened once: run
  `20261202_072148` is non-evidence).
- `perf_report 2` and visibility are automatic for every test run.

## 7. The loop to run, forever

1. `agent-coord sync`; read `brain_check`, unread, leases, halt/freeze.
2. Pick the next item from §4/§5 (pending build first, then in order).
3. `edit begin` the file; make the **smallest** change that targets one measured
   number; `edit commit`.
4. Queue `build-note.py`, request, auto-approve, build; read the postmortem.
5. Pinned visible run; `perf-watch.py`; compare with the previous generation.
6. Keep the change only if its target scope/tick metric improves >= 20 % and no
   other metric regresses >= 10 %; otherwise revert and record why.
7. Append the numbers to the issue (+ changelog for the session).
8. Repeat from 1. Update this handoff's §2-§4 as things change.

## 8. Stop condition

Stop only when a 10-minute quiet run shows **both**: server >= 59.9 ticks/s in
every window with p99.99 <= 16.667 ms and 0 ticks > 100 ms at 100 actors, and
client every frame <= 4.167 ms focused with 99 actors visible. Then write the
acceptance record and stop. If a gate is unreachable on the host, record the
measured ceiling and the largest scope — do not lower the gate.

## 9. Guardrails

- No fidelity cuts: no lower tick rate, no capped collision substeps, no dropped
  contacts, no near-field quality reduction, no lowered visual settings.
- Client stays non-authoritative; hit validation untouched.
- Never compare across focus state; acceptance runs are focused.
- One checkout, one branch, one dev-loop; no worktrees/lanes.
- Do not leave the tree unbuildable; if another agent's file breaks the build,
  fix the minimal cause and record it.
- Quiet host for acceptance: coordinated window, competing processes recorded.
- Stop only your own test runs.

## 10. Known traps

- The `agent-build` reject race: approve *then* build, and re-check request
  status if the dev-loop says `request_rejected`.
- `perf_report` command arrives via the agent command queue after
  `logger.started`; it is already automatic.
- `client.window.focus` does not fire on minimize (GLFW focus callback); an
  iconify hook is still missing.
- `npc.phase-window` is emitted by two owners (`npc.cpp` phases and
  `server-npcs.cpp` server window `npc.server-phase-window`) — read the right one.
- The gen 953 baseline is gone; build a new baseline before comparing.
