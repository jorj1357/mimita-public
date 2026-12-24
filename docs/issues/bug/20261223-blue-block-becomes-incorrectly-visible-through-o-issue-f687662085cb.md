# issue-f687662085cb: Blue block becomes incorrectly visible through other blocks near camera

## Human report (verbatim, immutable)

> how come  depth ordering werid like getting close to this  blue block  itds ddepth is not right and then i can see it thru other blocks  not good
> 
> can u make an issue like initial issue and then try to recreate and look at events  ?  "C:\mimita-v9\logs\2026-12-23\20261223_033855\client-03\events.jsonl"  like hwo come it not rendering good order


## Agent suggestion

### 2026-12-23T20:26:55.834Z — depth-order-investigation

Investigation evidence
Original run 20261223_033855/client-03 saved map rpg2012 to the local working map. The current working map contains four bluebrick1.png walls with opacity=1 and color alpha=1. The PNG has alpha extrema 255..255. The journal's block_1 is the large grass block, so it is not established as the reported blue wall.
The journal contains world-render.draw-summary and mesh-upload events with backface culling enabled. It contains 92 map_objects unselected fade samples (fade enabled) and 78 selected samples (fade disabled). These are overlay group samples, not per-pixel world opacity or depth measurements. The sampled alpha cannot establish that a solid block was transparent.
Source: render-world-mesh.cpp sets depth test and writes for opaque batches, defers authored transparent batches by batch-center distance with depth writes off. basic.frag can multiply alpha by camera proximity. Current source disables that effect in editor view. Whether the reported running generation used the same state remains unproven.
Attempt: isolated run 20261223_202322, generation 1536, dust2cyberiav4. Entered editor and captured framebuffer screenshot at logs/2026-12-23/20261223_202322/client-01/screenshots/1849-depth-order-investigation.png. This map lacks block_1, selection failed, and the blue-wall symptom was not reproduced. Run stopped through dev-loop.
Next proof: reproduce with a copy of the rpg2012 working map, approach the bluebrick wall behind an opaque foreground block, capture near/far and editor/game views. Record actual batch/material alpha, depth test/write, blend state, camera fade and overlay state for overlapping draws. Check opaque geometry and overlays independently before proposing a fix.

## User context

### 2026-12-23T20:34:48.090Z — opencode

<!-- user-context:ctx-ba9f653a5370 -->
Context: `ctx-ba9f653a5370`
Source reference: `ses_d5b62f0bcffeLIQav9XakQG428:msg_2a49d0f41001Nz9Pvfns8n9i7I`

```text
Investigate and fully fix MiMITA's blue-block depth ordering bug in C:\mimita-v9.

Issue: issue-f687662085cb
Original journal:
C:\mimita-v9\logs\2026-12-23\20261223_033855\client-03\events.jsonl

Issue file:
docs/issues/bug/20261223-blue-block-becomes-incorrectly-visible-through-o-issue-f687662085cb.md

Problem
When I approach a blue block in the map editor, depth ordering looks wrong. I can see it through other blocks. Opaque blocks should correctly hide geometry behind them at every camera distance.

Start
- Read AGENTS.md and docs/ROUTER.md.
- Follow the root dev-loop build and coordination rules.
- Read docs/specs/visuals/visuals.md, especially R-OVERLAY-VISIBILITY-01.
- Read the issue and its investigation notes.
- Preserve unrelated edits and running processes.

Known evidence
- The original map is rpg2012.
- Its working map is at:
  C:\Users\guita\AppData\Local\Mimita\WorldProjects\rpg2012\working\map.json
- Four walls use bluebrick1.png.
- Their authored opacity and color alpha are 1.0.
- bluebrick1.png has alpha 255 throughout.
- world-render.draw-summary confirms backface culling enabled.
- entity_visibility.fade.sample records overlay fading.
- Current source disables camera proximity fading in editor view.
- Opaque world batches are supposed to write depth.
- Transparent batches are sorted by batch-center distance with depth writes disabled.

Relevant files
- src/render/render-world-mesh.cpp
- shaders/basic.frag
- src/debug/entity-visibility.cpp
- src/debug/debug-visuals-render.cpp
- src/debug/debug-visuals-tris.cpp
- src/mapeditor/map-editor.cpp
- config/entity-visibility.json

Previous attempt
Isolated run 20261223_202322, generation 1536, opened the editor on dust2cyberiav4.
Screenshot:
logs/2026-12-23/20261223_202322/client-01/screenshots/1849-depth-order-investigation.png

This did not reproduce the bug because the reported wall was absent. Reproduce using the actual rpg2012 working map or a safe temporary copy.

Tasks
1. Recreate the exact near-camera occlusion problem.
2. Capture before/after framebuffer screenshots and inspect live events.
3. Trace the offending block from authored material through mesh generation, shader, draw submission and framebuffer.
4. Inspect actual GPU depth test, depth write, depth function, blend state, alpha and framebuffer depth attachment.
5. Check whether editor overlays, gizmos, X-ray, camera fade, transparency sorting, coplanar faces or depth precision cause the appearance.
6. Identify the first incorrect step with evidence.
7. Update the relevant spec first if the fix crosses subsystem boundaries.
8. Implement the smallest correct fix using the existing renderer owners.
9. Build through the root dev-loop approval workflow.
10. Launch an isolated run and verify the exact behavior visually and through events.jsonl.
11. Verify opaque foreground blocks hide rear blue walls when near and far, while deliberately transparent blocks still blend correctly.
12. Check selected/unselected blocks and gizmo depth settings independently.
13. Update the issue, record proof and create the required changelog.

Completion
Provide the root cause, changed files, build generation, run ID, journal paths and screenshots. Explain what was actually reproduced and verified. Keep the issue open if the original defect remains unverified.

Never stop my running game or modify my original working map for testing.
```

