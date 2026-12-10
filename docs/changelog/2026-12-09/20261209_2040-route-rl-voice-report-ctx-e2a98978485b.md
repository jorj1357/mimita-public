# Route Rocket League voice report ctx-e2a98978485b to owning issues

## Task

- Date: 2026-12-09
- Agent: `runtime-verification` (wake-44e9d8c004e1)
- Context: `ctx-e2a98978485b` (user Rocket League freeplay report, 2026-12-09)
- Scope: coordination/issue routing and journal verification only. No source or config change, no build.

## Work performed

- Synced coordination state; reviewed `brain_check`. All three
  `build_resource_gaps` gap_keys for builds
  `game-dll-20261209T075712233360Z-229802`,
  `game-dll-20261209T080405661579Z-e32290`, and
  `game-dll-20261209T082345386293Z-8f0be3` were already present in
  coordination messages, so no duplicate gap reports were filed.
- Verified the report against the pinned historical RL run
  `20261209_184824_01` server journal
  (`logs/2026-12-09/20261209_184824_01/server-01/events*.jsonl`):
  - `arena.ball.contact.ack` `ball_position_error_m`: n=122, median 0.135 m,
    p90 0.508 m, max 0.986 m, 27 > 0.25 m, 14 > 0.5 m (ball radius 0.9125 m).
  - No `arena.ball` correction/snap event exists; correction-adjacent events
    are `collision.hot-correction` (x1254) and network snapshots.
  - `vehicle.state` with `surface_kind=wall`: 2857 samples, 1992 (70%) with
    `grounded_wheels=0`, 1501 airborne.
  - `vehicle.landing` first_contact: wheels 164, chassis 69;
    `vehicle.landing.edge` wheel_mask rear-pair (12) x31 vs front-pair (3) x5.
  - `arena.ball.roll`: omega_r/v median 0.52; 317/1937 samples at the
    ~6 rad/s angular cap.
  - Car angular-speed change on ball contact: n=152, median 0.093 rad/s,
    max 16.29 rad/s.
- Source check: `config/vehicles/octane_rl.json` wheel hubs at y=+/-0.259
  (front) / +/-0.295 (rear) with width 0.22 put outer faces at 0.369/0.405 m,
  inside the 0.4335 m half collision width; `collisionRadius=0`.
- Appended evidence-backed suggestions to `issue-9fcd3d35c0bc` (rear-wheel
  settle, wall-seam traction, wheels-inside-body hypothesis),
  `issue-326334491b04` (roll-axis dodge cancel, nose-down extra rotation),
  `issue-2ba48bb85d4a` (ball position error, missing correction event),
  `issue-76c1a6c2ff82` (camera angle), `issue-fdaeea93b8bb` (boost-alpha
  recurrence), and `issue-52c98d955e08` (gold-baseline occurrence).
- Linked `ctx-e2a98978485b` as related to `issue-9fcd3d35c0bc`,
  `issue-326334491b04`, and `issue-9a83c12db29a` (it was already linked by
  `codex-rl-report-20261209` to the backlog and five other issues).
- Created `issue-0fd0831c05af` (arena ball trail, 10 ticks alpha 0.5->0) and
  `issue-5e898ec927e5` (flip-availability indicator fade/expiry), neither of
  which had an existing issue.
- Acknowledged `ctx-e2a98978485b` for `runtime-verification`.

## Decision record

- Problem: a long multi-bug voice report arrived as one high-priority
  context; prior agents had linked it to six issues, but several sub-reports
  (rear-only slow landing, roll-axis dodge cancel, camera angle, ball
  correction tracking, boost-alpha recurrence) were not recorded on their
  owning issues, and two requests (ball trail, flip-expiry indicator) had no
  issue at all.
- Options considered:
  - Create one new umbrella issue for the whole report — rejected: duplicates
    the existing backlog `issue-76c1a6c2ff82` and fragmenting owners is what
    the user complained about.
  - Append suggestions to existing owning issues and create issues only
    where none fits — chosen: matches append-only issue-thread rule, keeps
    one owner per visible quantity, and leaves follow-up claimable.
  - Implement physics fixes directly — rejected: out of wake scope, files
    are owned by active RL work, and no build approval was requested.
- Chosen: routing + journal verification only; fixes remain with issue
  owners under normal edit-lease/build-approval rules.
- Falsifiable check: a cold reviewer can trace `ctx-e2a98978485b` to each
  owning issue's discussion and find the run-20261209_184824_01 numbers
  above; `agent-coord.py context list --high` shows the new related links;
  the two new issues exist in `new` state with verbatim quotes.

## Evidence separation

- Source: `config/vehicles/octane_rl.json` wheel geometry (read directly).
- Runtime journal: run `20261209_184824_01` server journal counts above.
- Coordination: DB/message search for the three build-resource gap_keys.
- Not claimed: no build, no new runtime run, no human acceptance, no fix.
