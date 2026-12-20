# Tick Rate Rule (Hard Rule)

All gameplay collision, damage, and physics MUST run at the fixed 60Hz tick rate, never per-frame. The game uses `constexpr double kClientFixedDt = 1.0 / 60.0` in `engine-tick-combat.cpp`. Running collision per-frame means:
- Low-FPS devices get fewer collision checks (unfair disadvantage)
- High-FPS devices get more collision checks (unfair advantage)
- Gameplay behavior varies by hardware

Weapon collision, NPC overlap detection, damage application, and knockback MUST use the tick accumulator pattern:
```cpp
const float tickDt = 1.0f / 60.0f;
const uint32_t ticksThisFrame = std::max(1u, (uint32_t)std::round(dt / tickDt));
for (uint32_t t = 0; t < ticksThisFrame; t++) {
    // collision + damage logic here
}
```

Never run collision logic in the raw render loop without tick quantization.

# VSync Policy (Hard Rule — Never Override)

VSync is **forced OFF globally** and must never be re-enabled. This is a permanent performance constraint.

## Rules

1. **Never call `glfwSwapInterval(1)` anywhere in the codebase.** Every call must be `glfwSwapInterval(0)`.
2. **Never write `mVSync = true`** in any file (Renderer, VideoSettings, FramePacer).
3. **Never add a UI toggle, slider, or terminal command that enables VSync.**
4. **Never read `"vsync": true` from config and apply it.** Config loads must override any stored vsync value to `false`.
5. **Never add command-line flags that control VSync.**
6. **Never skip the software frame pacer** (`FramePacer::endFrame()`) by claiming "VSync handles pacing."
7. **Fullscreen/window transitions must always call `glfwSwapInterval(0)`** after `glfwSetWindowMonitor`.
8. **Any code path that calls `Renderer::setVSync(true)` must be blocked** with a `[VSYNC] BLOCKED` log.

## Why

VSync adds 16-29ms of driver-level stall per frame (measured at the Swap scope). The engine uses a software frame pacer (`FramePacer::endFrame()`) with `maxFrames` to control frame rate. VSync is incompatible with the 240 FPS working target (about 4.167 ms per frame) and with consistent frame pacing.

## Enforcement Points

- `Renderer::setVSync()` — always calls `glfwSwapInterval(0)`, logs `[VSYNC] BLOCKED` if `on==true`
- `Renderer::applyVideoMode()` — always calls `glfwSwapInterval(0)` after monitor changes
- `Renderer::forceVSyncOff()` — explicit force-off with reason logging
- `VideoSettings::setVSync()` — forces `mVSync = false`, logs blocked attempt
- `VideoSettings::load()` — overrides JSON `"vsync": true` to `false`
- `VideoSettings::save()` — always writes `"vsync": false`
- `FramePacer::setVSync()` — forces `mVSync = false`, logs blocked attempt
- Settings menu — shows "VSync: OFF (forced)" with no toggle
- Terminal `vsync` command — logs blocked, refuses to enable
- Boot sequence — loud `[VSYNC] FORCED OFF` log confirming state

## If You Think You Need VSync

You don't. Use `maxFrames` in the terminal or settings to cap FPS. If the frame rate is unstable, fix the frame pacer or reduce render cost — do not add VSync.

# Performance Rules

## Long-horizon actor scale goal — 2026-11-30

The aspirational target is **1,000,000 concurrent actors in one
server-authoritative logical session**, with the existing client target of
240 FPS and authoritative server target of 60 Hz sustained at their stated
99.99% gates. This is a goal, not measured capability or a capacity promise.
The meaning of “one server” (one logical session vs one OS process) and the
human/NPC mix are unresolved; track the target under
`issue-ac8e7ff695f5` before treating it as a benchmark workload.

For the report that looking toward NPCs lowers FPS, use a matched live
comparison before assigning a cause: same build, map, active NPC count,
workload, camera, and sample duration; compare facing the NPC group with facing
away. Record visible and submitted/culled actor counts, per-frame timing and
render scopes, CPU/GPU load, and matching server tick data. `npcs_active` alone
cannot distinguish rendering cost from simulation or animation work. Keep the
user's report as an observation until such a pinned comparison exists.

Evidence/context: `ctx-ac600809297f`; `issue-549680e53b26`;
`issue-8bfc1ca56222`; scale target `issue-ac8e7ff695f5`.

## Device range and frame-time goals

