# Handoff prompt — RL Skyline shell + true hitbox wireframe + wheel-ray arrows

Owner of this handoff: `rpg-plan` (wake-6175355d6e82). Created 2026-12-10.
Verbatim user request (`ctx-2c5425b8af42`, canonical `issue-76c1a6c2ff82`):

> can u make prompt for another agent to invesigate and do fixes
>
> and also make it so skyline car is the car visual, hitbox is drawn with wireframes,
> and wheels are drawn with rays like a wire and an arrow to where its pointing
> so u can see at th etip of the arrow = where u are colliding witht he world
> so that there is no fake visual

Prior-mention count for this exact requirement: **1 confirmed distinct user
message** (`ctx-2c5425b8af42`, source_ref
`codex-workmode:2026-12-10:rocket-league-skyline-visual-collision-debug`).
Retries of the same wake message count once. Do not ask the user to repeat it.

Everything below the `COPY FROM HERE` line is the prompt to paste into a new
agent chat. It is grounded in source read on 2026-12-10 — re-verify line
numbers, they drift.

--- COPY FROM HERE -----------------------------------------------------------

You are taking over a bounded Rocket League (RL) vehicle-visual fix in
C:\mimita-v9. Work in this shared checkout on its current branch. Follow
AGENTS.md gates 0/0b/0e/6: `agent-coord.py begin/sync`, edit leases before
writing shared files, build-note + `agent-coord.py build request --auto`
before any compiler-input save, root dev-loop is the ONLY builder (never
build.py / a compiler / a second dev-loop), delegate long build waits to a
background subagent, one changelog at the end (`changelog.py --validate`).

## The user's exact request

Context `ctx-2c5425b8af42`, canonical issue `issue-76c1a6c2ff82`
("Rocket League end-to-end implementation backlog", task `rl-car-hitbox-debug`):

> skyline car is the car visual, hitbox is drawn with wireframes, and wheels
> are drawn with rays like a wire and an arrow to where its pointing so u can
> see at the tip of the arrow = where u are colliding with the world so that
> there is no fake visual

## Rule that owns this (read first, before editing behaviour)

`R-RL-COLLISION-VISUAL-01` in `docs/specs/vehicles/rl-freeplay-1to1.md`
(section 6, ~line 169) plus its 2026-12-10 Decision-log entry (~line 1076).
Also read `docs/specs/vehicles/rocket-league-recovery-plan.md`,
`docs/specs/vehicles/rocketsim-parity.md`, `docs/workflows/runtime-scenario-validation.md`,
`docs/specs/dev-loop/visual-proof-screenshots.md`, and
`docs/workflows/rocket-league-evidence-fix-prompt.md` (general RL prompt;
this task is the Skyline slice it does not cover).

The rule in one paragraph: the Nissan Skyline GLB is a **render-only shell**.
The authoritative physics stays the RocketSim Octane box + wheel ray queries
in `config/vehicles/octane_rl.json`. In the opt-in debug view (`vehicle_wheels on`)
draw that exact box as a wireframe and every wheel query as a real ray with an
**arrowhead whose tip is the actual collision point on a hit, or the actual
query-limit end marked as a miss**. No decorative mesh may imply contact.
Good/bad/falsifier and the 0.01 m tolerance are in the rule — implement to it,
do not restate it weaker.

## What already exists (verified 2026-12-10 — do not rebuild these)

1. Spec + decision already recorded (changelog
   `20261210_1627-rocket-league-skyline-debug-contract.md`). No spec rewrite
   needed unless live evidence falsifies it; then amend the spec FIRST.
2. Skyline asset present:
   `assets/objects/things/gamemode-objects/vehicles/nissan-skyline-gt-r-r34/source/Nissan Skyline GT-R (R34).glb` (3,064,208 bytes).
3. Debug toggle exists: terminal command `vehicle_wheels [on|off]`
   (`src/vehicles/vehicle-commands.cpp` ~1310) → `setVehiclePhysicsDebugEnabled`
   (`src/vehicles/vehicle-render.cpp` ~370). Reuse it; do NOT add a second toggle.
4. A chassis wireframe exists: `drawDebugChassisBox`
   (`src/vehicles/vehicle-render.cpp:56-95`), drawn when the toggle is on (~358).
5. Wheel debug drawing exists (`vehicle-render.cpp:304-355`): 3 rays/wheel from
   `wheel.raySampleOrigin[]`, contact crosses, radius circles.
   Physics stores per-sample `raySampleHit/Distance/Origin/Normal`
   (`src/vehicles/vehicle-types.h:216-223`, filled ~`vehicle-system.cpp:3088-3105`),
   centre-ray `rayOrigin/rayDirection/rayDistance/rayMaxDistance/contactPoint`,
   and journals `vehicle.wheel.contact` / `vehicle.wheel.visual`.

## The gaps to investigate, then fix (smallest slice, in this order)

### Gap 1 — Skyline is not the car visual yet (FAKE VISUAL today)

- `config/vehicles/octane_rl.json:66` still `"bodyTexture": "assets/textureshq/240sx.png"`;
  defaults/fallbacks also 240sx (`vehicle-types.h:174`, `vehicle-system.cpp:1044`).
- The RL profiles `config/vehicle-profiles/rl_soccar.json` /
  `rl_soccar_freeplay.json` (used by `config/gamemodes/vehicle_freeplay.json`,
  `vehicle_arena.json`) carry no Skyline model reference.
- Find the existing GLB/actor render-model path (`PhysicalEntity::renderModel`,
  `vehicle.render.local` journal field `render_model`) and how other GLB
  vehicles/objects are spawned, scaled and yaw-aligned. Wire the Skyline as
  the RL car shell through that owner — no parallel loader.