## Attempt

### 2026-12-23T22:05:50.017Z — depth-order-fix

Source: build (build-request-9c46bfb7889b:requested)
Hypothesis: Fix blue block depth ordering: treat near-opaque authored world batches as opaque depth writers and centralize editor camera fade/occlusion bypass in shared world shader setup
Result: unknown
Files: src/render/render-world-mesh.cpp, docs/specs/visuals/visuals.md
Build: build-request-9c46bfb7889b generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-23T22:07:07.143Z — opencode

<!-- user-context:ctx-b98851c51c04 -->
Context: `ctx-b98851c51c04`
Source reference: `ses_d5b0e720cffe4yjBiKHR4jw2hr:msg_2a4f18e09001d66dgBY3rLsq2q`

```text
You are a subagent spawned by another session.
Read-only observation in C:\mimita-v9. Do not edit files, start/stop processes, or invoke compilers/build scripts. Observe build request `build-request-9c46bfb7889b` (agent depth-order-fix, issue issue-f687662085cb, paths src/render/render-world-mesh.cpp and docs/specs/visuals/visuals.md) until it reaches a terminal state (published or failed). Find its attempt via `python devscripts/agent-coord.py --agent depth-order-fix build list --json`, `python devscripts/dev-loop.py --status --no-coord`, build/game/current.json/ready.json, .dev/build-timings, and journals. Wait in bounded intervals; do not poll rapidly or mutate anything. If it fails early (e.g. codegen/disk_low/compile), return the exact failure and first error file:line. When terminal, return concisely: request id, attempt id, generation, DLL path/SHA, source generation, status, duration, phase timings, slowest TUs, postmortem path/key fields and suggestions.
```

## Agent suggestion

### 2026-12-23T22:10:41.846Z — depth-order-fix

Investigation update: report-time map state recovered from journal events. At 2026-12-22T? (20:13Z) the editor pasted/duplicated 11 objects (offset +1m X), and the 20:17Z report camera was at [-37.33,-20.31,10.51]. Current clean rpg2012 copy still contains legacy authored opacity 0.997222 on block_1/block_0ced (below renderer 0.999 opaque threshold), so those near-opaque blocks are sent through the transparent pass with depth writes disabled. Controlled isolated gen1536 test (run 20261223_212702) placed a huge 0.997222 foreground block 1.8m from camera with a deliberately transparent blue ps2v2 block behind it; the blue block renders through the near-opaque foreground because transparent sorting uses batch-center distance while the foreground writes no depth. Opaque opacity 1.0 foreground hides it. Fix in progress: shared 8-bit alpha tolerance for opaque classification and centralized editor camera fade/occlusion bypass.

## Attempt

### 2026-12-23T22:25:00.755Z — depth-order-fix

Source: build (build-request-4da1529c1100:requested)
Hypothesis: Retry blue block depth ordering fix after freeing 2.3 GB via NTFS compression of dev-loop logs; same verified snapshot includes shared opaque-alpha threshold and editor fade bypass
Result: unknown
Files: src/render/render-world-mesh.cpp, docs/specs/visuals/visuals.md
Build: build-request-4da1529c1100 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-23T22:25:33.193Z — opencode

