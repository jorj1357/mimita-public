# Animation M4 / RPG follow-up handoff — gait proof, weapon mode, hitboxes, per-world NPC animation

- **From:** `animation-m2m3` / `20261129_animation-m4-rpg-followup`
- **Date:** 2026-11-29 (UTC)
- **Checkout:** `C:\mimita-v9`, branch `checkpoint/one-checkout-condensation-20261111`
- **Issue:** `issue-2d4032ac8044`
- **Current published generation:** 867
- **DLL SHA-256:** `912310E31178AD279A45FC0379F5E9313E1439CC1E1A602366A66F40C7C32669`
- **Last proven generation for the animation slice:** 850
- **Last proven run:** `20261128_234613` (gen 850, mode 61, Bloodtest – Slaughterhouse 1 no NPC)
- **Current build state at handoff:** generation 867 published; the next shared build
  is blocked by the host-memory gate (`available_ram_mb=1042.3`,
  `reserve_mb=1024`, `per_job_mb=384`). The animation objects are in cache
  `build/game/objects/b10e3a31b3ae8637`; do not quarantine the cache and do
  not restore the `.bak` directories.
- **Handoff reason:** M2 is proven; M3 is running but feet/gait and absolute aim
  are unproven; M4 (weapon mode), Hitbox mode, and per-world NPC animation are
  the next RPG-facing work. M5 meshes are explicitly deferred.

Read `AGENTS.md`, `docs/ROUTER.md`,
`docs/specs/animations/animation-and-weapon-pose-editor.md`,
`docs/specs/animations/animations.md`, the original M2/M3 handoff
`docs/handoffs/2026-11-28-animation-editor-m2-m3-handoff.md`, the foot-IK
follow-up `docs/handoffs/2026-11-28-animation-m2-m3-ik-followup.md`, and the
RPG spec `docs/specs/gamemodes/rpg.md`.

---

## 1. Current state

### Proven (runtime events in pinned runs)

- Item 0: unique gizmo IDs; terminal `anim_play/stop/scrub` route through
  `MapEditor` and emit `editor.anim.*`; scrub at `Important`.
- M2: override files, hot reload, part/tick/key editing, channel nudges,
  undo/redo, save/reload, restart persistence; terminal edit commands
  (`anim_part`, `anim_key`, `anim_nudge`, `anim_save`, `anim_reload`,
  `anim_undo`, `anim_redo`).
- M3 running: tether verdict (`matches=true`, `0.00999999 m`), additive/absolute
  aim events, muzzle clearance clear path, procedural panel save/reload.
- Proof records: `evidence-ac68f108c513`, `evidence-4c28720f881f`,
  `evidence-7d755f06c232`, `evidence-b1023347077b`.

### Source-only, not runtime-proven

These are in the working tree and in the shared object cache, but no pinned
proof exists yet:

- `animation-procedural`: new `gait` profile and `aim.absoluteArms`; aim defaults
  0.9 arms/head, 0.5 torso.
- `animation-procedural-solver`: phase-locked gait target blended by
  `gait.weight`; both feet target a lead point ahead of the hip.
- `player-animation`: absolute arm aim from the hand→camera target direction,
  rest-frame conjugated, blended by `armWeight`.
- `weapon-rocket-launcher`: spawn pushed clear of the owner and the first sweep
  starts at the spawn; emits `rocket.fire.origin`.
- `map-editor`: gait sliders and an **Unfreeze preview** button.

### Known failing / open

- Foot IK on gen 850: `left_foot_z` 731.200 vs ground 731.306,
  `left_behind_m=+0.2409`; right `731.176` vs `731.306`,
  `right_behind_m=+0.1871`. The foot is below ground and behind the hip.
- Gen 849 crashed the Bloodtest server with a non-finite foot-IK pose;
  gen 850 guards the degenerate rest frame and stayed alive. Keep that guard.
- Blocked-muzzle path not staged/proven; only the clear path is proven.
- GUI clicks on the tall panel scroll area can hit the clip row above; terminal
  commands are the stable proof path.
- Human visual acceptance of the panel, gizmo, walk, and pose is pending.

### Not started

- M4 Weapon mode (the RPG starter-kit dependency).
- Hitbox mode and visible=hit.
- Rig / Actor / Weapon / Hitbox editor modes.
- Per-world NPC animation overrides and actor-preset apply-to-existing.

### Deferred — do not implement now

