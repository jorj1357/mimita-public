# Lane C1 — NPC observation telemetry (`npc.window`, budget, observer bundle)

## Task

- Task ID: work-ea9e887c6995
- Session ID: session-6b90a66444eb
- Owner: server-tick (Lane C continuation of npc-server-perf)
- Focus: issue-879697346dab (also issue-067bf728d818 lane umbrella)
- Summary: implemented the first compiled slice of the tiered NPC observation
  contract: batched `npc.window`, `npc.telemetry-window` journal budget,
  change-edge reversal/stuck/path events, `payload.cart-summary`, folded
  `payload.npc-home`, trimmed `payload.cart-trace`, and the
  `events-query.py`/`npc-observe.py` observer tools.
- Status: code complete; build and runtime proof recorded below.
- Date, time, timezone: 2026-12-06T19:40:00+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1 (shared working tree;
  this lane's edits are uncommitted like the rest of the checkout)

## User direction and durable record

- User asked to take the Lane C handoff and then answered the scope question
  with "yes do all that , 1. ok, 2. confirm", accepting C1-only (telemetry)
  scope and the handoff correction. Exact text is in user context and the
  issue thread.
- Spec decisions were written to
  `docs/specs/npc-behavior/npc-behavior.md` §19 (implementation status, owner
  map, decision log) instead of leaving them in chat.
- Lane handoff
  `docs/handoffs/2026-12-06-lane-c-server-tick.md` gained a correction: its C1
  column list was a paraphrase; R-NPC-TELEMETRY-02 is authoritative.

## What changed

- `src/network/server-npcs.cpp` — new `emitNpcObservationWindow` at the existing
  1 Hz budget boundary: one `npc.window` with fixed `cols` and one row per living
  NPC (`R-NPC-TELEMETRY-02`), plus `npc.telemetry-window` (bytes, events,
  events/s, window bytes, MB/min, budget, per-window top types),
  `npc.telemetry.budget-exceeded`, and change-edge `npc.path-progress`,
  `npc.reversal`, `npc.corner-stuck` with a 10-position trail. Reversal and
  net-2s history is a telemetry-only side table; the `Npc` layout and the
  simulation are untouched.
- `src/network/server-gamemode.cpp` / `.h` — `payload.cart-summary` at 1 Hz;
  `payload.npc-home` folded into `npc.window`; `payload.cart-trace` per-actor
  rows trimmed to `id/dz/in_volume/flags`; two read-only accessors
  (`serverPayloadRouteDistance`, `serverPayloadReturnActive`) so the NPC writer
  reuses the route projection and return latch.
- `src/debug/journal-telemetry.h` (new) + `src/network/server-npcs.cpp` — the
  telemetry settings type and a DLL-local mtime-cached reader of the
  `config/debuglogger.json` `telemetry` block. `StructuredLogger` is resident
  (EXE) and is not part of the hot DLL link, so the window writer cannot call
  new logger symbols; the resident-side implementation in
  `src/debug/structured-log.cpp` remains but is not used by the DLL. Per-type
  byte rankings stay offline in `events-query.py --stats`.
- `config/debuglogger.json` — `telemetry` block: `npc_window_hz=1`,
  `npc_journal_mb_per_minute=1.5`, `npc_ring_seconds=20`,
  `npc_deep_slice_seconds=10`, `npc_reversal_net_m=1.0`,
  `npc_reversal_window_s=10`, `npc_stuck_progress_m=0.5`.
- `devscripts/events-query.py` — bytes/min in text and JSON, per-type MB/min,
  and `iter_records()` as the single journal streaming primitive.
- `devscripts/npc-observe.py` — new bundle tool (summary.md, actors.csv,
  topdown.txt/html, route-profile.txt, cart-summary.json, events-10s.jsonl).

## Rule trace

- `R-NPC-TELEMETRY-01` (tiered journal + 1.5 MB/min budget + telemetry window)
- `R-NPC-TELEMETRY-02` (batched `npc.window`, fixed columns)
- `R-NPC-TELEMETRY-03` (change-edge failure/decision events)
- `R-NPC-TELEMETRY-05` (fold `payload.npc-home`, trim `payload.cart-trace`,
  one source per quantity)
- `R-NPC-TICK-WINDOW-01` measurement ownership is unchanged; this change adds no
  second rate or occupancy source.

## Measured baseline

- Direct, pinned run `20261206_170635` (EXE build
  `2026-12-06T14:16:35.666221Z:904e74fb...`, game generation 1065, Payload on
  `mimita-pipes`, 24 actors). Server journal 1,442,168,981 bytes over 3,637.1 s
  = **22.69 MB/min**; 1,522,633 events.
- Persisted report: `.dev/evidence/npc-telemetry-baseline-20261206_170635.json`.
- Largest families: `npc.technique` 4.13 MB/min, `npc.movement-metric` 2.22,
  `server.projectile.tick-cost` 2.06, `anim.state.changed` 1.47,
  `npc.nav.result` 1.07, `npc.collision.fall-sample` 1.04,
  `server.damage.policy_check` 1.02, `payload.cart-trace` 0.59,
  `payload.npc-home` 0.49.
- Consequence: C1-owned removals (~1.08 MB/min) cannot reach the 1.5 MB/min
  budget alone. The measured split and the remaining owners are recorded in the
  issue and §19 "Implementation status"; no budget number was lowered.

## Build evidence

- Request 475 (`build-request-edf765976323`) attempt
  `game-dll-20261206T193056617604Z-b399d6`: **failed by the 1080 s supervisor
  cap**, not by a compile error. 205 of 278 stale TUs compiled, 0 failed TUs,
  nothing published; `build/game/current.json` stayed generation 1071.
- Coverage: only `server-npcs.cpp` and `structured-log.cpp` of the six requested
  paths were in the snapshot; `server-gamemode.cpp` was saved after the
  snapshot. The attempt also merged five other agents' sources, so it was an
  oversized shared rebuild.
- Postmortem (`game-dll-20261206T193056617604Z-b399d6.json`): max per-TU
  `queue_wait` 981.2 s (mean 477.4 s), peak CPU 100 %, mean 93.94 %, min free
  RAM 239.2 MB, job count oscillating 1–8 (85 capacity changes) alongside
  failing requests 474/476. Largest cause: worker starvation from concurrent
  builds/tests, not this code.
- Follow-up: no retry while another request is building; the next request will
  carry the measured fanout (34) and a realistic expected time, and pin a
  generation that actually contains the changed paths.
- Attempt 477 (`game-dll-20261206T195045197076Z-f37bb2`) failed in 127.9 s on a
  compile error in `server-gamemode.cpp`
  (`'PayloadRuntime' has no member named 'checkpointReached'`; the field is on
  `PayloadTickResult`). That line was already corrected in the shared tree
  before the next attempt.
- Attempt 479 (`game-dll-20261206T195533094784Z-498771`) compiled the changed
  TUs and failed at link: `undefined symbol:
  MimitaTelemetry::npcTelemetryConfig()` /
  `journalEventTypeStats()`, referenced by `server-npcs.cpp`. Cause: those
  functions were defined only in resident `src/debug/structured-log.cpp`, which
  is not in the 730-TU hot DLL link. Fix: the hot module now resolves the
  settings itself (`npcTelemetrySettings`) and emits an empty `top_types` with
  `top_types_source`; no new resident symbol is referenced.
- Fix verified: attempt `game-dll-20261206T200955366332Z-257463` (request 482,
  client-ai) **published generation 1076** in 224.5 s (compile 174.4 s, link
  22.1 s). `server-npcs.cpp` compiled; `server-gamemode.cpp` was already compiled
  in the previous attempt's cache; link succeeded, so the telemetry symbols are
  resolved inside the hot module. `build/game/current.json` advanced 1071 → 1076.
- Earlier unrelated friction: request 474 (payload-pose-fix) also hit the same
  1080 s cap at 82 TUs with no compile error.

## Runtime evidence

- Pinned 24-NPC Payload run `20261206_202843` (another agent's perf run, read
  only): EXE `2026-12-06T19:03:00.569282Z:932e...`, game generation **1078**,
  map `mimita-pipes`. Server journal
  `logs/2026-12-06/20261206_202843/server-01/events.jsonl`, 555.3 s,
  91.5 MB = 9.88 MB/min.
- `npc.window` 444 events; columns exact and stable; rows equal the reported
  living count in every window. `npc.telemetry-window` 444,
  `payload.cart-summary` 576, `payload.npc-home` 0.
- Edge events on that run: `npc.corner-stuck` 1423, `npc.reversal` 905 — many
  actors were off level or reversing, consistent with the known payload NPC
  issue.
- Pinned owned run `20261206_205152` on generation **1080** (the build that
  contains the disk-budget fix): visible, `mimita-pipes`, 24 actors,
  EXE pinned. Server journal 21.4 MB over ~98 s. `npc.window` 75,
  `npc.telemetry-window` 75 (1:1), rows equal living NPCs, columns exact,
  `payload.npc-home` 0, `payload.cart-summary` 93.
- Budget on generation 1080: 75/75 windows measurable, `bytes` 0 only on the
  first startup window, `bytes_per_minute` 8.5–12.2, `budget_exceeded=true`
  whenever above 1.5. The scene is still **6–8× over the 1.5 MB/min budget**;
  the remaining families and owners are below. The run was stopped by this lane
  after verification.
- Bundles: `.dev/bundles/20261206_202843` and `.dev/bundles/20261206_205152`
  (`summary.md`, `actors.csv`, `topdown.txt/html`, `route-profile.txt`,
  `events-10s.jsonl`, `cart-summary.json`). The gen-1080 bundle lists 24 actors
  and 23 suspects, e.g. npc 1004 `dz -60.4 m`, npc 100009 4 reversals/10 s.
- Cadence: median window 1.25–1.29 s (~46–48 Hz) on the loaded host; the window
  is gated by the 60-tick boundary, so wall 1 Hz is owned by
  `R-NPC-SERVER-60HZ-01`, not a separate timer.
- Human visual acceptance is not claimed; the runs overlapped other agents'
  builds and scenes, so this is not a controlled quiet-host measurement.

## Validation and limits

- `python -m py_compile devscripts/events-query.py devscripts/npc-observe.py`
  passes.
- Synthetic bundle self-test (`.dev/tmp/npc-observe-synth`): produced all six
  bundle files and named the stuck actor from `reversals_10s` + blocked flag.
- `python devscripts/check-control-coverage.py` and
  `python devscripts/check-reference-coverage.py` exit 0.
- `python devscripts/packet_registry_codegen.py --check`: `ok packets=82`.
- Verification script `.dev/tmp/verify-npc-telemetry.py`:
  - `20261206_202843` (gen 1078): PASS present/columns/rows/npc-home-absent/
    cart-summary/telemetry-window.
  - `20261206_205152` (gen 1080): PASS the same core checks plus
    `budget measurable` (75/75 windows, last 8.51 MB/min).
  - FAIL and documented: 1 Hz wall cadence on the loaded host (median
    1.25–1.29 s, ~46–48 Hz), and the 1.5 MB/min budget itself (the scene is
    6–8× over; the reduction owners are listed above). No budget number was
    lowered to pass.
- No constant tuning; no second rate/occupancy source; no edit to Lane B, D, or
  client files. Reversal/stuck thresholds are config-owned proposed numbers.
- Not yet claimed: visual acceptance and the 5-minute budget pass.

## Decision record

- Problem/evidence: a 24-NPC payload run wrote 22.69 MB/min and the useful facts
  were buried under per-tick families; the spec's 1.5 MB/min budget needs a
  batched window plus retirement of duplicate per-actor records.
- Options considered: (a) add the telemetry fields to `StructuredLogConfig`
  (rejected: `structured-log.h` has 378 dependents, so a near-full rebuild for a
  telemetry field); (b) put reversal history in `Npc` (rejected: edits Lane B's
  header/simulation layout for a read-only observation); (c) emit per-actor
  `npc.path-progress` at 1 Hz as the spec's first draft said (rejected: it
  duplicates the `npc.window` columns and violates the one-source rule);
  (d) implement the batch tier, a change-edge failure tier, and a separate
  telemetry header/config block (chosen: smallest correct slice with a 36-TU
  rebuild).
- Chosen option: (d), with the budget and thresholds in
  `config/debuglogger.json`, and the remaining top journal families handed to
  their owners with measured MB/min.
- Falsifiable check: on the pinned `mimita-pipes` 24-NPC scene, `npc.window`
  appears once per second with exactly one row per living NPC and the declared
  columns; `payload.npc-home` is absent; `events-query --stats` reports MB/min;
  `npc-observe.py --bundle` names a stuck actor with route/cart/dz/reversal and
  a blocker without reading the raw journal.

## Follow-up owners

- Lane B `npc-arrival`: demote `npc.technique`, `npc.movement-metric`,
  `npc.nav.result`, `npc.attack-gate`, `npc.slope-probe`; expose the
  target-decision reasons and per-actor shot/hit counters for
  `npc.target-decision`/`npc.engage-summary`.
- Lane C `server-tick`: `server.projectile.tick-cost` (2.06 MB/min) once the
  `server-projectiles.cpp` lease is free.
- Client/Agent 1: `anim.state.changed` (1.47 MB/min).
- Physics/collision owner: `npc.collision.fall-sample`,
  `collision.capsule-world.solve`.
- Server combat owner: `server.damage.policy_check`.