The engine should remain usable on low-power computers, including systems
where the player cannot replace or upgrade hardware. Performance decisions
must be based on measured frame-time and simulation costs on representative
devices, not total CPU utilization alone.

The fixed 60 Hz gameplay simulation remains authoritative regardless of render
rate. The working performance target is 240 FPS, about 4.167 ms per rendered
frame. Visible 240 FPS requires a display capable of 240 Hz; a 60 Hz display
cannot show the result. Record the target hardware, display refresh,
workload, frame count, and whether the measurement is CPU, GPU, or
frame-pacing limited.

999 FPS / about 1.00 ms remains an aspirational engineering target. It is not a
current gate, support promise, or reason to change gameplay tick rate. It does
not need to be measured for 240 FPS acceptance.

### R-PERF-CLIENT-240-01 — Client 240 FPS per-frame gate

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | rendered local client on the canonical 24-actor payload scene | client-perf; `src/perf/perf-frame.cpp` | the prior p99.99 wording | 2026-12-06 |

Good events: `performance.fps` with `frames_over_240_budget = 0` over
>=10,000 complete frames; `client.frame.gate` with `p99_99_ms <= gate_ms`,
`over_budget_percent = 0`, and `max_ms <= gate_ms`; zero `client.frame.hitch`
events. Bad events: any `over_budget` frame, any `client.frame.hitch`, or a
`p99_99_ms` above the gate.

Client frame acceptance is per-frame and stricter than the prior p99.99 gate:

- **Every rendered frame in the controlled acceptance window** must complete
  at or below 4.167 ms. A 239 FPS frame is a failure. There is no 99.99%
  allowance for this acceptance; the historical 99.99% figure is a minimum
  description, not the gate.
- A 144 Hz display does not change the render-throughput target: the client
  still renders uncapped and every frame must be at or below 4.167 ms.
  `visible_240` is false in that configuration; report the accepted result as
  **240 FPS render throughput**, not "visible 240". The render-throughput claim
  is `render_240 = (over_budget_count == 0 and sample_count >=
  min_frame_samples)`.
- Report `p50`, `p95`, `p99`, `p99.99`, max, every frame over budget, and the
  exact count/percentage over budget.
- Report frame-time jitter and spike history. Consistency is the primary
  result; a high average must not hide a stutter.
- Do not use an average FPS or a one-second-window average as the acceptance
  gate. One-second `performance.fps` records remain diagnostics only.
- Do not lower visual quality to satisfy the target. If the measured hardware
  ceiling is below 240 FPS, report the ceiling and the largest measured scopes.
- A visible 240 FPS claim is invalid on a display that cannot present 240 Hz.
  Use a high-refresh display for visible acceptance and report a headless /
  offscreen engineering result separately.
- The 999 FPS aspirational target is reported separately and is not required.

UI work must add per-subphase scopes for layout, text measurement, font
rendering, draw, panels, HUD, overlays, and visible/culled widget counts. A
single `UI` timer is not enough to identify the expensive owner.

See [culling and work avoidance](culling-and-work-avoidance.md) for the
visibility/LOD/work-avoidance backlog.

Server tick acceptance is separate:

- The authoritative simulation remains fixed at 60 Hz.
- At least 99.99% of fixed ticks must complete at or below 16.667 ms under the
  stated workload. Over 10 minutes that permits only a few late ticks.
- Zero hard snapshot timeouts and zero `performance.server-tick-stall` entries
  above 100 ms.
- Server correctness wins over client frame rate whenever they conflict.

The one-second-window wording in older handoffs and archived hot-reload notes
is superseded by the per-frame client gate above. Runtime evidence still records
the workload, duration, hardware, and build/generation identity.

Before a multi-core redesign, profile per-thread CPU use and the critical path.
Low total CPU use does not prove that only one core is used: one saturated
thread can be a small fraction of total utilization on a many-core device, and
GPU or frame-pacing limits can also constrain frame rate. Parallelize only
work with independent ownership and deterministic inputs; preserve fixed-tick
collision, damage, and physics ordering.

Prefer:

* predictable execution
* cache-friendly structures
* simple data flow
* low allocation counts
* low memory usage

Measure before optimizing.

But when two implementations are equal:

prefer the simpler and faster one.

Avoid architecture that exists only for abstraction.

Abstractions should earn their cost.


## Grenade hazards and NPC rush budget (2026-11-01)