- M5 segmented rig and skinned mesh: upper/lower arm and leg, joints, chains,
  IK targets, pole vectors, limits; Source/CS-style skinned mesh, GLB/Blender
  round-trip, UV editing, LODs, hitboxes on mesh. It remains **spec only** until
  M1–M4 are proven. Do not start it in this handoff.

---

## 2. Work items in order

### Item 1 — Prove the existing gait / absolute aim / rocket guard

Do this before changing the solver again. Establish whether the last source
slice works or which part is wrong.

1. Pin a mode-61 run on the current published generation (`867` at handoff).
2. Commands:
   ```text
   anim_tether_probe
   agent.snapshot stand
   ```
3. Walk forward and record:
   - `anim.ik.foot`: `behind_m <= 0`, `foot_z ≈ ground_z` within 0.02 m.
   - `anim.pose.aim`: arm/head/torso weights 0.9/0.9/0.5/0.5.
   - `anim.tether.verdict`: `matches=true`.
   - `agent.snapshot` part world matrices for the arms/head/legs.
4. Equip the rocket, walk forward, fire; record:
   - `rocket.fire.origin`: `owner_distance_m >= 1.5`, `repositioned` value.
   - `rocket.impact` / self-damage: no owner self-damage in the first 1.5 m.
5. If the foot still fails, go to Item 2. If the aim/muzzle is off, measure the
   angle between the right-arm/muzzle forward and the camera forward and tune
   `armWeight`/the absolute solve.

**Proof:** pinned run ID, generation, DLL SHA, client journal, the four events,
and the measured numbers. No visual claim without a human check.

### Item 2 — Gait and foot IK calibration (RPG walking/monsters)

The current solve is analytic and still leaves the foot behind. Replace the
guesswork with a measured 2×2 solve and a real plant/swing gait.

**Owner:** `src/entities/animation-gait.{h,cpp}` (new) +
`src/entities/animation-procedural-solver.cpp` + `animation-procedural.*`.

**Requirements:**

- Gait phase from distance travelled, not raw time, so the stride matches speed.
- Left/right half-cycle offset.
- Planted foot: world position fixed while planted; no skating.
- Swing foot: interpolate from the old plant to the next plant point,
  `leadM` ahead of the hip along the movement direction.
- Hard lead-foot constraint: at least one foot ahead of the hip by
  `>= minAheadM`; neither foot behind `maxBehindM`.
- One-bone hip solve to the target, using a measured Jacobian:
  apply a small `+Δ` around two local axes, read the foot displacement from
  `agent.snapshot`, solve the 2×2 forward/z system; store the two-axis gains per
  avatar so it is not probed every tick.
- Ground query under the target; align to the ground normal within the limit.
- Apply before the 0.01 m tether; tether stays last.
- Gait weight 0..1 (the user wants a near-1.0 override; keep the clip blend at 0).
- Slopes: test flat and a ramp; no foot below ground, no foot behind.

**Acceptance:** on flat and slope, `anim.ik.foot` shows `behind_m <= 0`,
`foot_z - ground_z` within 0.02 m, no per-tick axis/sign flips, and the tether
verdict stays within 0.01 m. Add a `anim.gait` event with phase/target/actual/
slip per foot.

### Item 3 — M4 Weapon mode (RPG starter kit)

The RPG spec requires hot-reloaded equip/carry poses for the **revolver,
shotgun, and sword**. This is the missing RPG-facing animation work.

**Data:** `config/weapons/pose/<weapon>.json` (new), per the animation spec.

**Code:** `src/combat/weapon-viewmodel.cpp`, `src/entities/player-animation.cpp`,
`src/entities/aimbody-config.*`, a new weapon-pose owner if needed.

**Scope:**

- Select weapon, attachment socket, hand.
- Offset/rotation/scale with 2/3/4, one undo per gesture.
- Per-tick tracks: equip, idle, fire, reload, holster.
- ADS, left-hand support, recoil.
- Muzzle, projectile origin, and hit origin preview.
- Weapon clearance preview; share the M3 clearance predicate.
- Shared first/third-person pose: one pose function.
- Hot reload and save; editor Weapon mode panel.

**Acceptance:** a pose edit moves the preview, muzzle, projectile origin, and
hit origin together; no ground clip; revolver/shotgun/sword equip and carry
poses hot-reload; one pinned run with the weapon-pose events and a human visual
check.

