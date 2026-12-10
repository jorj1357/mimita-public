# 2026-12-09 RLSim/Bullet vs MiMITA special-case verification

## Task

- Agent: wake-sidebar-test-2 (wake `wake-d8f6f906376e`)
- Context: `ctx-d8ed21e965d6` (acknowledged after routing; primary issue `issue-76c1a6c2ff82`)
- Request: compare RLSim (RocketSim) and Bullet code with MiMITA, list remaining
  special cases and likely bug sources ("our code: abc with special case;
  Bullet doesn't do that"), inspect live journals, say how to get it right from
  the code, strengthen the shared physical-entity system for a future GMod-style
  gravity gun, focus Rocket League for now, and note the gravity gun as a
  repeated idea in the AI workflow.

## Decision record

- Problem: MiMITA RL physics carries layered special cases; a peer audit
  (`20261209_1935-...parity-audit.md`) listed some but could not read pinned
  RocketSim/Bullet source, and misattributed two legacy-only paths to the RL
  profile.
- Observation: RocketSim source is present at `C:\mimita-reference\rocketsim`;
  sticky force, auto-roll, auto-flip, ≥3-wheel grounded, and the extra ball
  impulse all exist there (`Car.cpp:118,135-136,485-495`; `Ball.cpp:261-284`),
  so they are RL-faithful, not defects. The wall-drive assist
  (`vehicle-system.cpp:5035-5075`) and scripted settle-roll (`:4477`) are gated
  to `!rocketsimModel` and inactive for RL. MiMITA-only RL-active specials are:
  3 rays per wheel (`:2930-2958`), swept previous-pose samples (`:2968-2991`),
  +0.20 m wall reach (`:2905,2994-3013`), post-jump sticky pull (`:4290-4296`,
  conflicts with rocketsim-parity §1a immediate release), flip-reset proximity
  `ballRadius+0.30` (`:3749`), `containArenaVehicle` projection (`:6086,6312`),
  hard 23 m/s rescale (`:5096-5102`), and client `arena.ball.soft_correct`
  (`multiplayer-physical-entities.cpp:420-479`).
- Options considered: (1) delete all specials outright — rejected: class-A
  RocketSim behaviors (sticky/auto-roll) are the reference model and removing
  them would break wall driving; (2) keep everything and retune constants —
  rejected: swept/extended contacts set `grounded` without compression,
  masking the seam defect the spec forbids hiding; (3) classify, instrument
  (`vehicle.special_case` at each class-B site), then A/B one pair in a pinned
  `rl_arena` slice — chosen.
- Chosen option: option 3. No behavior code changed in this pass; the verified
  inventory is appended to `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`
  and summarized on `issue-76c1a6c2ff82`. Gravity gun stays future scope behind
  the shared `PhysicalEntity` owner (`gravity-gun-and-materials.md`); this
  mention was appended to workflow issue `issue-fdaeea93b8bb` as a recurrence,
  not a duplicate issue.
- Falsifiable check: in one pinned freeplay run, disabling swept samples +
  extended reach changes rear-wheel landing settle time and wall-seam
  `vehicle.wall.gap`/traction-loss counts without increasing
  `vehicle.penetration`; if gaps increase instead, the specials stay and the
  contact owner (not the rays) is the defect.

## Evidence

- Journal recount, run `20261209_184824_01`, both processes: landing 341,
  bounce_detected 94, stick 800, landing.edge 128, autoroll 1768, autoflip 13,
  flip.reset 4, ball.contact 410, ball.soft_correct 3962 total (peer
  interval-filtered 3524; interval difference unknown, flagged in spec),
  penetration/jitter/reconcile/special_case 0. Landing/bounce/stick totals
  exactly match the peer audit's per-process sums.
- Live check: `evidence-watch list --json` shows run `20261209_192107` on
  `grasslands` (RPG/ssbm), server segment containing only `vehicle.performance`
  vehicle events — no live RL journal to inspect now. Historical journal
  evidence only; no runtime proof, no human acceptance claimed.
- `vehicle.special_case` remains 0 rows and unimplemented in source (only the
  spec at `rl-freeplay-1to1.md:967` names it) — observability gap stands.

## Validation

- Read-only source comparison (MiMITA + RocketSim/Bullet at
  `C:\mimita-reference\rocketsim`) plus `rg -c` journal counts. No build run:
  no compiler input changed. No live run launched: this pass was audit and
  routing, per the wake instructions.