NPC smoke/fire/darkbang/frag hazard awareness uses one reusable per-tick hazard
snapshot. Do not rescan all collision triangles or all projectiles per NPC per
query. The snapshot is built once per fixed tick, reused by all NPC perception
and utility calls, and must avoid hot-loop allocations.

Smoke line-of-sight blocking reuses the existing LOS ray and a bounded volume
segment test. It must not become a second full collision query.

Fun Counter Strike rush reuses the existing navigation route and shared
movement/dash/jump inputs. It must not add a parallel mover, per-tick heap
allocation, or an extra physics pass.

## Pending performance validation — 2026-11-08 lane pass

Status: `CODE ONLY` / `NEEDS RUNTIME`. These are known blockers, not accepted
results.

### Server 60 Hz with 19 NPCs

- Observed: one fixed tick took 7,700 ms; `npc.phase-window` recorded 7,587.9 ms
  for 62 NPC updates.
- First divergence: the NPC navigator. `npc.slow-update` for actor 1008 shows
  `navigator_ms=7,559.7`, while `path_ms=12.1` and
  `target_selection_ms=0.096`.
- Cause: one navigator update is doing roughly 7.5 seconds of work per NPC. The
  new NPC target/attack/dash policy is not the measured cost.
- Ideal fix: add sub-stage timing inside `NpcNavigator`, identify the 7.5 s
  operation, cache/reuse it instead of rebuilding per NPC, and bound the
  per-tick navigator work to the 60 Hz budget.
- Required evidence: 19 NPCs, FunWorld3, Payload, sustained 60 Hz window;
  `npc.slow-update`, `npc.phase-window`, and
  `performance.server-tick-stall` in the lane journal.

### Client 240 FPS

- Status: `NEEDS RUNTIME`. It cannot be measured honestly while the server is
  stalled at 0.2 Hz.
- Ideal fix: after the server holds 60 Hz, measure client frame slices and fix
  the largest frame scopes first. Target consistent frame times, not a peak
  number.

### Connection and hit-authority impact

The 0.2 Hz server also blocks client join and hit-claim validation. See the
networking and contact-authority specifications for the separate acceptance
items.


## Measured client frame budget — 2026-11-15

Current client runs still miss the 240 FPS / approximately 4.17 ms frame target.
Two steady 60-frame windows in run `20261115_005633` showed:

- 100% of frames over 4 ms on both measured clients;
- average frame times of about 10–50 ms;
- p95 of about 15–128 ms;
- max of about 64–242 ms.

The largest measured scopes were `Simulation::Lifecycle`,
`ActorPairCollision`, `Setup::HotReloadDLL`, `Combat::PostWeaponContainment`,
shadow rendering, UI, and swap. `Rendering::Actors::Cosmetics` was about 0.1 ms
CPU in those windows, so cosmetics are not the measured primary CPU cost.

Required next evidence: a steady 60-second sample after the hot client frame
stops stalling, with GPU timing when available, plus an A/B test with cosmetics
disabled. Do not treat a cosmetic-only change as proof that the FPS issue is
fixed. The acceptance calculation is per-frame; the sample duration is not a
window-average gate.


## Always-on 1 Hz FPS journal event (2026-11-15)

`PERFORMANCE_FRAME` remains the rich 1-second frame record. Add a compact
`performance.fps` event at the same boundary containing at least: `fps`,
`avg_frame_ms`, `p50_frame_ms`, `p95_frame_ms`, `p99_frame_ms`,
`max_frame_ms`, `frame_budget_ms`, `frames_over_budget`, `npcs_active`, and
`effects_alive`.

Tradeoff: per-frame FPS logging would add I/O and distortion. The event is
aggregated over one second and rate-limited to one record per second; it is not
a substitute for a frame profiler. It is always emitted at `Important` under
the `performance` category so a live reader can see FPS change over time.

## NPC decision cadence and server tick budget (2026-11-17)

Server NPC movement, collision, damage, and authoritative physics remain on the
fixed 60 Hz tick. NPC sensing, target selection, navigation replanning, and
state decisions may be staggered across ticks so each NPC thinks every third
tick while every NPC still advances physics every tick. This spreads decision
work without lowering the authoritative simulation rate.

Staggering is a server budget tool, not a license to run collision, damage, or
physics below 60 Hz. Evidence must show `actual_hz` near 60 and separate NPC
phase costs (`sense_ms`, `npc_ms`, `navigator_ms`, `physics_ms`) so a stalled
tick is attributed to its owner.