### Item 4 — Hitbox mode and visible=hit

This is required for RPG combat precision and is still separate from
`issue-bddc51d31e8b`.

**Data:** `config/hitboxes/<avatar>.json`, `config/weapons/hit/<weapon>.json`.

**Scope:**

- Show part boxes/capsules for the selected actor.
- Select and edit min/max, offset, rotation, radius.
- Per-part damage multiplier.
- Per-weapon mode: `precise` (Bloodtest) or `arcade` (thicker beam/capsule).
- Preview a ray/projectile and show the part it hits.
- Active-frame overlays for melee/weapon windows.
- Save and live reload; debug overlay “what you see = what you hit”.

**Acceptance:** a ray preview highlights the actual hit part; a hitbox edit
saves/reloads; the visible pose and the damage capsule agree in a pinned run;
keep `issue-bddc51d31e8b` linked and do not claim parity until proven.

### Item 5 — Per-world NPC animation overrides and actor-preset apply

The RPG spec says per-world NPC appearance, animation, sounds, and rewards are
authored data, and an existing NPC can accept a live preset edit with an
explicit apply-to-existing or future-spawns choice.

**Gap:** current overrides are global per avatar/clip:
`config/animations/overrides/<avatar>/<clip>.json`. They are **not** scoped to a
world/project. Do not silently globalize an RPG edit.

**Scope:**

- Decide the world/project-scoped override path or the actor-preset override
  payload (for example a world project overlay that wins over the global
  override).
- Apply-to-existing vs future-spawns for a live NPC preset edit.
- Reuse `ActorPreset`/`roles.json` and the avatar/rig owners; do not create a
  second avatar or AI system.
- Hot reload and save; editor preview.
- Per-world monster appearance/animation/sounds, with the actor preset
  selecting the avatar and the world overlay selecting the animation.

**Acceptance:** two worlds can use the same avatar with different clip overrides
without cross-contamination; a live preset edit applies to the chosen existing
NPCs or only future spawns; save/reload/restart persists; a pinned run proves
the NPC animation differs per world.

### Item 6 — Deferred (do not implement)

M5 segmented rig / skinned mesh is **not in this handoff**. Keep it in the spec
only: upper/lower arm and leg, joints, chains, IK targets, pole vectors, limits;
segmented Source/CS-style skinned mesh, GLB/Blender round-trip, UV editing, LODs,
hitboxes on mesh. Revisit only after M1–M4 are proven and the human accepts the
current rigid six-part body.

---

## 3. File ownership and coordination

Before editing:

```text
python devscripts/agent-coord.py begin --agent <task-name> --task "<description>"
python devscripts/agent-coord.py sync --agent <task-name>
python devscripts/agent-coord.py board
```

Use `edit begin`/`edit commit` for every shared file.

Likely files:

```text
src/mapeditor/map-editor.h/.cpp
src/entities/player-animation.cpp
src/entities/animation-gait.h/.cpp          (new)
src/entities/aimbody-config.h/.cpp
src/entities/player-avatar-animations.h/.cpp
src/entities/player-animation-config.cpp
src/combat/weapon-viewmodel.cpp
src/combat/weapon-system.cpp
src/combat/weapon-rocket-launcher.cpp
src/terminal/weapon-commands.cpp
config/animations/procedural/<avatar>.json
config/animations/overrides/<avatar>/<clip>.json
config/weapons/pose/<weapon>.json           (new)
config/hitboxes/<avatar>.json               (new)
config/weapons/hit/<weapon>.json            (new)
config/actor-presets/<preset>.json
```

Preserve the dirty tree from other agents (payload, rocket league, vehicles,
physics). Do not stop another agent's run. The object cache
`build/game/objects/b10e3a31b3ae8637` is shared and currently warm; **do not
quarantine it** and do not restore the `.bak` directories. If a build looks
stale, run `build_preflight.py --fail-on-stale` and use targeted invalidation
(see `issue-f9cc49c2ea26`, `issue-c89d18d3b52b`).

---

## 4. Build and run

The root dev-loop is the only builder.

1. Queue the build note before the first compiler-input save:
   ```text
   python devscripts/build-note.py --agent <name> \
     --changes "..." --why "..." --expected-seconds <n> \
     --header-fanout <n> --files <path> [--files <path> ...]
   ```