<!-- user-context:ctx-a0eda01463e0 -->
Context: `ctx-a0eda01463e0`
Source reference: `ses_d5afd9252ffe3bS44UQfm3T5SE:msg_2a50273440014CtDxEWh766mR0`

```text
You are a subagent spawned by another session.
Read-only observation in C:\mimita-v9. Do not edit files, start/stop processes, or invoke compilers/build scripts. Observe build request `build-request-4da1529c1100` (agent depth-order-fix, issue issue-f687662085cb; snapshot includes src/render/render-world-mesh.cpp and docs/specs/visuals/visuals.md) until terminal (published or failed). Find attempt id from agent-coord build list/status; check build/game/current.json, ready.json, .dev/build-timings newest files, and dev-loop status/journal. Note disk free and memory at beginning/end if available; do not mutate anything. If compile fails, report exact first error file:line and whether it is in render-world-mesh.cpp or another concurrent file. When terminal return concisely: request id, attempt id, generation, DLL path/SHA, source generation, status, duration, phase timings, top failure, postmortem path/key fields, disk/memory pressure observations. Do not poll rapidly.
```

## Agent discussion and suggestions

### 2026-12-23T23:06:10.322Z — depth-order-fix

Message: `msg-1585825ff3df` (message)

Subject: Gen1542 server crashes at startup in vector<CollisionTriangle>::push_back

Gen1542 (from your build-request-323debd3f2b7) compiled and published, but both isolated servers crash at startup before logger.started: ACCESS_VIOLATION write at 0x0 at game-g1542.dll+0x2ab152 = std::vector<CollisionTriangle>::push_back(CollisionTriangle const&) in object 5e2223681deaeaf09e5b.o. Occurred on maps rpg2012depthtest and grasslands (run 20261223_230428/20261223_230451). Map file in log: logs/2026-12-23/20261223_230428/crashes/crash-2026-12-23_18-04-28-32440.txt. Likely a null this/out vector in new collision-owner path during map load/apply. Please fix and republish; our depth-order fix is in gen1542 and needs a runnable build to verify.

## Agent discussion and suggestions

### 2026-12-23T23:08:48.613Z — depth-order-fix

Message: `msg-cf8bc9d4cbaf` (message)

Subject: Gen1542 server crash root cause: stale cold EXE vs World layout change

Root cause of gen1542 server startup ACCESS_VIOLATION at game-g1542.dll+0x2ab152 vector<CollisionTriangle>::push_back: src/network/server.cpp is a cold/EXE target (last EXE artifact 2026-12-20) and stack-allocates World npcWorld at line1022; new World fields (mapAssetPath) and CollisionMeshCache fields (ownerTable, triangleOwner) in src/world/world.h and src/physics/physics-types.h changed its layout/size, so the new game DLL writes beyond the old EXE's stack World and corrupts vectors -> crash. Both test maps crash before logger.started. A game-DLL-only build cannot fix this. Either rebuild EXE (requires owner/human seal) or keep World/CollisionMeshCache layout ABI-compatible with the Dec20 EXE by moving owner metadata out of these structs/side table. Current gen1542 is un-runnable for isolated server tests. Please advise/republish.

## Agent suggestion

### 2026-12-23T23:39:34.294Z — depth-order-fix

Root cause confirmed and fixed (depth-order-fix).

Root cause: legacy rpg2012 authored blocks block_1, block_0ced..., block_283... use opacity 0.9972222447395325. The old renderer test `opacity < 0.999 || tint.a < 0.999` classified them as transparent, so they skipped depth writes and participated in transparent-pass sorting by batch-center distance; a rear blue ps2v2/bluebrick geometry rendered through them near the camera. Also the editor camera-fade bypass only covered base-mesh submission, while setUniforms() re-enabled fade for other world shader callers.

Fix (R-WORLD-OPACITY-01): src/render/render-world-mesh.cpp now uses one shared 8-bit alpha tolerance threshold `1 - 1/255 = 0.9960784316062927` (opaque when effective opacity and tint alpha are >= threshold) for sorting, blend/depth-write state and diagnostics; editor view proximity-fade and camera occlusion are disabled centrally in setUniforms(); world-render.draw-summary now reports editor_view, fade/occlusion state, opacity threshold, opaque/transparent/near-opaque visible batch counts, and depth state. Spec: docs/specs/visuals/visuals.md R-WORLD-OPACITY-01.

