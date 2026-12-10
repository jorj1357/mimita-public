# 2026-12-09 runtime-verification RocketSim/Bullet special-case audit

## Task

- Task ID: wake-1da53fa9edce (agent `runtime-verification`)
- Context: `ctx-d8ed21e965d6`, linked issue `issue-76c1a6c2ff82`
- Status: completed, read-only audit and issue routing
- Scope: compare MiMITA Rocket League vehicle/physics code against the pinned RocketSim checkout (`C:\mimita-reference\rocketsim`, commit `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`, vendored Bullet `libsrc/bullet3-3.24`) and Bullet mechanisms; inventory MiMITA-only special cases; measure the pinned RL journal for concrete divergences; confirm the gravity-gun future request is recorded in the AI workflow.
- No code, config, or spec behavior changed. No build was started.

## Source comparison

Full evidence table appended to `issue-76c1a6c2ff82` (issue doc line 2295). Headlines:

- Two statements in the earlier same-day audit (`20261209_1935-...`) are corrected: the RocketSim checkout is present in this workspace, and wall-drive assist/`solverLoss` is legacy-only, not active in the `rocketsimModel` RL path (`src/vehicles/vehicle-system.cpp:4963-4969` vs legacy `:5035-5075`).
- MiMITA-only mechanisms with no Bullet/RocketSim counterpart include: +0.20 m wall/ceiling wheel-ray extra reach (`vehicle-system.cpp:2905`), swept previous-pose wheel samples (`:2943-2993`), three-ray wheel envelope (`vehicle-types.h:215`), approach-only pushback clamp form (`:3169-3193`), suspension impulse caps (`:3280-3311`), wall/ceiling grounded >= 2 wheels (`:3608-3613`), unconditional arena containment clamp (`:6086-6206`), dodge 9.5 rad/s cap + hybrid latch cancel + 20/s residual-spin damping, car-ball extra-impulse >= 3 m/s gate, no ball linear cap (creator decisions), rest latch/sleep, hardcoded vehicle damping overrides (`:943-949`), and same-tick compute-then-apply removing RocketSim's one-tick engine/steer lag.
- Already matching the reference: sticky-force form (wheel-contact only, no grace; `vehicle-system.cpp:4341-4375` vs RocketSim `Car.cpp:485-496`), auto-roll/auto-flip trigger families, per-pair restitution table, wheel-supported restitution zeroing (`src/physics/physical-entity.cpp:398-401`), warm-start contact cache, two-axis Coulomb friction, linear+angular sleep checks.
- Dead config surface found (tech-debt candidates, no consumer): `profile.wall.*` incl. climb-assist defaults, `rl-constants.h` pair table (real table hardcoded in `physical-entity.cpp:3104-3112`), profile car-ball friction/restitution fields, `tire.frictionCircle`, octane `sleepRequiredTicks:40`, wheel-support suppression flag.
- Spec conflicts recorded for creator decision: wheel friction circle (spec §8/§15.7 demands it; RocketSim/Bullet wheel rays have none), dodge cancel proportional (§10) vs latch (§17), grounded 3/2-wheel code vs §1a four-wheel air-jump eligibility, bounce thresholds (§14 vs §5.4).

## Journal evidence

- Run `20261209_184824_01` (whole run; build `2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610`, map `rl_arena`, client+server same build). Measured 2026-12-09 with streaming scans of `logs/2026-12-09/20261209_184824_01/{client-01,server-01}/events*.jsonl`.
- `vehicle.special_case`: 0 rows in both processes, and no emitter exists anywhere in `src/` (grep zero). The 2026-12-05 spec decision requiring this event per exception is unimplemented.
- `vehicle.physics.bounce_detected`: 48 client / 46 server; all 48 client rebounds > 0.05 m/s (p50 0.29, max 1.54; server max 4.34); contact parts wheels 26 + partial_wheels 22, zero chassis. Inference (not proven): wheel landings rebound despite wheel-supported restitution 0 and zero pushback-invariant violations (328/326 rows) — suspension spring/damping adaptation is the prime suspect owner; a same-tick join with `vehicle.physics.tick` spring terms is the discriminating check.
- `vehicle.landing.edge`: 65/63 while `vehicle.rest.edge` is 0 and all rests are on wheels — transient edge landings resolve in this run; stuck side-rest was not observed.
- `vehicle.stick`: 401/399 rows, 100% `source=wheel`, zero zero-contact rows (client). `R-RL-WHEEL-ADHESION-01` holds in sampled rows.
- `arena.ball.soft_correct` (client): 3962 rows; 149 errors > 0.25 m; 5 visible steps > 0.25 m; modes position 3957 / snap_reset 1 / snap_divergence 4. Cause/contact attribution beyond mode is absent.
- `arena.ball.contact`: client 136 predicted vs server 274 (152 physical + 122 client_request). Double-count vs server-only hits is unknown; a join on contact point/tick fields already present in server rows is the next check.
- `vehicle.wall.gap`: 1649/1627 rows (wheel-ray misses remain frequent; extended-reach/swept usage not yet tallied). `vehicle.penetration`, `vehicle.jitter`, `arena.ball.hard_resync`: 0 both processes.
- Flip actual-rotation join is inconclusive (non-flip landings carry 0.0); no dodge-completion claim is made.

## Workflow recurrence

- Gravity gun: already recorded before this session — recurrence entry in `issue-fdaeea93b8bb` (`docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md:48`, context `ctx-d8ed21e965d6`) and future-scope spec `docs/specs/moving-physical-objects/gravity-gun-and-materials.md` (DRAFT; Rocket League proof explicitly out of scope). No duplicate issue or entry was created. Physical-entity prerequisites for later (full persistent manifold set, unified internal-edge rule, `vehicle.special_case` instrumentation, grab-constraint owner) are listed in the `issue-76c1a6c2ff82` entry; current focus stays Rocket League.
- Build-resource gaps from `brain_check` (`build-resource-sampling:game-dll-20261209T082345386293Z-8f0be3`, `...T080405661579Z-e32290`, `...T075712233360Z-229802`) were checked first: all three are already appended to `issue-136d4553ff92` (lines 10002-10046). No duplicate appends; missing samples remain unknown, never zero, and no host-pressure cause is inferred.

## Next proof

Per `docs/specs/vehicles/rocket-league-recovery-plan.md`, one slice at a time: (P0) `vehicle.special_case` emitter + soft-correct cause ids, no behavior change; (P0) pinned wheel-rebound slice joining bounce rows to same-tick spring terms; (P0) wall-contact slice tallying extended-reach/swept usage, then A/B removal behind profile flags (`rocket_wall_climb_speed_v1`); (P1) dead-config cleanup slice; (P2) RocketSim differential harness at 120 Hz. Creator driving acceptance remains separate from journal proof.

## Validation and limitations

- Read-only source and journal review; no build, launch, or runtime control. Live `evidence-watch list --json` at activation showed run `20261209_192107` on grasslands/RPG only (no live `rl_arena` process); journal numbers above are from the pinned historical run, not live proof or human acceptance.
- Two read-only inventory subagents were used as leads; load-bearing claims (sticky form both sides, RL-vs-legacy wall assist branch, grounded counts, wheel-restitution zeroing, RocketSim two-phase suspension/pushback/constants) were verified directly in source by this agent. Remaining unknowns are listed in the issue entry.
- This changelog covers an audit/routing session with no source or config change; no Decision record block applies.