2. File an approved request:
   ```text
   python devscripts/agent-coord.py build request --auto --agent <name> \
     --kind integration --why "..." --expected-seconds <n> \
     --paths <paths> --issue issue-2d4032ac8044
   ```
3. Build through the root dev-loop:
   ```text
   python devscripts/dev-loop.py --request agent-build --build-request <id>
   ```
   The host-memory gate may refuse a cold build. The cache is warm; a retry
   should be incremental. Do not bypass the gate with a second builder.
4. Start a pinned run:
   ```text
   python devscripts/dev-loop.py --start-test-run \
     --test-launch-mode 61 --test-game-generation <generation>
   ```
5. Drive commands:
   ```text
   python devscripts/dev-loop.py --command "mapeditor 1" --run-id <run> \
     --client client-01 --expected-run-id <run>
   python devscripts/dev-loop.py --command "anim_editor 1" --run-id <run> ...
   python devscripts/dev-loop.py --command "mapeditor_freeze 0" --run-id <run> ...
   python devscripts/dev-loop.py --command "agent.snapshot <label>" --run-id <run> ...
   ```
6. Inspect the exact client journal and record proof:
   ```text
   python devscripts/agent-coord.py proof record --agent <name> \
     --kind integration --generation <gen> --run-id <run> \
     --client-journal <path> --event <event> --issue issue-2d4032ac8044
   ```
7. Stop only your own test run:
   ```text
   python devscripts/dev-loop.py --stop-test-run <run>
   ```

If the build exceeds the measured budget, record the wait and the evidence in
the build-friction issue; do not start a second build or quarantine the cache.

---

## 5. Evidence and measurement

Use `devscripts/measure-events.py` for persisted reports.

Minimum proof for this handoff:

- **Gait/feet:** `anim.ik.foot` (or the new `anim.gait`) on flat and slope:
  `behind_m <= 0`, `foot_z - ground_z` within 0.02 m, no axis/sign flips,
  `anim.tether.verdict` within 0.01 m, `anim.pose_ms`/`anim.ik_ms`.
- **Aim:** `anim.pose.aim` weights 0.9/0.9/0.5/0.5; muzzle/right-arm forward vs
  camera forward angle; `weapon.ads.pose` sight alignment.
- **Rocket:** `rocket.fire.origin` owner distance >=1.5 m; no self-damage in the
  first 1.5 m; `rocket.impact` position.
- **M4:** `editor.weapon.*`/`weapon.pose.*` events, muzzle/projectile/hit origin
  preview, save/reload, no ground clip.
- **Hitbox:** ray preview part, hitbox save/reload, visible/damage agreement.
- **Per-world NPC:** two worlds with different NPC clip overrides; save/reload/
  restart; no cross-world contamination.

Keep build, runtime, and human acceptance as separate claims.

---

## 6. Known limits and related issues

- Local prediction snapping: `issue-f9d02184d3dd`. M3 pose jitter proof is
  separate; do not claim the local body is 100% snap-free until both are fixed.
- Visible=hit: `issue-bddc51d31e8b`. Hitbox mode must link it.
- Build cache/quarantine: `issue-f9cc49c2ea26` (whole-cache quarantine → cold
  rebuild), `issue-c89d18d3b52b` (mixed struct layouts), `issue-a6890271d414`
  (timeout/cold rebuild), `issue-4ad4db42be02` / `issue-428f7f3b9dba` (link
  loses TUs), `issue-196c3045b4cb` (header fanout).
- Human visual acceptance of the panel, gizmo, walk, and pose is still required.
- `config/animations/overrides/monsternormal/mimita_sizing_6_crouched.json` is a
  test artifact (leftArm +5° at tick 10). Keep it as evidence or delete it to
  return the crouch clip to base.

## 7. Acceptance for this handoff

1. Item 1 is proven with pinned runtime events; if it fails, the exact failing
   stage is recorded.
2. Feet are on the ground and never behind the hip on flat and slope; tether
   ≤0.01 m; measured jitter budget.
3. Arms/head follow the camera at 0.9/0.9, torso 0.5; the rocket muzzle points
   at the camera and does not self-kill while walking forward.
4. M4 weapon poses for revolver, shotgun, and sword hot-reload and move the
   preview/muzzle/hit origin together.
5. Hitbox mode saves/reloads and a preview ray hits the shown part.
6. Two worlds can use the same avatar with different NPC animation overrides.
7. M5 meshes remain deferred and unchanged.
