# C04 shared creative infrastructure interface publication

Status: source compiled and offline verified; runtime verified on generation
1321 (DLL sha256 57b60c72c684dd85b16f33ee12fd7708ee5e496f32df6515fea253df9a0a063e):
creative_c04_demo_v1 run 20261216_044404 PASS 41/41,
creative_c04_reload_v1 run 20261216_044436 PASS 6/6,
creative_c04_lua_v1 run 20261216_044453 PASS 23/23. Offline module tests:
creative_c04 211 checks/5 mutants PASS, creative_c04_timeline 52 checks/3
mutants PASS. No Gate 1/Gate 2 claim.

## Shared native owners (reuse; do not duplicate)

- `src/creative/creative-property.h/.cpp`: `PropertyType`, `InterpolationMode`,
  `PropertyTrack`, `PropertyKeyframe`, `BezierEasing`,
  `evaluatePropertyTrack`, keyframe edit primitives, validated built-in custom
  interpolators, `propertyTrackKey`.
- `src/creative/creative-time.h/.cpp`: normalized `Rational`, explicit clock
  domains/conversions, `TimeRemap` (speed ramps, freeze, reverse, catch-up,
  resync), discrete event boundary sampling.
- `src/creative/creative-timeline.h/.cpp`: `TimelineDocument`, tracks, clips,
  markers, ripple/move/copy/paste and separate `TimelineViewState`.
- `src/creative/creative-service.h/.cpp`: read-only `evaluateProperty` and
  `seekTimeline` helpers plus C02 native capability registration. Console,
  `luau_eval`, C03 editor applications and C02 dispatch all call this service
  or the same C01 operation pipeline.
- `src/creative/creative-kernel.h/.cpp`: durable C04 operations routed through
  `CreativeKernel::submit` with canonical state sections `properties` and
  `timelines`, journal/snapshot persistence and author-scoped undo/redo:
  `property.define`, `property.keyframe`, `timeline.create`, `timeline.track`,
  `timeline.clip`, `timeline.marker`, `timeline.remap`.

## Console `creative` subcommands

`timeline-create`, `track-add`, `clip-add`, `clip-move`, `clip-delete`,
`marker-create`, `marker-move`, `marker-delete`, `remap`,
`property-define`, `keyframe <insert|update|delete|move>`, `evaluate`, `seek`.
All mutating subcommands build the same C01 `OperationRequest` envelope as
`creative submit`.

## Lua global `creative.*` bindings

`property_define`, `property_keyframe`, `timeline_create`, `timeline_track`,
`timeline_clip`, `timeline_marker`, `timeline_remap` (option tables matching
C01 operations, optional flat args), `evaluate_property(opts, fn?)`,
`timeline_seek(opts)`. Custom Lua interpolation functions receive
`(from, to, t, id)`, are invoked twice for determinism, run inside the stripped
Luau sandbox and their outputs are type-validated.

## C02 native capabilities

Registered from `creative-service.cpp`: `creative.hash`, `creative.revision`,
`creative.info`, `creative.state`, `creative.history`, `creative.fork`,
`creative.set_view`, `creative.migrate`, `creative.list`,
`creative.property_define`, `creative.property_keyframe`,
`creative.timeline_create`, `creative.timeline_track`, `creative.timeline_clip`,
`creative.timeline_marker`, `creative.timeline_remap`,
`creative.evaluate_property`, `creative.timeline_seek`. Existing C03 Lua
entries `creative.create_project`, `creative.open_project`, `creative.submit`,
`creative.query`, `creative.undo`, `creative.redo` are preserved without
duplicate names.

## Events available to C06/C08/C09

`creative.property.defined`, `creative.keyframe.{created,updated,deleted,
evaluated}`, `creative.keyframe.evaluation_failed`,
`creative.timeline.{created,seek_completed}`, `creative.timeline.track.added`,
`creative.timeline.clip.{added,moved,removed}`,
`creative.timeline.marker.{created,updated,deleted}`,
`creative.timeline.remap.updated`, plus C01 operation lifecycle/journal/undo
events and C02 `creative.capability.{described,called,denied}`.

## Integration consumers

- C06 non-destructive replay-world editing/cameras: use `property.define`/
  `property.keyframe` camera position/rotation tracks, timeline markers/clips
  and `seekTimeline`/`evaluateProperty`; do not add another keyframe/time owner.
- C08 audio editing/DAW: attach audio automation property tracks to timeline
  tracks, use rational remap/seek for sample/frame mapping and C01 persistence.
- C09 compositor/effects/export: evaluate per-layer property tracks and
  timeline ranges via C04; render media decode/export validation remains C09.
- C03 Lua app layer: use existing `mimita.creative.submit/query/undo/redo`;
  C03 wrappers for `evaluate_property`/`timeline_seek` should call
  `MimitaCreative::evaluateProperty/seekTimeline` from `creative-service.h`.
