# Rocket League physics, damage and collision-debug proof — 2026-12-10

## Summary

Fixed the first incorrect owner for the reported Rocket League symptoms instead of tuning values. The seated driver self-damage came from the generic body-contact damage path treating the vehicle chassis as a damage part; the live proof now shows zero damage while driving. Wall/side contact came from the +0.20 m wall envelope and swept recovery being treated as load-bearing `grounded` contacts; they are now evidence-only and only a current-pose in-reach ray can grant grounded/adhesion/drive/air-control-off. The swept contact point was reconstructed from the hub distance instead of the sample origin, displacing the contact by up to one tick of motion; that math is fixed. The Nissan Skyline GLB is wired as a render-only shell, and the collision-debug view now draws the exact chassis wireframe and the actual wheel rays with arrowheads, hit tips at the recorded contact point, dashed misses at the query limit, and labelled lateral/extended/swept samples. The overlay itself had never rendered because the global debug line flush was gated on a legacy category; that gate now also opens for `vehicle_wheels`. Finally, chat/voice commands now expand the existing shared alias table, so spoken `vb` reaches `va_infboost 1`.

## Changed files

- `docs/specs/vehicles/rl-freeplay-1to1.md` — added `R-RL-WHEEL-CONTACT-KIND-01`,
  `R-RL-NO-ACTOR-DAMAGE-01`, three decision-log entries, and the proof/gap
  record for the overlay.
- `src/vehicles/vehicle-types.h` — per-wheel `ContactKind`, per-ray sample
  kind/max/hit point/triangle/solid id, render-shell spec key.
- `src/vehicles/vehicle-system.cpp` — contact-kind classification, swept
  contact-point fix, exact lateral-ray contact point, per-ray journal
  serialization, grounded/force/drive gating, render-shell application.
- `src/vehicles/vehicle-config.cpp`, `config/vehicles/octane_rl.json` —
  `renderShell` key pointing at the Skyline GLB (physics values untouched).
- `src/vehicles/vehicle-render.cpp` — arrowheaded rays from stored origins,
  hit/miss styles, labels, ghosted decorative wheels, same-pose chassis box.
- `src/vehicles/vehicle-commands.cpp` — explicit "debug master off" notice.
- `src/physics/physical-entity.cpp` — uniform, measured Skyline shell
  placement for `vehicleChassis` only.
- `src/debug/debug-visuals-scene.cpp` — flush debug lines when the vehicle
  overlay is enabled.
- `src/network/server-body-contact.cpp` — mode-scoped no-actor-damage guard.
- `src/network/server-packet-chat.cpp`, `src/devtools/terminal.{h,cpp}` —
  one shared alias resolver used by chat and terminal.
- `src/engine/engine-tick-render.cpp` — build-repair namespace qualification
  for `MimitaNet::HoldStateEntry` / `MimitaNet::HOLD_TARGET_PART`.

## Decision record

- Problem and observed evidence: run `20261210_154414_01` logged 2,478
  `impact.body_contact.applied` for the seated driver (first tick 361 at
  3.2637 m/s, 80 damage), 116 of 197 sampled wall-speed contact rows were
  envelope-only, the swept sample distance was measured from the hub, and the
  overlay produced zero colored pixels even with `dbgvis 1` because
  `drawDebugStuff` returned before `flushDebugLines`.
- Options considered: (a) tune wheel size/sticky force to hide the wall and
  landing gaps — rejected because the measured first divergence is contact
  classification, and tuning would violate the RocketSim reference numbers;
  (b) keep the wall envelope as `grounded` — rejected because it grants
  adhesion up to 0.2 m from the surface and contradicts
  `R-RL-WHEEL-ADHESION-01`; (c) keep gen1177's global seated-driver immunity —
  rejected because it makes every seated player immune to every moving part in
  every mode; (d) add a new alias table for chat — rejected as a duplicate of
  the existing `config/command-aliases.json` owner.
- Chosen: classify each wheel sample and make only `primary_in_reach`
  load-bearing; fix the swept point math; scope the damage guard to
  `vehicle_freeplay`/`vehicle_arena`; wire the Skyline as render-only from the
  measured GLB bounds and the actual collision box; reuse the one alias owner;
  open the existing debug flush when `vehicle_wheels` is on.
- Why chosen: it fixes the measured owner with no tuned physics value, keeps
  the accepted wheel/mass/inertia numbers, and makes the overlay's drawn data
  identical to the journaled query.
- Falsifiable check: on a pinned generation, a driving `vehicle_freeplay` run
  must have zero damage events; no grounded wheel may lack a
  `primary_in_reach` ray; the landing scenarios must pass; and a capture with
  `vehicle_wheels` on must contain cyan/orange/magenta ray pixels with hit
  tips at the journaled points within 0.01 m.

## Validation and evidence

- Source: all edited translation units compiled in attempt
  `game-dll-20261210T183852811363Z-7e59c0` (vehicle-system 25.7 s,
  vehicle-render 5.5 s, vehicle-config 12.7 s, physical-entity 27.5 s,
  server-packet-chat 45.9 s; `server-body-contact` and `engine-tick-render`
  reused valid objects). The overlay flush TU compiled in
  `game-dll-20261210T190323111983Z-bc992f`.
- Build: generation 1191 (`code_hash ee7715a5…`) and generation 1192
  (`code_hash cd0b09ed…`) published; PID 19732 hot-loaded both without a
  restart. Two corrupt 288-byte cache objects (`scenario-recorder`,
  `pause-menu`) were quarantined as `.corrupt-20261210T185130Z` to clear a
  link-only failure; the action is recorded in the build-friction issue.
- Runtime (gen 1191): `rocket_freeplay_no_damage_v1` PASS on
  `20261210_185750` — 0 damage events, 137 attitude rows, 10 full-throttle
  state rows. `rocket_wall_climb_speed_v1` PASS on `20261210_185844` — 62 wall
  samples, 16 wall-grounded, 0 grounded wheels without `primary_in_reach`,
  13 envelope and 7 sweep uses evidence-only. `rocket_landing_side_wheels_v1`
  PASS `20261210_185939`; `rocket_landing_rear_wheels_v1` PASS
  `20261210_185955`.
- Runtime (gen 1192): overlay capture `20261210_190711` tick 327
  (`327-rl-overlay-matched.png`) shows the Skyline inside the wireframe with
  arrowheaded rays and labels; 773 cyan / 791 orange / 164 magenta pixels.
  Matched query tick 60 has four `primary_in_reach` wheels at z=0.0 and the
  rest pose differs by 3.6 mm.
- Measurement only, no blind change: rear-vs-front settle at >5 m/s is 0.21 s
  vs 0.82 s, but 2–5 m/s is 0.46 s vs 0.20 s; dodge actual rotation already
  uses the quaternion delta and has no 360° termination. Ball snap was not
  reproduced (0 corrections in the live run); the 60 m/s cap conflict remains
  recorded and unchanged.
- Open: the non-vehicle body-contact positive control is unproven (mode-58
  scenario could not pin the DLL; a sandbox crate probe stalled before active
  mode), `debug.hitboxWireThicknessM` is still unused (1 px lines), and the
  `server-body-contact.cpp` file also carries another agent's uncapped-damage
  and impact-sound changes which were preserved.
- Human acceptance: not claimed. The creator has not reviewed the Skyline
  alignment, overlay readability, or handling feel.
