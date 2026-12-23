# Implementation handoff — Luau player and NPC motion

Copy the task below into the implementation agent.

---

Implement `issue-f7861e3563d0`, Luau-authored movement and animation for players and NPCs in
`C:\mimita-v9`. Include camera FOV policy and demonstrate it in
My Creations > ffatest. Read the linked issue and
`docs/specs/movement/luau-player-npc-motion.md` for the target contract.
Follow AGENTS.md and docs/ROUTER.md. Use the root dev-loop and its approved
build requests only. Preserve other agents' edits and processes.

First inspect the current checkout and record a capability matrix on the
issue. For every rule, trace script registration through the actual native
consumer and runtime evidence. Mark supported, partial, missing or unverified.
Review the existing animation contract R-ANIM-LUA-01 and issue
issue-aba1be512746 before adding any pose system. Inspect the shared movement
kernel, NPC input APIs, camera and actor presets, avatar rig/clip registry,
replication and prediction, and ffatest's project scripts. Record exact paths
and symbols. Update the spec if code contradicts assumptions.

Implement the missing generic capabilities through existing owners. Luau
must own authored policy and animation composition for both actor kinds.
Keep collision, deterministic integration, validation and final pose
evaluation in the shared engine. Player input remains player input; NPC
decision scripts supply NPC input. Resolve and replicate validated policy
revisions at safe tick boundaries so client prediction matches the server.
Document precedence and cleanup for camera and movement overrides.

Expose state, clip, timing, blend and part-mask control through the existing
Luau capability registry and pose owner. Reuse the boy/girl GLBs and rigs.
Keep visual-only script output separate from gameplay-relevant poses.
Preserve phase and blend transitions without per-frame resets. Handle
invalid scripts, budgets, reloads, despawns and mode exit safely.

Migrate ffatest to a slower, editable Luau movement policy, editable FOV
and distinct idle/walk/strafe/crouch/jump/land animation composition. Remove
the competing ffatest JSON policy decisions once the new path is proven.
Keep existing profiles available for other modes. Do not silently change
global movement or animation defaults. Identify tuning choices as such.

Use the canonical build approval and runtime workflow. Prove a live editor
save changes the running player and NPC policy, FOV and clips without a
C++ rebuild. Compare grounded and airborne behavior, player/server
prediction, both rigs, independent arm layers, animation transitions and
restoration. Test invalid edit rollback and a second mode. Pin build and
script hashes, run IDs, journals and screenshots. Record measured speed,
prediction error, pose continuity and performance. Get human visual review
for Gate 2. Keep any unproven requirement open with evidence.

Return changed files, the capability matrix, build/run identities, proof
links, remaining gaps and exact steps for the creator. A compile or source
review alone is insufficient.

---
