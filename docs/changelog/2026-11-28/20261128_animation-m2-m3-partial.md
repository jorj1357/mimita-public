# Animation editor M2 + M3 slice — partial, foot IK still calibrating

- **Date:** 2026-11-28
- **Agent:** `animation-m2m3`
- **Checkout:** `C:\mimita-v9`, branch `checkpoint/one-checkout-condensation-20261111`
- **Issue:** `issue-2d4032ac8044`
- **Handoff:** `docs/handoffs/2026-11-28-animation-m2-m3-ik-followup.md`

## What changed

### Item 0 — M1 fixes (source + runtime)

- `map-editor-anim-gizmo-1..4` unique button IDs.
- `anim_play` / `anim_stop` / `anim_scrub` now route through
  `MapEditor::animationPlay/Stop/Scrub`, so terminal and panel share the
  `editor.anim.play/stop/scrub` events.
- `editor.anim.scrub` is `Important`.

### M2 — editable clips

- New `src/entities/animation-clip-sampling.{h,cpp}`: one owner for clip tick
  mapping, per-key easing, and per-part sampling. `player-animation.cpp` now
  uses it instead of its private sampler.
- New `src/entities/animation-overrides.{h,cpp}`: parse/sample/save/hot-reload
  `config/animations/overrides/<avatar>/<clip>.json`, canonical base-clip hash,
  atomic save, preview pointer, and a bounded cache.
- `player-animation.cpp` applies the override at the clip-sample step, before
  weapon/aim/IK/tether layers. Base clip files are never written.
- Map editor M2 state: part/tick/key selection, key add/delete, per-channel
  nudges, interpolation cycle, undo/redo, save/reload, and a part-local viewport
  gizmo (2 move / 3 scale / 4 rotate, one undo per gesture, Esc cancel).
- Terminal command surface: `anim_part`, `anim_key`, `anim_nudge`,
  `anim_save`, `anim_reload`, `anim_undo`, `anim_redo`, plus the existing
  `anim_play/stop/scrub`.

### M3 — procedural layer (partial)

- New `src/entities/animation-procedural.{h,cpp}`: per-avatar
  `config/animations/procedural/<avatar>.json` (foot IK, aim, clearance),
  hot reload, atomic save, live preview.
- New `src/entities/animation-procedural-solver.{h,cpp}` (`AnimationProc`):
  one-bone foot IK query/solve, weapon muzzle clearance, per-actor smoothing.
- Normal-movement aim now adds look yaw to arms/head/torso and a torso pitch
  fraction with a head pitch clamp, using the procedural weights; it runs only
  when camera aim data is valid.
- Foot IK runs before the existing 0.01 m tether clamp. The tether verdict stays
  within budget.
- Weapon clearance: the `shoot` command is the single fire choke point; a
  blocked muzzle emits `anim.pose.weapon_blocked` and suppresses the shot.
- Procedural/IK section in the animation panel: live sliders for feet, aim, and
  clearance; save/reload.

## Evidence

### Builds

| Generation | DLL SHA-256 | Result |
|---|---|---|
| 843 | not recorded | M1 fix + override core compiled |
| 844 | not recorded | M2 terminal edit + aim/tether/clearance; foot IK axis wrong |
| 845 | — | quaternion IK with a guessed rest frame; leg over-rotated |
| 846 | — | exact rest frame; foot over-lifted (max 35°) |
| 848 | — | proportional controller; foot 3.5 cm low but 0.59 m behind |
| 849 | — | two-constraint solve; server crashed with ACCESS_VIOLATION (NaN pose) |
| 850 | `B4DEFA668F7C1A346B42FCA223845E0A41184A60F0CB06F244E59378E765F867` | crash guard; server/client alive; foot still behind (0.24 m left, 0.19 m right) |

The 850 hash is the last published DLL measured in this session. Generation 849
is unsafe: its server crashed on mode 61; do not use it. Earlier generation
hashes are in their `.dev/build-timings/*.json` summaries.

### Runtime runs

- `20261128_225332` (gen 843): `editor.anim.open/play/scrub/stop`, GUI scan 69
  widgets including the M2 edit buttons.
- `20261128_230742` (gen 844): terminal `anim_part leftArm`, `anim_key` tick 10,
  `anim_nudge rotation y 5`, `anim_save`, `anim_reload`, `anim_undo`,
  `anim_redo`; override file written; `anim.override.loaded`; tether verdict
  `matches=true`; `anim.pose.aim`; `anim.pose.clearance` clear.
- `20261128_230948` (gen 844, fresh process): `anim.override.loaded` for the
  saved `leftArm` override with the same base hash and no mismatch — restart
  persistence proven.
- `20261128_234113` (gen 849): `anim.ik.foot` diagnostic for both legs;
  `anim.tether.verdict`; `anim.pose.aim`.
- `20261128_234315` (gen 849): M2 save, then the **server crashed** with
  `ACCESS_VIOLATION` in `game-g849.dll` at `+0x7dfd52` (crash dir
  `.dev/crashes/20261128_234349`). The only 849 source change was the foot-IK
  solver; a degenerate rest frame produced a non-finite pose.
- `20261128_234613` (gen 850): server/client stayed alive; `editor.anim.save`,
  `anim.override.loaded`, `anim.pose.aim`, `anim.pose.clearance`,
  `anim.tether.verdict` all present. Proof records:
  `evidence-ac68f108c513`, `evidence-4c28720f881f`,
  `evidence-7d755f06c232`, `evidence-b1023347077b`.