Server NPC physics reports its own sub-stages: `physics_config_ms`,
`move_pre_ms`, `collision_ms`, `move_post_ms`, `facing_ms`, `animation_ms`,
`aim_ms`, and `pose_containment_ms`. When a server tick exceeds 10 ms of NPC
presentation work, optional animation and aim for remaining idle NPCs may be
skipped; movement, collision, firing, and target-facing NPC animation remain
on the 60 Hz path. Idle server NPCs may animate at 30 Hz, while NPCs with a
target keep 60 Hz animation.

## FPS improvement ledger (2026-11-17)

Confirmed runtime improvements are tracked in
[`docs/features/performance/fps-improvement-ledger.md`](../../features/performance/fps-improvement-ledger.md).
A change is added only with before/after runtime evidence and a named owner.
Partial improvements and profiler-only cost reductions are labeled separately.

## Test-run visibility and performance overlay — 2026-12-02

Status: **IMPLEMENTED (harness only)**; placement/cascade/mute still pending.

- Every isolated test run (`--start-test-run`, `--start-test-client`) is
  **visible by default**: the client is launched with
  `MIMITA_AGENT_HEADLESS_GUI=0` and a normal, interactive game window. A human
  must be able to watch and take over the run. `--test-headless` is the only
  way to hide a run, and a headless run is **not** behaviour evidence.
- Every test client receives **`perf_report 2`** through its agent command
  queue as soon as the logger starts, so the compact 1 Hz performance overlay
  is on for the whole run without anyone typing it. Evidence:
  `dev-loop.command.delivered` with `perf_report 2`,
  `terminal.command.received`, and `performance.report` events.
- A visible run does not take foreground focus, and its window title must name
  the mode, actor count, agent, run id and visibility.
- Perf acceptance still requires one run at a time on a quiet host; visible
  runs through DWM are not interchangeable with headless numbers.

Proof already recorded: run `20261202_110804` (`window_visible: 1`,
`perf_report 2` delivered, 67 `performance.report` events in 55 s).

## Performance report overlay modes (2026-11-16)

The in-game performance report is specified in
[perf-report-overlay.md](perf-report-overlay.md). Mode 2 (compact, sampled at
1000 ms) is the default for sustained measurement. Mode 1 is live/full and is
diagnostic only. Mode 3 is full detail sampled at 1000 ms and redrawn from
cached lines. The report must expose its own `OVERLAY` cost and must emit a
1 Hz `performance.report` journal event while enabled.

## Payload live performance investigation start (2026-11-18)

The current user report is Payload on Fun World 3: client frame rate needs to
stay high while the authoritative server sustains 60 Hz with the active NPC
workload. Treat 240 FPS as the measured client target, not a promise that every
machine can reach it. Begin with a clean, identity-matched live run and record
the executable/build identity, map and mode, client/server instance IDs,
hardware, NPC count, sample duration, and journal paths.

Investigation order:

1. Establish a stable Payload baseline with the user's normal combat workload.
   Capture per-frame client timing and the compact `performance.fps` event,
   plus server `actual_hz`, fixed-tick durations, `performance.server-tick-stall`,
   and NPC phase/sub-stage timings. Use the compact performance report mode
   during sustained measurement; enable full detail only to inspect a named
   outlier. The client target is the existing 99.99% at-or-under-4.167-ms
   frame gate; the server target is 99.99% of ticks at-or-under 16.667 ms.
2. Identify the first over-budget client frame scope or server tick stage from
   that same run. Do not infer the cause from average FPS, total CPU use, an
   idle client, or one subsystem's cost alone. Attribute work before changing
   it, then compare an equivalent workload and retain the journal evidence.
3. Once server ticks sustain 60 Hz, remeasure client performance in connected
   Payload combat. Keep simulation correctness, collision, damage, and physics
   on the fixed 60 Hz path while reducing measured costs. A client-only idle
   result does not establish the target under gameplay.

This baseline is the first step for OGI-035; no new performance result or cause
is claimed by this plan. The related combat reports (NPC effectiveness and
stuck geometry, apparent low direct-hit damage, and floating character impact
marks) have separate behavior owners and should be diagnosed alongside the
performance sample without conflating their pass/fail evidence.

## Frame pacing contract — 2026-12-01

Status: **PROPOSED**, owner: client frame pacing (`src/video/frame-pacer.cpp`,
`src/engine/engine-tick.cpp`). No behavior change is claimed by this section
until the matching code and a pinned run exist.