- Fit is visual-only: place/orient/scale the shell to the existing car origin.
  Authoritative numbers must NOT move to fit the mesh:
  hitbox 1.20507 × 0.866994 × 0.386591 m,
  `collisionCenter [0.138757, 0, 0.20755]` (`octane_rl.json:22-33`),
  wheel hubs/radii/rest lengths (`octane_rl.json:77-167`), mass 180 kg.
  If the GLB's origin/axes need a transform, put that transform in the
  shell/render config, and journal the applied shell transform once so a
  mismatch is diagnosable. Keep 240sx for non-RL profiles.

### Gap 2 — Hitbox wireframe must be the solver box, provably

- `drawDebugChassisBox` derives its box from the AABB of `entity.localTriangles`,
  not directly from `collisionCenter ± collisionHalfExtents`.
- Verify (by measurement, not by reading) that the drawn box equals the
  transformed collision box within 0.01 m in floor/wall/ceiling/roof poses.
  If the triangles can diverge from the config box, draw from the config
  collision shape instead. The old centre-of-mass box was already removed
  for lying (comment ~line 59-61) — do not reintroduce a second approximation.

### Gap 3 — Wheel rays are lines + crosses, not arrows; endpoints can lie

Current drawing defects to fix (`vehicle-render.cpp:314-335`):

- It always draws to `debugRayLength` (= `rayMaxDistance`) even on a hit, then
  puts a world-axis cross at `origin + suspensionAxis * raySampleDistance`.
  Per-sample **direction and hit point are not stored** (`vehicle-types.h:216-223`
  has origin/distance/normal only), so the render *recomputes* the direction
  from the interpolated render transform + spec axis. That is exactly the
  fake-visual failure the user is reporting: tip ≠ where the solver collided.
- Fix at the owner: in `vehicle-system.cpp` wheel query (~2982-3105, and the
  extended/swept paths ~2550-2670 / ~5610), store per sample the exact
  `origin`, `direction`, `hitPoint` (or miss), `maxDistance`, and which kind
  of query produced it (primary current-pose vs swept/extended fallback).
- Draw: line origin→tip with an **arrowhead at the tip pointing along the
  ray direction**. Hit: tip length == sample distance, tip == stored hit
  point, hit colour. Miss: tip at query limit, visibly a miss (different
  colour + small x/hollow marker), **no contact cross**. Fallback/swept
  samples: visually distinct style, never drawn as a primary hit.
  Arrowhead size is presentation only — the TIP point is physics data.
- Decorative wheel cylinders (`vehicle-render.cpp:298-302`) are drawn fully
  opaque before the debug block. When the debug view is on, hide or ghost
  them so only rays/arrows communicate support (rule requirement).
- Interpolation trap: physics samples belong to a physics tick; the body is
  drawn via `physicalEntityRenderTransform`. Either draw the overlay in the
  physics pose or transform the stored samples with the same matrix — but the
  journal-vs-capture agreement below must hold either way. If it cannot,
  draw overlay in physics pose and journal that fact. Never widen the 0.01 m
  tolerance to hide a mismatch; fix the mismatch or amend the spec with evidence.

### Gap 4 — Prove it live, or it is not done

Build only through the gates: `build-note.py` before first save →
`agent-coord.py build request --auto --kind integration --why ... --paths ... --issue issue-76c1a6c2ff82`
→ `dev-loop.py --request agent-build --build-request <id>`. Delegate the wait
to a background subagent; do not poll in the main agent. Read the postmortem.

First discover live processes (`python devscripts/evidence-watch.py list --json`);
never adopt/kill/stop another agent's or the human's run. (At handoff time a
run `20261210_154414_01`, server `vehicle_freeplay` on `rl_arena` + client-02,
existed on a 2026-12-09 build — that is historical, re-discover.)

Then one pinned `rl_arena` run on the published generation, overlay ON
(`vehicle_wheels on`), scenarios: (a) flat floor, 4 hits; (b) airborne, all
miss — assert zero contact markers; (c) wall drive, 2-wheel contact;
(d) back-wheel-first landing; (e) side/roof rest. For each: screenshot per
`visual-proof-screenshots.md` + same-tick `vehicle.wheel.contact` rows.
Acceptance (from the rule): every hit arrow tip agrees with journaled hit
point ≤0.01 m; wireframe agrees with solver box ≤0.01 m; misses have no
contact marker; swapping/removing the Skyline shell changes no
mass/shape/contact journal values. A build succeeding is NOT proof.
Report build / runtime / screenshot / human-acceptance as separate claims;
append evidence + first divergence to `issue-76c1a6c2ff82` (task
`rl-car-hitbox-debug`); do not close the issue on source inspection.

## Hard nos

- Do not resize the collider, wheel hubs, radii, mass or solver values to fit
  the Skyline, and do not add a second ray-length tuning value (use the live
  query distance/max).
- Do not add a second debug toggle, a second wheel-state copy, or a parallel
  GLB loader. One owner per quantity: physics stores samples, render draws them.
- Do not draw fallback/swept contact as a primary ray hit.
- No synthetic-only test as proof of visible behaviour; no new test harness —
  use the pinned run's `events.jsonl` + framebuffer capture.

## Finish

Update `issue-76c1a6c2ff82` with build id/generation, run id, journal +
screenshot paths, per-scenario pass/fail against the 0.01 m rule, and what
human acceptance is still needed. One validated changelog with Decision
record (problem/evidence, options+rejections, choice, falsifiable check)
naming rule `R-RL-COLLISION-VISUAL-01`. Leave the issue open unless the
creator accepts the visuals.

--- COPY TO HERE -------------------------------------------------------------