### M2 acceptance

- Override path:
  `config/animations/overrides/monsternormal/mimita_sizing_6_crouched.json`.
- `leftArm` track at ticks 0/10/29/59; tick 10 carries the `y +5°` nudge.
- Base clip SHA-256 before and after save:
  `E68CC48E3FD8FFE383DEF13D5DDC5DE16C75E8E0C08C013F2C0D09644AEA743E`
  (unchanged).
- Restart loads the override with no `anim.override.base_mismatch`.

### M3 acceptance so far

- Tether: `anim.tether.verdict` `matches=true`, `max_out_len=0.00999999`,
  `over_budget_count=0` (gen 844 and 849).
- Aim: `anim.pose.aim` reports camera yaw -90°, pitch 10°, arm 1.0, head 0.8,
  torso yaw 0.35, torso pitch 0.25, head limit 55° (gen 849).
- Clearance: `anim.pose.clearance` reports a checked muzzle (clear in the
  tested standing pose; the blocked-shot path was not triggered).
- Foot IK: **not accepted**. Gen 850 reports `foot_z` 731.200 vs ground
  731.306 (left) and 731.176 vs 731.306 (right), with `behind_m` 0.241 / 0.187.
  The foot is still below ground and behind the hip. Gen 849 was worse and
  crashed the server; gen 850 guards the degenerate frame and stays alive.
- Server stability on the foot-IK path: gen 850 survived the full pinned run;
  the gen 849 crash is fixed by the finite/degenerate-frame guard.

## Not proven

- Foot on the ground and never behind the hip (M3 acceptance).
- The blocked-muzzle shot path (no wall/ceiling position was staged).
- GUI clicks on the M2/M3 scroll-area buttons: the panel scroll offset makes
  the scanned design rect hit the clip row above. Terminal commands are the
  stable proof path; the GUI buttons are present in the code and scan.
- Unique `map-editor-anim-gizmo-1..4` IDs: source-verified; the buttons are
  below the visible scroll area in the current panel and were not clicked.
- Human visual acceptance of the panel, gizmo, or pose.
- Local prediction snapping (`issue-f9d02184d3dd`) and visible=hit
  (`issue-bddc51d31e8b`) remain separate and unchanged.

## Files

```text
src/entities/animation-clip-sampling.h/.cpp      (new)
src/entities/animation-overrides.h/.cpp          (new)
src/entities/animation-procedural.h/.cpp         (new)
src/entities/animation-procedural-solver.h/.cpp  (new)
src/entities/player-animation.cpp
src/entities/aim-commands.cpp
src/mapeditor/map-editor.h/.cpp
src/terminal/weapon-commands.cpp
config/animations/overrides/README.md            (new)
config/animations/procedural/README.md           (new)
config/animations/overrides/monsternormal/mimita_sizing_6_crouched.json (test artifact)
```

## Build friction observed

- The dev-loop resource gate refused an approved build at 771/1148/1242 MB
  free (`reserve 1024`, `per_job 384`) on a 16 GB host; the same failed
  revision was then refused by the same-revision gate, so an explicit
  `--request build` seal was used after the approved request.
- A one-job crawl was observed for generation 845 and avoided/recovered by
  restarting the request; the final builds used 9–11 jobs and published.
- A stale `rocket-rl-smooth-collision` coordination request stayed `building`
  with no dev-loop attempt; it was released with the evidence in the issue.
- `packet_registry_codegen.py --check` was stale from another agent's packet
  edit; regenerated (80 packets) before the build.

## Follow-up source slice (implemented, build not yet proven)

After the gen-850 proof, the user asked for: gait blend with a near-1.0
override, absolute arms/head aim (0.9/0.9/0.5), and no rocket self-kill while
walking forward. Source changes:

- `animation-procedural`: new `gait` profile (weight, stride, lead, swing
  fraction, cycle) and `absoluteArms`; aim defaults now 0.9/0.9/0.5/0.5.
- `animation-procedural-solver`: phase-locked gait target blended by
  `gait.weight`; both feet are pulled toward a lead point ahead of the hip, with
  the swing curve offset by half a cycle.
- `player-animation`: absolute arm aim computed from the hand→camera-target
  direction, conjugated through the exact rest frame and blended by
  `armWeight`; head/torso keep the weighted additive aim.
- `weapon-rocket-launcher`: spawn is pushed clear of the owner (>=1.6 m) and the
  first sweep starts at the spawn, not the muzzle; emits `rocket.fire.origin`.
- `map-editor`: gait sliders and an **Unfreeze preview** button in the
  procedural panel.

A full shared rebuild (attempt `game-dll-20261129T001258503932Z-d3aa4f`,
generation 854) was still running at 263/651 translation units when this
changelog was written. Do not claim these are proven until that build publishes,
a pinned mode-61 run records `anim.ik.foot`, the muzzle/camera angle, and
`rocket.fire.origin`, and a human looks at the walk.

## Next step

Continue the foot IK with a **measured Jacobian** instead of analytic axis
guessing: at a diagnostic tick, apply a small +Δ to the leg pose around two
local axes, read the world foot displacement from `agent.snapshot`, and solve
the 2×2 (forward, z) target. The handoff has the exact commands and the current
numbers.
