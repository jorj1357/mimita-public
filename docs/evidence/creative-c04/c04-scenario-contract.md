# C04 shared creative infrastructure scenario contract

Status: source/offline model implemented and offline-verified; console/Lua
bindings and runtime scenarios are pending the next combined creative train.
No runtime, Gate 1, or Gate 2 claim is made here.

## Offline verification (already runnable)

- `python devscripts/module_verify.py creative_c04`:
  shared property/keyframe/interpolation model, capability matrix, quaternion
  nlerp/slerp, cubic Bezier curves, custom Lua interpolation contract,
  round-trip/replicate canonical hashes, copy/paste/undo-redo snapshots,
  rational clocks across 24/60/120/240 fps, speed-ramp reference case,
  freeze/reverse/catch-up/resync and discrete event boundary sampling.
  Current result: 206 checks, 5/5 mutants detected, passed.
- `python devscripts/module_verify.py creative_c04_timeline`:
  timeline tracks/clips/markers, move/copy/paste/ripple close-gap, local
  view-state separation from durable hash, and property-track evaluation at
  timeline-mapped source time. Current result: 52 checks, 3/3 mutants detected,
  passed.

## Runtime scenario contract for next combined creative train

Owner: `creative-kernel-agent2` (C04). Proposed console/Lua entry points reuse
the C01 operation envelope and C02 registry rather than a second pipeline:
`creative property ...` / `creative timeline ...` (or C01 `submit` operation
types `property.keyframe.*`, `timeline.*`). Confirm names with Agent1 before
binding.

Required events (existing proposed contract names):
- `creative.keyframe.created`, `creative.keyframe.updated`,
  `creative.keyframe.deleted`, `creative.keyframe.evaluated`
- `creative.timeline.seek_completed`
- `creative.operation.requested/validated/authorized/accepted/applied/persisted`
  for every durable keyframe/timeline edit
- `creative.operation.rejected` with reason code for invalid target/time/value/
  mode, duplicate keyframe or overlapping clip

Prohibited events:
- accepted/applied/persisted emitted for invalid keyframe mode/type, duplicate
  keyframe time, stale base revision, unauthorized author, or overlapping clip
- view-state change (selection/playhead/zoom/tool) mutating canonical hash or
  emitting a durable operation event

Scenario assertions:
- A-KF-01..07: create camera/transform/audio keyframes at exact time with
  value and interpolation; evaluate exact key value (tolerance 0), linear
  tolerance 1e-6 relative; capability matrix rejects unsupported modes;
  Bezier curve edit visible and undoable; custom Lua interpolation validates
  determinism/serialization/sandbox.
- A-TIME-01..05: rational identities 60 Hz source across 24/60/120/240 fps;
  reference case source advances exactly 0.25 s during timeline 4.0-4.5 s with
  linear speed 1->0; freeze/reverse/catch-up/resync alignment; discrete event
  fires once at exact recorded source boundary at every output fps; changing
  output fps does not change source/time mapping or event order.
- A-CAM-01..04: shared camera position/rotation keyframe tracks evaluate and
  round-trip; rotation interpolation stays normalized; camera keyframe visible
  in editor inspector/curve widget; undo/redo author-scoped through C01.
- A-TL-01..04 (C04 timeline extension): insert/delete/move/copy/paste clips
  and markers; ripple close-gap; save/reopen/replicate identical hash; local
  selection/playhead/zoom/tool never enters durable hash.

Mutation tests:
- M-KF-01 wrong target/time/value/mode detected (offline: detected)
- M-KF-02 exact-key discontinuity detected (offline: detected)
- M-KF-03 custom Lua nondeterminism/type/serialization detected (offline:
  detected)
- M-TIME-01 accumulated double drift detected (offline: detected)
- M-CAM-01 quaternion midpoint norm/interpolation detected (offline: detected)
- M-TL-01 overlap, M-TL-02 view-in-hash, M-TL-03 ripple detected (offline:
  detected)

