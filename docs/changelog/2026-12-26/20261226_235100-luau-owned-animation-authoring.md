# Luau-owned animation authoring: Map Editor live save, applied skeleton and rendered-frame proof

- Task ID: luau-anim-authoring
- Owner: luau-anim-authoring
- Issue: issue-aba1be512746
- Rule: R-ANIM-LUA-03
- Status: technical vertical slice implemented and runtime-proven on generation 1622; human visual acceptance pending.

## Summary

- Added server capabilities `mimita.animation.claim`, `mimita.animation.set_pose`, and read-only `mimita.animation.rig_info`.
- A claimed actor is fully Luau-owned. The existing final pose owner `Player::updateProceduralAnimation` takes the Luau-owned branch before legacy freeze and ragdoll paths, writes neutral or submitted local transforms to the skeleton once, updates world transforms once, and returns. Legacy clips, AimBody, weapon poses and ragdoll capture do not run for that actor.
- `set_pose` accepts arbitrary rig node names, local Euler rotation, translation and scale. Validation is atomic; unknown nodes, unsupported spaces, non-finite/out-of-range values reject the whole intent and keep the previous valid pose. Rejections are rate-limited per actor.
- Evidence originates at the owners that do the work: `anim.script.activated` at claim activation, `anim.script.evaluated` after the Luau capability validates the intent, `anim.script.pose_applied` from the final skeleton owner after reading applied local/world transforms and parent transforms, and `anim.script.render_consumed` from `Player::renderCurrentPose` with a render frame id and pose identity.
- Safe fork `rpg2012_anim_proof` of local RPG project `rpg2012` (Proximity) was used. The real `rpg2012` project was not modified.
- Proven acceptance chain in one process and generation 1622: open project in Map Editor -> open canonical `scripts/animation.luau` editor buffer -> Play Test -> Luau claim/pose -> save edit from 55 to 85 degrees -> hash change -> compile/reload -> new revision -> applied left-arm change 57.38 to 85.80 degrees -> rendered frame; invalid Luau rejected retaining previous revision; fix to 15 degrees activated; external same-file replacement to 65 degrees detected and activated.

## Decision record

- **Problem and observed evidence:** The existing Luau animation path owned only a fixed six-part declarative policy evaluated by legacy C++ composition. It had no arbitrary rig-node pose submission, no full legacy disablement, and no requested-versus-applied or renderer-consumption evidence. A first proof run found clock-domain mismatch between script tick and `movementSimulationTick`, node-set differences across NPC rigs, unbounded rejection events, and a distinct presentation `Player` copy for the local player.
- **Options considered:** (a) extending `animation.procedural` six-part schema was rejected because it keeps engine-owned composition and cannot control arbitrary nodes; (b) a second pose writer was rejected because it conflicts with ragdoll and final pose application; (c) client-side Luau pose evaluation was rejected because it creates multiplayer disagreement; (d) emitting applied events from the capability was rejected because it would report requested, not applied, transforms.
- **Chosen option:** server Luau submits one local pose intent per claimed actor; the existing final pose owner validates/applies it atomically before legacy branches; renderer reports the pose identity it consumes at `Player::renderCurrentPose`.
- **Why:** one writer, no JSON animation edits, no engine rebuild for ordinary script behavior changes, and causal evidence from the actual evaluator, skeleton owner, and renderer.
- **Falsifiable check:** on one generation, editor save changes script hash and revision, applied left-arm differs by the authored amount with error <= 0.1 degree and `legacy_contribution=0`, an invalid save leaves the previous revision/hash and pose active, external same-file write activates a new revision, and a renderer event names the same revision/intent with a later frame id. All checked in run `20261226_234503` (main) and `20261226_234811` (external).

## Build evidence

- Published generation 1622, attempt `game-dll-20261226T234404136301Z-3303bc`, request `build-request-fccb0ac845ab`; DLL `build/game/generation-1622/game-g1622.dll`, SHA-256 `4af69594ed43836b5dd35c6746200615b9ce2ca5da6b6197bfcaeda0854c6791`. Prior supporting generations: 1618 (`78e7f4c2…`, first full compile), 1619 (`fa73f17a…`, sampling fix), 1620 (`527da63b…`, rig_info/throttle), 1621 (`fee3ade7…`, identity correlation). No compiler/build command was invoked directly; all through approved root dev-loop requests.

## Runtime evidence

- Main proof run `20261226_234503`, client PID in journal, EXE artifact `2026-12-26T22:53:04.443557Z`, DLL generation 1622. Scenario result `logs/2026-12-26/20261226_234503/scenario-results/rpg_luau_animation_authoring_v1-scenario-rpg_luau_animation_authoring_v1-f23b3b24.json`: PASS.
  - Script hash A `dc51a0537844…` revision 1; B `ccad51b67d7a…` revision 2; invalid hash `9ad6f27b77ff…` rejected with compile error retaining active B; C `55bbafe3c9e7…` revision 3.
  - Left arm requested/applied Euler X: A 57.3770/57.3770 deg; B 85.7991/85.7991 deg; C 15.7991/15.7991 deg; angular and position error 0.0 for sampled part; `legacy_contribution=0.0`.
  - Save-completion to first rendered frame of new revision: B 17.4 ms, C 28.8 ms (client monotonic `t`).
  - Render frames consuming revisions: 2406, 4433, 6450; same hashes/revisions as applied poses.
  - Screenshots `1360-luau_anim_hash_a.png`, `2502-luau_anim_hash_b.png`, `4368-luau_anim_hash_c.png`; pixel differences >20 between A/B 43,984 pixels and B/C 37,272 pixels. Automated diff only; human visual acceptance not claimed.
- External same-file proof run `20261226_234811`: writer replaced canonical working file on disk (VS Code-style save), hash `9c95f9b0…` -> `f5729365…`, `luau.script.reloaded` reported 9.0 ms detection-to-reload, left arm applied changed 69.6178 to 27.3770 deg, render frame 2540 consumed revision 2; scenario result PASS. File mtime to first new render 25.4 ms.
- Persisted summary: `logs/2026-12-26/20261226_234503/luau-anim-proof-summary.json`.

## Remaining gaps / not claimed

- No actual mouse/keyboard GUI click automation was used: project open, script buffer edit/save and Play Test used the shared Map Editor/editor command surfaces. The canonical editor buffer/file owners and Play Test path were exercised, but human visual GUI acceptance remains pending.
- Player proof is complete. NPC proof is not: the RPG-authored NPC rig had no `head` node, server-side spawned humanoid NPCs reported no loaded rig during this playtest, and the recipe correctly refused to submit unknown nodes. NPC pose/render evidence therefore remains open.
- Coordinate spaces other than local are rejected by validation; authored clips, native math/clip/ground/IK primitives, blend/transition library, foot placement, ragdoll handoff, and multiplayer client pose replication were not implemented in this slice.
- Screenshots were hash/pixel-diff checked, not human-inspected.

## Changed files

- `src/entities/luau-animation-authoring.h` (new)
- `src/entities/player-animation.cpp`
- `src/entities/player-render.cpp`
- `src/luau/luau-script-host.cpp`
- `config/luau/capabilities.json`
- `config/luau/mimita-api.luau`
- `docs/specs/mods/luau-api-reference.md`
- `docs/specs/animations/animations.md`
- `config/hot-reload/packet-ledger.json` (generated refresh for stale shared input)
- `docs/changelog/2026-12-26/20261226_235100-luau-owned-animation-authoring.md`
