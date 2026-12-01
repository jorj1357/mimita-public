# Attack timeline editor: phases and active spheres

- Timestamp: `2026-11-30T15:30:00Z`
- Agent: `anim-attack-editor`
- Issue: `issue-f671d8d149fd`
- Generation 945 (`src/mapeditor/map-editor.cpp` + the new attack model)
- Pinned runtime `20261130_152233_anim-attack-proof`
- Proof: `evidence-6cc1b575abab` (`attack.saved`),
  `task-proof-a49b204ab5fb` (`attack.preview.sphere`)

## Delivered

1. **Attack definition model** (`src/combat/attack-definition.{h,cpp}`): phase
   ticks (windup/active/recovery/return), bounded sphere tracks (stable id,
   actor-relative centre, radius, active-phase window), validation (active
   positive, sphere windows inside active, ≤32 tracks, duplicate ids rejected),
   atomic save/load at `config/attacks/<avatar>/<attack>.json`.
2. **Editor draft and commands** — `attack_edit`, `attack_phase`,
   `attack_sphere_add/remove`, `attack_sphere_center/radius/window`,
   `attack_save`, `attack_reload`. Selecting an id loads an existing definition
   or creates a new draft for the current animation target's avatar.
3. **Panel** — attack timeline block in the map-editor animation panel: phase
   tick sliders, sphere selector, centre/radius/active-window sliders, save and
   reload. (Commands are the scripted path; the panel uses the same methods.)
4. **Non-damaging in-world preview** — at the animation scrub tick, active
   spheres are drawn as wire spheres on the preview actor (or local actor) and
   reported at 1 Hz by `attack.preview.sphere` (attack, tick, active_phase,
   drawn_spheres). No server call, no damage, no gameplay state change.
5. **Events** — `attack.editor.selected`, `attack.phase.edited`,
   `attack.sphere.edited`, `attack.saved` (content_hash), `attack.save.rejected`,
   `attack.reloaded`, `attack.reload.rejected`, `attack.preview.sphere`.

## Runtime evidence (gen 945, runtime 20261130_152233_anim-attack-proof)

```
attack_edit claw_test            -> attack.editor.selected found=false
attack_phase active 10           -> attack.phase.edited total_ticks=36
attack_sphere_add claw           -> attack.sphere.edited add
attack_sphere_center claw 0 0 1.5
attack_sphere_radius claw 0.6
attack_sphere_window claw 0 10
attack_save                      -> attack.saved
  content_hash=21a0c6f5461c950b981cbc7c53f25eaa13f6b227fe6de19f06e76e826ff3239c
anim_scrub 8                     -> anim.editor.scrubbed tick=8
                                 -> attack.preview.sphere tick=8 active_phase=true
                                    drawn_spheres=1 spheres=1
```

The saved JSON contains the phases
`windup 6 / active 10 / recovery 12 / return 8` and the `claw` sphere
`center [0,0,1.5] radius 0.6 active [0,10]`. The proof file was removed after the
run; journals and proof records persist.

## Not done in this slice

- **Server consumption / real damage** from an attack definition: the model is
  client-authored and previewed only. Wiring it to the shared combat owner (and
  to the actor preset) is the next slice; it must stay server-owned.
- **Per-phase body/weapon pose tracks inside the attack definition**: the model
  currently carries phases + spheres; the action phase pose contract applies to
  the weapon/action path. Merging the two is a follow-up.
- **Override-aware marker retiming** remains open.
- **Test-run blocker** (`issue-32c0f38eb701`) still forces `start-runtime` for
  proofs; isolated test runs are blocked by the pending EXE link failure.
- Human visual check of the sphere preview is still required.

## Build notes

Two failed attempts were fixed before 945: the attack fields were declared in
the editor state instead of `MapEditor`, and the debug sphere color was a
`vec3` instead of `vec4`. Generation 945 published with `map-editor.cpp` under
`changed_sources` and the new attack source linked (otherwise the DLL would
have failed on undefined symbols). No packet, collision, or gameplay data
changed.