### `maxFrames` semantics

- `maxFrames = 0` means **no cap** (`FramePacer::endFrame` does not sleep).
- Any finite value is an **engine cap**, not a display setting: the frame
  completes at `>= 1000 / maxFrames` ms because the pacer sleeps only the
  remaining time after the frame work.
- A correct cap adds **no jitter**: the pacer waits to a deadline and never
  sleeps a full target after already doing the work.
- UI presets: `60`, `144`, `240`, `Unlimited (0)`. The slider accepts `0..999`;
  `0` renders as "Unlimited".
- The cap cannot create FPS. If frame work exceeds the target, the result is
  `1000 / work` and the run reports `client.frame.cap.missed`. This is a
  workload failure, not a pacer failure.

### Frame profiles

| Profile | Target | Per-frame gate | Visual scope |
|---|---|---|---|
| Normal | 240 FPS (4.167 ms) | 99.99 % <= 4.167 ms, 0 > 8.334 ms, jitter p99.99-p50 <= 1.0 ms | full |
| Ultra performance | 1.0 ms | 99.99 % <= 1.0 ms, 0 > 2.0 ms | no shadows, post-FX, outlines, blood/decals; lowest LOD; far actors frozen |
| Uncapped | `maxFrames = 0` | measurement only; report `1000 / work` | as configured |

`144` is the recommended play cap when 240 is not held: 6.94 ms of headroom
makes it the cheapest consistency target. Visible 240 FPS still requires a
240 Hz display.

### Per-phase frame budgets (Normal)

The rows MUST sum to the frame gate (4.167 ms) or less. A phase can be under its
own budget while the frame misses the gate if the rows oversubscribe it.

| Phase | Budget |
|---|---|
| Simulation (fixed 60 Hz work amortized to the frame) | <= 1.0 ms |
| Render (world + actors + shadows, CPU submission) | <= 1.5 ms |
| UI/HUD | <= 0.5 ms |
| Presentation (animation, cosmetics, effects) | <= 0.75 ms |
| Present / engine overhead (`Swap`, `EngineTick` bookkeeping) | <= 0.417 ms |
| **Total** | **<= 4.167 ms** |

### Evidence contract

Good events:

| Event | When | Required fields | Proves |
|---|---|---|---|
| `client.frame.gate` | 1 Hz | frames, p50/p95/p99/p99.99/max ms, over_budget, jitter, target_ms, work_ms, sleep_ms, actual_ms, max_frames, profile | the frame distribution and the pacer's contribution |
| `client.frame.profile` | profile change | profile, target_ms, max_frames, display_hz | the run identity for the gate |

Bad events:

| Event | When | Means |
|---|---|---|
| `client.frame.over_budget` | a frame exceeds the profile gate | a budget miss; includes top self-time scopes |
| `client.frame.cap.missed` | actual frame time exceeds the cap by > 0.5 ms | the cap is not being held; workload or pacer defect |
| `perf.scope.saturation` | `MAX_SCOPES_PER_FRAME` is reached | profiling evidence is being dropped |

### Acceptance

- Normal: 10-minute steady window, every rendered frame in the window is
  `<= 4.167 ms` (99.99 % gate plus the hard max above), with the profile and
  display refresh recorded.
- Ultra: every frame `<= 1.0 ms`, same window rules.
- A cap test (`144` and `240`) shows `actual_ms` within `+/-0.2 ms` of the
  target while `work_ms` is below the target.
- The gate event must parse; a truncated payload is a failed run.

### Current state (facts, 2026-12-01)

- `FramePacer::endFrame` sleeps `remaining - 500 us` with no high-resolution
  timer; `timeBeginPeriod(1)` is absent. Targets below ~15.6 ms therefore
  overshoot to a timer tick, which is why `144` currently produces
  approximately 40-64 FPS while `999` (target 1 ms) usually does not sleep at
  all and shows the raw workload ceiling (200-400 FPS).
- `VideoSettings` and `FramePacer` both clamp `maxFrames` to `10..999`, so `0`
  is currently unreachable and `9999` is silently clamped to `999`.
- The 60-frame `performance.resource-window` record exceeds the 16 KB host log
  payload limit, is truncated by `host-log-bridge-module.cpp`, and lands in the
  journal as an unparsable `{"raw": ...}` field.

## Capacity target: 999 actors at 60 Hz / 240 FPS (2026-12-03)

