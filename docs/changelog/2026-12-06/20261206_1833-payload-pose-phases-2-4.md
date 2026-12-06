# Payload pose phases 2-4: measured window, strict cart contact, one kinematic advance

## Date

2026-12-06T18:33:24Z

## Agent

`payload-pose-fix`. Issue `issue-2debbc25f833`. Spec
`docs/specs/networking/replicated-entity-pose.md`. Context `ctx-e3bd27b6fe74`.

## Summary

Implements phases 2-4 of the replicated-entity-pose contract:

1. **Measured interpolation window.** Physical-entity state (30 Hz) now renders
   over the measured inter-packet interval instead of the previous window (which
   stayed at the 20 ms clamp), and late-packet extrapolation is capped at 50 ms
   instead of 250 ms. The client draws one interval behind the newest pose.
2. **Strict cart contact.** `payloadResolveActorAgainstCart` now requires real
   penetration (1 mm epsilon), does not grab an actor resting exactly on the
   surface, and only cancels velocity directed into the cart. The old inclusive
   boundary test zeroed the chosen axis every tick and pinned actors to the cart
   side (observed in run 20261206_170635).
3. **Presented-pose contact for mirrors.** The actor triangle solver resolves
   server-driven box mirrors (cart, crates; <=128 triangles) against the same
   interpolated pose they are drawn at, via a second pose slot in the cached
   entity surface. Large meshes keep the authoritative pose until measured.
   Telemetry reports `contact_pose_source` and flags a mismatch only for
   presented-pose mirrors, so local/authoritative bodies do not produce false
   bad events.
4. **One kinematic advance.** `moveKinematic` now writes `previousTransform`
   and marks the body `ruleDriven`; `advanceKinematics` no longer
   velocity-integrates rule-moved kinematic bodies, preventing double advance on
   a listen host.
5. **Bounded telemetry.** `entity.pose.presented`, `entity.pose.mismatch`,
   `entity.pose.stale`, `entity.pose.contact`, `entity.contact.owner`,
   `entity.kinematic.advance`, `entity.kinematic.double_advance` at 1 Hz or on a
   change edge.

No packet, config key, or API signature changed except an optional
`penetrationMeters` out-parameter on `payloadResolveActorAgainstCart` and two
presentation fields on `PhysicalEntity`.

## Evidence

- User report and live evidence: `issue-2debbc25f833`, run `20261206_170635`
  (cart entity 1, intentional 10x9x9 cart, NPCs pinned at
  `half + radius` with ~zero velocity).
- Code before: `multiplayer-physical-entities.cpp` window from the previous
  window; `payload-runtime.cpp` inclusive overlap + unconditional axis zeroing;
  `physical-entity.cpp` extrapolation 250 ms, `entity.transform` contact bake,
  `moveKinematic` without `previousTransform`.

# Decision record

## Change: render over the measured state interval

- Problem and observed evidence (run/issue link): the 20 ms window at 30 Hz
  state made the cart run fast for 20 ms, extrapolate, then snap
  (`issue-2debbc25f833`).
- Options considered:
  1. Keep the fixed 20 ms window and raise the clamp - rejected because the
     drawn speed would still not match the state interval.
  2. Use the measured inter-packet interval, clamp 20-100 ms, cap extrapolation
     at 50 ms - chosen.
  3. Add a full multi-sample tick buffer now - rejected because the two-pose
     measured window already removes the pulse and keeps the change small.
- Why this option: it makes the drawn speed match the real speed with one
  variable and no new buffer.
- Falsifiable check: `entity.pose.presented` `window_ms` approximates the
  measured interval and `extrapolated_ms <= 50`; per-frame render delta is
  uniform within 10% at constant cart speed.
- Rollback: revert the two hunks in
  `multiplayer-physical-entities.cpp`/`physical-entity.cpp`.

## Change: strict, non-sticky cart resolver

- Problem and observed evidence (issue link): an actor exactly on the cart
  surface satisfied the inclusive overlap test, so the resolver zeroed its
  chosen axis velocity every tick and re-seated it on the surface (NPC samples in
  run `20261206_170635`).