Visible scenarios V-SINGLE-02/03/11/06/07/08 remain the target once existing
replay/animation/map editor widgets and camera gizmos are wired to these
shared owners. Existing behavior preservation is verified by regression tests
T-KF-01..03, T-TIME-01, T-CAM-01, T-GUI-01..02 in the next train.

## Reference case numbers

Timeline 0..4.0 s: speed 1.0, source 0..4.0 s.
Timeline 4.0..4.5 s: speed linearly 1.0->0.0, source integral
(1+0)/2 * 0.5 = 0.25 s, so source at 4.5 s is exactly 17/4 s.
Timeline 4.5..5.5 s: freeze holds source 17/4 s.
Timeline 5.5..6.0 s: catch-up speed 7/2 restores source=timeline=6.0 s at
timeline 6.0 s without altering committed source mapping before 4.5 s.

## Implemented integration surface (2026-12-16, pending next combined build)

- Console (all through `creative` command -> C01 `submit` unless read-only):
  `timeline-create`, `track-add`, `clip-add`, `clip-move`, `clip-delete`,
  `marker-create`, `marker-move`, `marker-delete`, `remap`, `property-define`,
  `keyframe <insert|update|delete|move>`, `evaluate`, `seek`.
- Lua global `creative.*` (same operations): `property_define`,
  `property_keyframe`, `timeline_create`, `timeline_track`, `timeline_clip`,
  `timeline_marker`, `timeline_remap`, `evaluate_property(opts, fn?)`,
  `timeline_seek(opts)`.
- C02 native capabilities registered from `creative-service.cpp`:
  `creative.hash`, `revision`, `info`, `state`, `history`, `fork`, `set_view`,
  `migrate`, `list`, `property_define`, `property_keyframe`, `timeline_create`,
  `timeline_track`, `timeline_clip`, `timeline_marker`, `timeline_remap`,
  `evaluate_property`, `timeline_seek` (existing C03 config lua entries such as
  `creative.submit` are preserved; no duplicate names).
- Runtime scenarios:
  `devscripts/scenarios/creative_c04_demo_v1.json` (console + C02 visible demo,
  all nine required steps with exact numeric assertions),
  `creative_c04_reload_v1.json` (separate-process reload proof),
  `creative_c04_lua_v1.json` (Lua parity/hash + custom Lua determinism and
  sandbox rejection + C02 capability called).
- Run order after dedicated combined build: demo -> reload -> lua; demo must
  precede reload and lua because reload opens `c04_demo` and lua runs
  `creative verify-parity c04_demo c04_lua`. Existing C01 console/lua/
  persist_write/persist_reopen scenarios remain required.

## Runtime evidence status (gen1319, 2026-12-16T04:38Z)

- PASS `creative_c04_demo_v1` run `20261216_043626`: 41/41 assertions,
  execution_complete=true, result
  `logs/2026-12-16/20261216_043626/scenario-results/creative_c04_demo_v1-scenario-creative_c04_demo_v1-e4e2a27c.json`.
  Verified values: linear midpoint 10; cubic-bezier midpoint 6.307136;
  quaternion slerp y 0.195090; nlerp y 0.187365; seeks source_time
  4/1 -> 17/4 (ramp 4.5 s, output frame 108) -> 17/4 (freeze 5 s) -> 6/1
  (catch-up 6 s) and reverse clip2 19/2 (7.5 s, frame 180); markers created/
  moved/deleted; undo/redo c04-k0-cubic; C02 validate_ok plus native
  creative.evaluate_property/timeline_clip describe/list/call; no rejected ops
  or crash.
- PASS `creative_c04_reload_v1` run `20261216_043659`: 6/6 assertions,
  separate process reload exact key 20 and seek values 17/4/17/4/19/2.
- FAIL then fixed `creative_c04_lua_v1` run `20261216_043717`: scenario used
  JSON square-bracket segments in Lua source, and `creative-lua.cpp` flat
  option tables were ignored because `OperationRequest::args_json` defaults to
  `{}`. Fixed script to Lua table syntax and added `hasExplicitArgs` in
  `luaRequestFromTable`; build-note `c178d45a1ab5` queued before save. Lua
  parity/custom interpolation rerun pending next build.