Design target for jugger_horde: **999 total actors** (players + NPCs) at 60 Hz
server and a 240 FPS client, including when every actor dashes, shoots and runs
in the same second. This is a worst-case budget, not an average.

- Server: 60 Hz = 16.667 ms/tick, 99.99 % of ticks at or below it, zero ticks
  over 100 ms. At 999 actors the per-actor tick budget is ~16 µs; today NPC AI
  is ~120 µs/actor on a quiet host, so the owner must be ~7.5x cheaper.
- Client: 4.167 ms/frame at 240 FPS; the empty base frame must stay under
  ~2 ms and the per-drawn-actor cost under ~0.018 ms.

Required engineering (ordered): no per-actor allocations on the tick path
(scratch arenas), batched broadphase/contact with cached world trees, bounded
per-phase budgets with explicit deferral for presentation only, presentation
LOD that never touches authority, and instanced/batched remote rendering with a
reduced base frame.

Stress evidence: a scenario where all 999 actors dash/shoot/run at once, 10
minutes, must produce the same gate records (`performance.server-tick-window`,
`server.tick.rate`, `performance.fps`, `performance.report`) and pass the 60 Hz /
240 FPS gates or record the measured ceiling and the largest scope achieved.

### Decision log

- 2026-12-01 — `maxFrames = 0` is "no cap"; finite values are exact engine
  caps. Presets 60/144/240/Unlimited. Rationale: the current clamp makes the
  setting act as a sleep target, and users see 40 FPS at a 144 setting. Context:
  user request 2026-12-01; `issue-549680e53b26`.

## Juggernaut 60-second goal evidence — 2026-12-05

Status: **PROPOSED instrumentation contract**, owner review required before
implementation. This supplements the normal 10-minute performance acceptance
and does not replace or weaken it.

For the persistent Juggernaut Horde goal, the controlled client interval is at
least 60 continuous seconds after the match is active, on the actual rendered
client in a visible game window with `maxFrames = 0`. Do not use the
`--test-headless` path for this goal; the run manifest and live window must
confirm visibility before it counts as visual gameplay evidence.

Extend the existing once-per-second `performance.fps` record rather than
creating a duplicate frame event stream. Each record carries the run envelope,
effective frame cap, `window_start_steady_us` and `window_end_steady_us`, the
first and last frame sequence, `sample_count`, `sample_overflow_count`, and all
ordered `frame_samples_ms` values. The monotonic timestamps use the same host
clock as the server window records so the two samples can be matched over one
common interval. Keep the buffer bounded at 600 frames per record; any
overflow, missing sequence, duplicate, reordering, or truncated record
invalidates the interval. The report must establish at least 60 seconds of
common coverage and at least 14,400 complete frame samples; at higher measured
rates, the count must also be at least `240 * common_window_seconds`.

The completed report includes every frame duration, minimum and maximum,
sample count, and every frame over 4.167 ms. The one-second
`PERFORMANCE_FRAME` summary and 200 ms `performance.frame-slice` remain useful
diagnostics but do not prove this complete sample.

The collector must avoid synchronous JSON construction or file writes on every
frame. It batches a fixed number of samples and reports buffer overflow or
sequence gaps as a failed evidence window; it never silently drops values. The
measurement records display refresh and whether the window is the software
render loop or actual display presentation. A 144 Hz display may host the
visible rendered-client proof, but a 240 FPS software result must not be
reported as 240 frames presented by that display.

The goal-specific client gate is **every** recorded frame at or below 4.167 ms
throughout the common 60-second interval. Report the raw list and exact
over-budget frames, not only FPS averages or one-second percentiles. General
acceptance remains the 10-minute contract above.

### Decision log

- 2026-12-05 — Preserve every frame duration for the goal's 60-second uncapped
  rendered-client interval in a visible window, with sequence completeness and
  display refresh recorded. Do not accept a headless run as visual evidence.
  Rationale: current one-second and 200 ms summaries cannot establish the
  minimum frame rate or prove that no individual frame missed 4.167 ms.
  Context: `ctx-5aadcecb7a6f`, `ctx-6d7b7de88a7c`; issue
  `issue-549680e53b26`; persistent goal in the user's attached objective.