- Options considered:
  1. Delete the resolver now - rejected because arcade has no other objective
     carry/push owner and the deletion is gated for one release.
  2. Keep the inclusive test and add a slop push - rejected because it still
     cancels away motion at the boundary.
  3. Require strict penetration, skip zero-depth contacts, and cancel only
     inward velocity - chosen.
- Why this option: same authority, no stickiness, and the resolver event reports
  the real penetration.
- Falsifiable check: `entity.pose.contact` no longer reports a resting actor
  re-seated with `max_separation_m=0`, and an actor moving away keeps its
  velocity.
- Rollback: revert `payload-runtime.cpp`/`.h` and the server event hunk.

## Change: presented-pose contact for mirrors

- Problem and observed evidence (issue link): non-arcade mirrors were drawn at
  the interpolated pose but contacted at the newest pose
  (`physical-entity.cpp` cached surface on `entity.transform`).
- Options considered:
  1. Contact at the newest pose - rejected: the player would collide with a pose
     they cannot see.
  2. Rebuild the surface at the presented pose in one cache - rejected because it
     thrashes with entity-vs-entity contact.
  3. Second pose slot for actor contact, presented for <=128-triangle mirrors -
     chosen.
- Why this option: one pose for the player, bounded rebuild cost, large meshes
  keep authority until measured.
- Falsifiable check: `entity.pose.presented` `separation_m = 0` for the cart and
  crate; no `entity.pose.mismatch`.
- Rollback: revert the `cachedEntitySurfaceAt`/`collectActorEntityContacts` hunks.

## Change: ruleDriven kinematic single advance

- Problem and observed evidence: `moveKinematic` did not update
  `previousTransform` and a listen host could velocity-integrate a rule-moved
  body a second time.
- Options considered:
  1. Only update `previousTransform` - rejected because the double advance would
     remain on a host.
  2. Update `previousTransform` and skip velocity integration for rule-moved
     kinematic bodies - chosen.
  3. Move the cart to a separate non-entity path - rejected as a second owner.
- Why this option: the rule owner is the only mover, and render interpolation
  keeps the pre-move pose.
- Falsifiable check: `entity.kinematic.advance` `actual_distance_m` stays 0 and
  `entity.kinematic.double_advance` does not appear on a host/headless run.
- Rollback: revert the `ruleDriven` field and `advanceKinematics` skip.

## Specification alignment

- `R-ENTITY-POSE-01/-03`: one presented pose, contact/carry consume it.
- `R-ENTITY-POSE-02`: render behind, measured window, bounded extrapolation.
- `R-ENTITY-POSE-04`: mode-exclusive owners, telemetry proves one owner.
- `R-ENTITY-POSE-05`: correction bound is evented; strict resolver removes the
  re-seat loop.
- `R-ENTITY-POSE-07`: kinematic single advance.
- `R-ENTITY-POSE-06` (lag compensation) remains `Pending`: no important-contact
  consumer of a moving entity exists yet.

## Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/network/multiplayer-physical-entities.cpp` | 20 ms window from previous window | measured interval, 33.3 ms fallback | smooth at 30 Hz | `git checkout -- <file>` |
| `src/physics/physical-entity.cpp` | 250 ms extrapolation, transform contact, no previousTransform | 50 ms cap, presented contact slot, previousTransform + ruleDriven | one pose, one advance | `git checkout -- <file>` |
| `src/physics/physical-entity.h` | no rule/presentation fields | `ruleDriven`, `lastRuleMovePosition`, `hasRuleMove`, `lastStateTick` | support the above | `git checkout -- <file>` |
| `src/gamemode/payload-runtime.cpp` | inclusive overlap, unconditional axis zero | strict epsilon, directional velocity, penetration out | no cart pinning | `git checkout -- <file>` |
| `src/gamemode/payload-runtime.h` | 9-arg resolver | optional penetration out-param | telemetry | `git checkout -- <file>` |
| `src/network/server-gamemode.cpp` | no contact event | `entity.pose.contact` 1 Hz + penetration | proof | `git checkout -- <file>` |
| `src/physics/movement/physics-collision-glb-main.cpp` | no owner event | `entity.contact.owner` 1 Hz | mode owner proof | `git checkout -- <file>` |

## Contract / ABI changes

- `payloadResolveActorAgainstCart` gains an optional trailing
  `float* penetrationMeters = nullptr`. Existing callers are source-compatible.
