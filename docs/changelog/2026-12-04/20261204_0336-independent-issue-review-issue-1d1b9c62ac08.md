# issue-1d1b9c62ac08 Independent Issue Review

# Task

- Task ID: bounded independent review issue-1d1b9c62ac08 (wake-33f75cfcecb0)
- Owner: issue-review-sweeper
- Focus: `Payload Arcade NPCs fall through the world`; readiness/proof status, linked artifacts, latest journals, and whether the exact funworld3+payload scenario has been run.
- Summary: Verified readiness and proof state, read the issue history, current published build and worktree collision-source hashes, and recent funworld3/funworld3+payload journals. Appended one review (verdict `unverified`, review id 809) and one confirming measurable process proposal to issue-91e3384b219b. No source, build, test, or runtime was started; nothing was closed and no fix was claimed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T03:36Z

# Pre-existing changes

- The shared checkout contains many other agents' uncommitted edits (config, devscripts, src, docs). This session edited no source and reverted nothing.
- Files created by this session: this changelog and append-only issue records written through `agent-coord.py issue review` / `issue suggest`.

# Requested behavior

- Complete one bounded independent review of issue-1d1b9c62ac08 starting from issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append observed facts, inference/uncertainty, contrary evidence, and one next discriminating check. Then do a short process review and, if evidence supports it, append one measurable proposal to the best existing improvement issue. Do not edit source, build, close, or claim a fix.

# Findings

- Readiness: ready=true, score 10/10, missing=[], state=in_review, tasks=1. The only open task is payload-arcade-npc-grounding (owner payload-arcade-collision-fix); `proof list --issue` is empty and the board shows that task's proof result=unproven.
- Current published generation 1017: code_hash 7d2677f4b32d7a85..., generated 2026-12-04T02:52:51.879Z from snapshot game-dll-20261204T024336179901Z-9b495d. Its change_report is camera/vehicle only; no NPC collision source.
- Worktree/published mismatch: server-npcs.cpp is ef51594f in the worktree but 5ec4c206 in the gen-1017 snapshot; the two newest snapshots (b946e0, 452936) contain ef51594f. dev-loop status is `source_changed build=published_stale`, so the published 1017 DLL does not include the current worktree NPC nav/stitch edit.
- Collision-source delta since the 2026-12-03 (gen 976) review: physics-collision-glb-main.cpp changed 91b8d4ee -> 8ea0ff23 (present in gen 1012/1017). Diff is +122/-3: early-outs that skip the phase-5 emergency stuck-escape when phase-3 depenetration is clean and the root is unchanged, skip redundant skeleton rebuilds, and add `collision.early-out-window` telemetry. This is behavior-relevant, not diagnostics-only.
- New strongest evidence on the issue map: logs/2026-12-04/20261204_000503 (launch mode 78 survive_disasters, funworld3, game_generation=1012, game_dll_sha256=3385dd77..., status stopped, client active_mode_tick=1983) has 56 npc.spawn.resolved, 45 npc.below-map.respawned across 9 actors (200000-200008), 2227 fall-samples, and 347 collision.early-out-window. survive_disasters.json has arcade_collision=true and world_streaming.enabled=false, the same static path payload uses. Counter-run 20261204_002524 has 30 spawn and 8 below-map.
- Traced actor NPC-200002 (000503): feet 310.55 at t=676.12 (cand=6 exact=6 col=9 below=11 wc=true) -> 304.69 (cand=2) -> 282.05, 241.88, 184.28, 109.17, 22.03 with candidate=exact=column=below=0 throughout -> below-map at z=15.41 (floor 22.574). The final ~290 m descent is an unauthored void/off-edge, not a capsule gather miss.
- Early-outs fired on essentially every solve in that run (example window: depenetration_clean=542, stuck_check_skipped=542, floor_transform_rebuild_skipped=542, emergency_ms=0.0), so the emergency path is not what stopped the falls.
- Exact issue scenario still unrun: zero retained run.json with launch_mode 57 and zero funworld3+payload journal; funworld3 runs are survive_disasters (gen 999-1012) and funworld3nothing only.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/4 and the proof rules: kept build evidence separate from runtime proof, made no source/build change, did not close the issue, and did not duplicate the existing process proposal (added a confirming instance + extension to the 2026-12-03 proposal).
- Followed `docs/specs/dev-loop/agent-self-improvement.md`, `docs/specs/dev-loop/agent-proof-and-verification.md`, and `docs/workflows/issue-intake-and-triage.md`.

# Exact implementation changes

- None. Append-only issue review + suggestion and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, dev-loop build request, or second loop invoked.
- Commands used: `agent-coord.py begin/sync/observe/issue readiness/issue brief/proof list/proof status/issue review/issue suggest`, plus read-only inspection of build/game/current.json, .dev/build-snapshots, logs/2026-12-04 run.json/events.jsonl, config/gamemodes/{payload,survive_disasters}.json, and devscripts/dev-launch-modes.json.
- Review artifact: issue-1d1b9c62ac08 review id 809, 2026-12-04T03:36:22Z.
- Process proposal: appended to issue-91e3384b219b at 2026-12-04T03:3xZ (escalate a repeated unexecuted top check into one claimable task, with owner-inactive trigger).

# Measured evidence

- funworld3 000503 (gen 1012): spawn 56, below-map 45 across 9 actors, fall-sample 2227, early-out-window 347; npc_triangles 44364, removed 0, unknown_solid 19880, map_floor_z 22.574207.
- funworld3 002524 (gen 1012): spawn 30, below-map 8.
- NPC-200002 descent z 310.55 -> 15.41 m with candidate=exact=column=below=0 for the final sampled ~290 m.
- Published gen 1017 code_hash 7d2677f4...; glb-main 8ea0ff23 (gen 1012/1017 and worktree); server-npcs worktree ef51594f vs gen-1017 snapshot 5ec4c206.
- Zero retained launch_mode 57 run.json across all logs.

# Regression review

- Regression entry appended: no. No behavior or code change was made by this session. Note: the collision early-out change (8ea0ff23) is newer code on the grounding path and is not proven for actors that previously relied on the emergency stuck-escape.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable.
- Still unverified: exact payload+funworld3 scenario; whether survive_disasters spawn placement generalizes to payload; effect of the unbuilt server-npcs ef51594f edit; whether off-edge falls on funworld3 are intended.

# Agent handoff context

- Owner of the fix task: payload-arcade-collision-fix (inactive); issue-1d1b9c62ac08 remains in_review with no accepted runtime proof.
- Next discriminating check: run launch mode 57 on gen 1017 (or the next build containing server-npcs ef51594f) via the root dev-loop isolated path, require real active mode + pinned game_generation/DLL SHA + npc.spawn.resolved/npc.collision-world.summary/npc.trace, then classify each below-map actor (empty column -> placement/catch geometry; candidate=0 with exact/column>0 -> gather; initial_candidates>0 with sweep_hits=0 -> sweep).
- Cheap follow-up: confirm on the installed funworld3 mesh that NPC-200002's descent column (x~162-170, y~92-102) has no triangles between z~305 and boundsMin.
- Do not redo: this review's evidence collection. Do not reuse survive_disasters/dust2/payload1/mimita-pipes as payload+funworld3 proof.