- 2026-12-05 — Store the ordered bounded samples and common-clock window bounds
  in the existing once-per-second `performance.fps` event. Require at least
  14,400 complete samples for 60 seconds at 240 FPS and reject overflow or
  sequence gaps. Keep the display presentation rate distinct from software
  render throughput. Rationale: independent review found that a sample list
  without a minimum complete count could pass on a truncated interval; reusing
  the existing event avoids a duplicate stream. Context: issue
  `issue-8bfc1ca56222`, review by `npc-phase1-proof` on 2026-12-05.

- 2026-12-05 — In the persistent Juggernaut goal, rendered-client 240 FPS and authoritative server 60 Hz are priority 1; the player/NPC geometry and networking regression is priority 2 and remains a required release gate. Rationale: the user explicitly ordered the performance objective first while retaining the collision/network check. Context: `issue-8bfc1ca56222`, `issue-d9a6456bcf78`, and persistent goal objective.

### Decision log (work distribution) — 2026-12-06

- 2026-12-06 — The Normal per-phase budgets MUST sum to <= 4.167 ms. The prior
  1.0 + 2.0 + 0.5 + 1.0 = 4.5 ms table could pass every phase budget and still
  miss the frame gate. Render is reduced to 1.5 ms, presentation to 0.75 ms, and
  a 0.417 ms present/overhead reserve is added. Rationale: run `20261205_235042`
  showed 100% of frames over the gate. Context: `ctx-0211b4e410ad`,
  `issue-549680e53b26`.
- 2026-12-06 — GPU offload MUST preserve visual parity; the GPU-driven claim is
  measured, not assumed (see
  `magic-wand-computational-architecture.md`). Context: `ctx-a3f94c7c9b85`.
- 2026-12-06 — The client target is **240 FPS render throughput with zero frames
  slower than 4.167 ms**, not a 99.99% allowance. The acceptance monitor is
  144 Hz, so `visible_240` is false and the accepted claim is "240 FPS render
  throughput"; the visible-240 rule remains for a 240 Hz display. The ratchet
  baseline keeps the accepted distribution and fails a regression even when the
  absolute frame still passes. Rationale: the user explicitly rejected the
  99.99% wording and wants every frame at or below 4.167 ms. Context: user
  directive 2026-12-06; `issue-8bfc1ca56222`; `R-PERF-CLIENT-240-01`.

- 2026-12-19 — Separate startup/loading from active-gameplay assertions in
  `devscripts/scenarios/tdm_projectile_performance_v1.json` by scoping timing,
  reliable delivery, projectile-log regression and pose-anomaly checks to
  `experiment` (boundary at the first step after setup). Startup loading
  (for example the 2.7 s first-frame spike at tick 27 in run
  `20261219_190518`) is not active gameplay evidence. Rationale: startup
  assertions previously masked or mixed with in-game timing failures; the
  experiment window now also requires `npc.shot >= 10` and
  `npc.projectile-created` so the measured workload is verified.
  Context: `issue-1c71e7c4bbfa`, run `20261219_184054`.

### R-PERF-SPIKE-REPORT-BOUND-01 — Spike report stays inside its stack buffer (2026-12-19)

- Owner: `perfWriteSpikeReport` (`perfBoundedAppend`) in
  `src/perf/perf-spike.cpp`.
- Good events: a frame at or above the spike threshold emits one
  `PERFORMANCE_SPIKE`; its `fields.message` is at most 8191 bytes and the
  client continues rendering without `process.crash`.
- Bad events: `PERFORMANCE_SPIKE` `fields.message` reaches 8192 bytes or more;
  stack write past `char msg[8192]`; allocator fault in the
  `perfAggregateScopes`/`Perf::endFrame` path.
- Decision log (2026-12-19): Bound every append with the remaining buffer size
  and stop advancing `pos` once the buffer is full. Chosen over enlarging the
  buffer or suppressing the report: the profiler is diagnostic, a bounded
  truncated report still names the frame and top scopes, and memory safety
  must not depend on the scope count. Falsifiable check: after a pinned run
  with `PERFORMANCE_SPIKE`, the report text before the appended
  `Allocation instrumentation:` suffix is at most 8191 bytes and the client
  has no `process.crash`. Context: `issue-3d8e64aefe02`; gen-1390 journals
  showed 8320-byte total `fields.message` values (8189-byte report body plus
  the separately appended 131-byte status suffix), and frames reached 195
  captured scopes; the guard is required for higher scope counts.

### R-PERF-SCOPE-THREAD-01 — Perf frame scopes belong to one owner thread (2026-12-19)