- `PhysicalEntity` gains four plain fields. No wire/packet layout change; the
  state packet already carried the tick used for `lastStateTick`.

## Validation

- Build: the pose changes were included in the whole-game build that published
  **generation 1071** (attempt `game-dll-20261206T184542777284Z-53d5a7`,
  `status=ok`, compile 526.8 s, link 9.4 s, published
  `2026-12-06T18:54:56Z`; requested by `npc-server-perf`). The snapshot confirms
  the pose source (`ruleDriven` present; `physical-entity.cpp` 41.4 s and
  `server-gamemode.cpp` 45.6 s compiled). Changed paths for that attempt show
  only `src/audio/music-manager.cpp` because the earlier failed attempt had
  already snapshotted the pose files; build-note traceability for this case is
  filed as `issue-531c4ea6bf3b`.
- The first pose build request (`build-request-9a146f82a570`) failed before
  compiling at the packet codegen check because the new `server-gamemode.cpp`
  line numbers made the generated ledger stale; regenerated with
  `packet_registry_codegen.py` and filed `issue-73157c0343c2`.
- The final telemetry retry (`build-request-2f6764b0017c`) timed out at the
  1080 s attempt cap after 792 s of queue wait before compiling
  (`game-dll-20261206T191004671596Z-0dfbb7`), so no newer generation was
  published. Generation 1071 remains the proof artifact; the one telemetry-only
  delta in the tree must ride the next whole-game build.
- Observed, unverified: the shared vehicle run `20261206_190303` (gen 1071)
  client exited `0xC0000374` heap corruption at 19:13:37Z after a clean
  generation unload (logger stopped 19:13:15Z); no crash dump. Not attributed to
  the pose change; watch the next vehicle run.
- Spec lint: `python devscripts/spec-lint.py` 0 errors, 0 warnings for this
  spec.
- Runtime proof: generation 1071, runs `20261206_190443` (mimita-pipes) and
  `20261206_191039` (payload1).

## Pre-existing changes

The shared checkout contains other agents' modifications (for example
`docs/specs/debug-logging/debug-logging.md`, vehicle specs, `brain.db`). This
session did not create or modify them and does not claim them.

## Human acceptance

- Runtime proof 1 (generation 1071, mimita-pipes): isolated run
  `20261206_190443`; cart entity 1 advanced 428.3 -> 434.8 m during the sample.
  Client `entity.pose.presented`: 68 samples, `separation_m=0.0` in every sample,
  `window_ms` 32.26/60.55/77.71 (measured, inside the 20-100 clamp),
  `extrapolated_ms` max 17.54 (<=50), `sample_age_ms` 8.5-49.8,
  `presented_lag_m` 0.070-0.115. `entity.pose.mismatch=0`;
  `entity.contact.owner=arcade_capsule`, `multi_owner=false`. Server
  `entity.pose.contact`: 59 samples, `pose_source=authoritative`,
  `max_separation_m` 0.0236 (pre-resolve penetration),
  `surface_velocity_mps` -6.0/-2.0. `entity.kinematic.advance`: 113 samples,
  `advances=1`, `actual_distance_m=0.0`, `double_advance=0`.
- Runtime proof 2 (generation 1071, payload1, 3x3x2): isolated run
  `20261206_191039`; the cart stayed at distance 0 (no attacker contest), so this
  proves pose/window on the small authoring but not contact:
  `separation_m=0`, `window_ms` 34.7/66.1, `extrapolated_ms=0`,
  `sample_age_ms` 5.3-21.5, `entity.pose.mismatch=0`,
  `entity.contact.owner=arcade_capsule`, `entity.kinematic.advance=79`,
  `actual_distance_m=0`, `double_advance=0`, `entity.pose.contact=0` (no actor
  touched the cart). Contact is proven on mimita-pipes run `20261206_190443`.
- Residual: `entity.pose.stale=4` for the cart in the mimita-pipes run (3 during
  pre-round at 376/1790/1269 ms, 1 during play at 191 ms).
- Visual review: pending; the reporter must confirm no stuck-in-cart and no
  snapping.
- Next exact step: final generation after the telemetry build, then human visual
  check.