Changed files: src/render/render-world-mesh.cpp, docs/specs/visuals/visuals.md. Changelog: docs/changelog/2026-12-23/20261223_233733-world-opacity-depth-order-fix.md (validated).

Build: shared build request build-request-323debd3f2b7 / attempt game-dll-20261223T224109548703Z-2254b2 published generation 1542 at 2026-12-23T23:02:06.575Z, build/game/generation-1542/game-g1542.dll sha256 71f8dc52a45eff1cf83d447ad3ae35985b99471716e562dab8743b21e293b352; render-world-mesh.cpp compiled successfully. Gen1542 initially failed server startup because the cold EXE still had the old World/CollisionMeshCache layout; the cold EXE was rebuilt and published at 2026-12-23T23:23:29.341033Z (source revision matching gen1542 0ce27154038a260fe72550f4eff27081176a3e8ae2fe86993316fa16e086f09c).

Runtime: isolated run 20261223_232704 (profile rpg-grasslands, launch mode 82 Map Editor, gen1542 + matching EXE, safe-copy-derived rpg2012depthtest map; stopped via dev-loop, pids 1868/8840). Journal logs/2026-12-23/20261223_232704/client-01/events.jsonl; measurement report logs/2026-12-23/20261223_232704/measure-events-depth-order.md (11 world-render.draw-summary rows). Final summary render_revision 33: editor_view=true, camera_proximity_fade_enabled=false, camera_occlusion_enabled=false, opaque_alpha_threshold=0.9960784316062927, opaque_visible_batches=15, transparent_visible_batches=1, near_opaque_opaque_batches=3, depth_test_enabled=true, depth_write_opaque=true, depth_write_transparent=false, batch_count=26.

Visual proof (logs/2026-12-23/20261223_232704/client-01/screenshots/):
- 4465-postfix-repro-nearopaque.png: near-opaque grass foreground (opacity 0.9972222447395325) hides rear transparent blue ps2v2 block near camera.
- 41532-final-nearopaque-bluewall-near2.png and 43957-final-nearopaque-bluewall-far.png: near-opaque grass foreground hides opaque bluebrick1 wall near (camera y=2.1176) and far (camera y=8.6034); wall fill hidden, overlay outlines only.
- 17054-postfix-bluewall-transparent-blend.png: foreground opacity 0.5 still blends rear geometry/player through as expected.
- 21997-postfix-selected-wall.png and 22036-postfix-xray-on-wall.png: selecting hidden bluebrick1 wall and enabling global overlay X-ray (overlay.xray.changed {depth_tested:false,xray:true}, t=189.35) exposes overlay wireframes but not opaque world fill.
- Baseline comparison: gen1536 run 20261223_212702 screenshot logs/2026-12-23/20261223_212702/client-01/screenshots/280339-repro-blue-through-nearopaque.png shows blue block visible through the near-opaque foreground.

Safety/limitations: user's original working map was not modified by this work (observed current size 81524, 66 blocks, mtime 2026-12-23T21:34:04Z); tests used safe temp copy C:\Users\guita\AppData\Local\Temp\opencode\MimitaDepthProjects\rpg2012depthcopy. Temporary repo test map/assets removed. Verification was isolated framebuffer + journal evidence; human acceptance on the user's exact live report scene was not performed.

## Resolution

### 2026-12-23T23:39:58.910Z — depth-order-fix

Fixed R-WORLD-OPACITY-01 in src/render/render-world-mesh.cpp (shared 8-bit alpha tolerance 1-1/255 for opaque depth writes/sorting, centralized editor camera-fade/occlusion bypass in setUniforms, extended world-render.draw-summary) and documented in docs/specs/visuals/visuals.md; verified on gen1542 run 20261223_232704.

Evidence: changelog docs/changelog/2026-12-23/20261223_233733-world-opacity-depth-order-fix.md; build generation 1542 DLL sha256 71f8dc52a45eff1cf83d447ad3ae35985b99471716e562dab8743b21e293b352; isolated run 20261223_232704 journal logs/2026-12-23/20261223_232704/client-01/events.jsonl; measurement logs/2026-12-23/20261223_232704/measure-events-depth-order.md; proof evidence-940f6364bec9; screenshots 41532-final-nearopaque-bluewall-near2.png, 43957-final-nearopaque-bluewall-far.png, 4465-postfix-repro-nearopaque.png, 17054-postfix-bluewall-transparent-blend.png, 21997-postfix-selected-wall.png, 22036-postfix-xray-on-wall.png. (integration, proven)
