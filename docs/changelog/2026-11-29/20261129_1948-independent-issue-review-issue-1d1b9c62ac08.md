# Issue-1d1b9c62ac08 Independent Review

# Task

- Task ID: bounded independent review of issue-1d1b9c62ac08 (wake-36d9b1076768)
- Owner: issue-review-sweeper
- Focus: Payload Arcade NPCs fall through the world; readiness, proof, linked artifacts, latest journals
- Summary: Reviewed readiness/proof, published generation 894 identity, the new NPC collision diagnostics, the first retained funworld3 NPC journals (gen 894), and the first exact payload-gamemode NPC journals with the same spawn/gather source (payload1, gen 885). Appended one review (verdict `unverified`, review id 642) to issue-1d1b9c62ac08 and one process proposal to issue-9a4503f6ed68. No source, build, runtime, close, or fix performed.
- Status: REVIEW_RECORDED_UNVERIFIED (issue state `in_review`)
- Date, time, timezone: 2026-11-29T19:48:00Z

# Pre-existing changes

- The shared checkout already contained many other agents' uncommitted source and docs edits. This session edited no source and reverted nothing.
- Files created by this session: this changelog. The append-only review and suggestion were written through `agent-coord.py` / `CoordStore`.

# Requested behavior

Complete one bounded independent review: start with issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and the next discriminating check; then append one specific process proposal if the evidence supports it. Do not edit source, build, close, or claim a fix.

# Findings

- Readiness ready=true, score 8/8, missing=[]; one open task payload-arcade-npc-grounding (owner payload-arcade-collision-fix). `proof list --issue issue-1d1b9c62ac08` returns []; still no accepted runtime proof.
- Published generation 894: build/game/current.json generation=894, dll build\game\generation-894\game-g894.dll, code_hash ad765b5c3ffc18d4b58c0862f1c548a4b18239abf1ce473c49d19e2d3d5141af, generated 2026-11-29T19:04:55.203Z. Gen-894 snapshot and worktree both hash server-npcs.cpp a7329151, physics-collision-glb-main.cpp 91b8d4ee, physics-collision-glb-sweep-slide.cpp a6a1c27c. The gen-885 snapshot has the same server-npcs and glb-main, a different sweep-slide (17438b14).
- The fall-sample discriminator requested by prior reviews now exists at src/physics/movement/physics-collision-glb-main.cpp:611-693: exact_aabb_count, column_count, below_count, column_min/max, mesh_bounds_min_z, sweep/recovery fields. It is present in gen-885 and gen-894 journals.
- First retained funworld3 NPC journals (gen 894, map funworld3, gamemode goblin_test, arcade_collision=true, 5 NPCs): 20261129_191505/_192356/_193129/_193819, npc_triangles=44352, unknown_solid_triangles=19880, map_floor_z=22.574, below-map 2/4/5/2. All four stopped/failed before confirmed active mode, so they are not issue-scenario proof.
- Exact payload-gamemode NPC journals: 20261129_181420 (payload1, gen 885, status stopped) 43 spawn / 19 below-map / 587 fall; 20261129_175802 (payload1, gen 884) 61 spawn / 25 below-map; counter-run 20261129_181601 (mimita-pipes, payload, gen 885) 34 spawn / 1 below-map.
- payload1 gen-885 with the new probes: defender spawn feet z~2220 has column_count=0/below_count=0 and free-falls; mid-descent samples show column_count>0 with candidate_count=0 (NPC-100018 feet 1751.3 column=3 below=5; NPC-100020 feet ~2075 column=4-7 below=4-8). This favors a capsule-level gather miss at authored ledges, but spawn placement at z~2220 is also suspect (empty 30m column below).
- The exact combined funworld3 + payload + NPCs scenario is still unrun. Mode 57 remains the unexecuted check. Still no proof record.

# Specification alignment

- Followed AGENTS.md gates 0b/0c/0d/4: read coordination state, preserved the append-only human quote and prior reviews, kept build/runtime evidence separate, and made no source, build, or runtime change. Did not invoke a compiler, build.py, module worker, or a second dev-loop.
- No file leased by another agent was edited. Collision source and gamemode/map config are shared authority and were not changed.

# Exact implementation changes

- None. Append-only review on issue-1d1b9c62ac08 (verdict `unverified`, review id 642); one process suggestion appended to issue-9a4503f6ed68.

# Validation

- Build status: no build requested; no compiler or dev-loop invoked.
- Evidence read: `issue readiness`, `proof list`, `issue show`, `observe`, `sync`; build/game/current.json; build snapshots game-dll-20261129T190431118010Z-9a3f3e and game-dll-20261129T180140320515Z-5215c5; logs/2026-11-29 run.json + server-01/events.jsonl for 191505, 192356, 193129, 193819, 181420, 181601, 175802; config/gamemodes/goblin_test.json and payload.json; devscripts/dev-launch-modes.json.
- Review artifact: issue-1d1b9c62ac08 updated_utc 2026-11-29T19:47:52.639Z, review id 642, verdict `unverified`. Process suggestion persisted in issue-9a4503f6ed68 docs file.

# Measured evidence

- funworld3 gen-894: npc_triangles=44352, union=16096, unknown_solid=19880, map_floor_z=22.574207, spawn safe z 320.03-455.23; below-map 2/4/5/2 in the four runs.
- payload1 gen-885: npc_triangles=2358, map_floor_z=1113.354, 43 spawn, 19 below-map, 587 fall in 72.9s; "from" z 1040.8-1107.2.
- payload1 fall probes: NPC-100018 feet 1751.28 t=45.2, candidate=0, column=3, below=5; NPC-100020 feet ~2075, candidate=0, column=4-7, below=4-8.
- mimita-pipes gen-885 payload control: 34 spawn, 1 below-map, 471 fall.

# Limits

- No runtime or gameplay proof is claimed. The funworld3 gen-894 runs never confirmed active mode; the payload1 gen-885 runs are the exact gamemode but not the issue map and differ by one slide TU from gen 894. The exact funworld3+payload scenario remains unrun.
- First divergence is not uniquely assigned: both a capsule-level gather miss at ledges (nonzero column, zero candidate) and a spawn/vertical-coverage placement question (empty column below the defender spawn) remain consistent with the journals.
- The mode-57 exact check and the triangle-at-x,y discriminator are reported as the next step for the owner, not performed by this reviewer.