- Owner: `PerfScopeGuard` (`perfScopeOwnerForCurrentThread`),
  `perfAggregateScopes`, and `perfBindScopeThreadToCurrent` in
  `src/perf/perf-spike.cpp`; `Perf::beginFrame` claims ownership and
  `perfCaptureFrame` snapshots the scope count.
- Good events: `gPerfScopeCount` is unchanged for the duration of
  `perfAggregateScopes` and `perfCaptureFrame`; the `childInclusiveSum` vector
  size and the `entries` vector element count match; scopes created by
  non-owner threads (the in-process listen-server thread during editor playtest)
  are ignored; no `process.crash` while a listen server shares the client
  process.
- Bad events: scope count differs between vector allocation and aggregation
  loop; heap write past `childInclusiveSum`; allocator fault in
  `Perf::endFrame`/`perfAggregateScopes` after a `PERFORMANCE_SPIKE` or
  gameplay frame.
- Decision log (2026-12-19): Bind scope capture to the thread calling
  `Perf::beginFrame()` and drop scope guards, correlation push/pop, and scope
  data from other threads; snapshot `gPerfScopeCount` once before iterating.
  Chosen over a mutex around every scope guard (hot-path contention) and over
  lock-free ring capture (larger refactor with no current consumer): server
  threads have no frame-scope consumer, and per-thread data would duplicate
  large fixed arrays per worker. Falsifiable check: a run with an in-process
  listen server and the same Luau NPC playtest completes without
  `process.crash`, and the frame's captured scope count matches both the
  `childInclusiveSum` and `entries` counts. Context: `issue-3d8e64aefe02`
  06:09:30 crash minidump had `childInclusiveSum` = 157 doubles (1256 bytes)
  while the `entries` vector held 161 entries (5152 bytes); gen-1391 run
  20261219_150332 crash minidump had 167 doubles (1336 bytes) vs 170 entries
  (5440 bytes); both are editor-playtest runs where `listen-server-sim` shares
  the process.

### R-PERF-CLIENT-AI-NAV-01 — Client AI route work stays off the per-frame critical path (2026-12-19)

- Owner: `PlayerAiController::buildFrame` (`src/actor/player-ai.cpp`) and
  `NpcNavGraph::findRoutes` / `findOneRoute` (`src/npc/npc-nav-graph.cpp`).
- Good events: build one client AI input frame per `movementSimulationTick`;
  `player.ai.navplan` plans at the bounded interval (2/s at 60 Hz) with
  `maxActiveChunks = 0` (no global chunk build on the render thread), so
  `player.ai.navplan` `plan_ms` stays near zero and `Networking::BuildInput`
  never pays a chunk-build spike. Client movement uses the bounded local
  steering and traversal probes; server NPC navigation keeps its own graph.
- Bad events: repeated `player.ai.navplan` on the same tick, `plan_ms` above
  a few ms on the render thread, or `Networking::BuildInput` taking a large
  fraction of a frame while the client is otherwise idle.
- Decision log (2026-12-19): In run `20261219_202000` (gen 1401, Set 36),
  `PlayerAiController` planned 365 routes in 60 s (3.47 s total planning,
  max `plan_ms` 86.7 ms) because `goalMoved` bypassed the 30-tick interval and
  the caller was sampled every render frame; `Networking::BuildInput` reached
  28 ms. Caching the frame per simulation tick, requesting one route, and
  bounding the interval reduced run `20261219_205716` to 120 plans / 0.90 s
  (median 2.47 ms), but atomic resumed chunk builds still reached 20-54 ms
  (BuildInput max 54.7 ms). The final choice disables lazy graph chunk builds
  for the render-thread client AI (`maxActiveChunks = 0`, early return in
  `NpcNavGraph::findRoutes`) and uses the bounded local steering/probe fallback
  already present in `PlayerAiController`. Chosen over a background graph
  planner (world lifetime and locking require a larger ownership change) and
  over keeping atomic chunk builds (breaks the 4.167 ms client frame budget).
  Falsifiable check: next pinned Set 36 run shows `player.ai.navplan` `plan_ms`
  near zero, no client `BuildInput` chunk-build spikes, and live AI movement
  and combat workload remain present. Result: gen1406 run `20261219_210354`
  had 108 plans totaling 0.137 ms (max 0.0051 ms), 0 graph queries/deferred
  events, max `BuildInput` 7.69 ms, and 111 AI actions / 112 NPC shots.
