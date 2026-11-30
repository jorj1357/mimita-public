# Action return-to-idle phase, end to end

- Timestamp: `2026-11-30T06:05:00Z`
- Agent: `anim-editor-return`
- Issue: `issue-f671d8d149fd`
- Generation 929 (928 compiled `melee-client.cpp`, `weapon-melee-config.cpp`,
  `weapon-viewmodel.cpp`; 929 includes them)
- Pinned runtime `20261130_055742_anim-return-proof`
- Proof: `evidence-28fe404afb8d`, task proof `task-proof-67fe8108854f`

## Delivered

1. **Parser** — `MeleeAction` gained `returnTicks` (from `phases.return.ticks`
   or top-level `return_ticks`, 0..999) and `proceduralReturn`
   (`procedural_pose.return`, with `hasReturnPose`). `totalTicks()` now includes
   the return segment.
2. **Procedural pose** — `resolveMeleeProceduralPose` handles phase `return` by
   blending recovery → return pose (fallback: base), so the arm settles instead
   of snapping.
3. **Local phase machine** — `melee-client.cpp` resolves a return phase after
   windup+active+recovery and reports it as `return` (phase index 3; only the
   existing `index == 1` active checks care about active).
4. **Remote phase emission** — `multiplayer-interpolation.cpp` emits
   `_return` in `weaponPoseActionState` for animation-only authored actions and
   logs an edge event `action.phase.resolved` (actor, actor_id, action, phase,
   elapsed_tick) on every phase change. The per-phase viewmodel attachment from
   1b therefore applies to the return segment too.
5. **Claws data** — `config/weapons/monster_goblin_claws/config.json` phases now
   are windup 6 / active 8 / recovery 12 / **return 8**, with a return pose equal
   to the base pose. Total action 34 ticks; NPC re-attack is
   `total + 20 = 54` ticks (server-owned).

## Runtime evidence (gen 929, runtime index)

`action.phase.resolved` for `claw_swing` on roster NPCs:

```
NPC-200008 windup elapsed 0
NPC-200008 active elapsed 6
NPC-200008 recovery elapsed 14
NPC-200008 return elapsed 26
NPC-200004 windup 0 / active 6 / recovery 14 / return 26
```

Phase counts in the pinned journal: windup 20, active 17, recovery 17,
return 13. The boundaries match the authored 6/8/12/8. Required events present;
no phase event outside the four authored phases.

## Honest gaps

- **Damage is not gated to the active phase for contact claws.** The claws still
  use the physical-contact owner (`melee_contact.enabled` mechanics on the
  hand), which is continuous while in range. The authored action and its return
  are presentation-only, as the spec says, but "damage only in active" for this
  weapon is not implemented yet; that is the action damage-window slice.
- **1b marker retiming** still needs an override-aware timeline source (the
  melee clip-timeline index reads library JSON directly).
- **1c in-world monster preview actor + attack timeline** not started.

## Build / environment notes

- Generation 928 compiled the changed files successfully; generation 929 (a
  vehicle change) reuses them. The agent's own build request was rejected while
  concurrent builds ran; the coordinator later shows it published because the
  same content was built.
- **Test runs were blocked** by a pending EXE build from another agent whose
  link failed (`undefined reference to ActorCollisionConfig::instance()` and
  `NpcDifficultyConfig::pollReload()` from `src/network/server.cpp`). The proof
  therefore used a named runtime (`--request start-runtime`) with the published
  EXE artifact and generation 929. This EXE link failure is a live blocker for
  test-run proof and should be recorded on the build-friction thread.
- No packet, collision, movement, or profile data changed.
