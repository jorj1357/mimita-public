# issue-141261659b8e: One shared build train per N agents, edit-conflict history, and fast build feedback

## Human report (verbatim, immutable)

> all agents are supoesd to be doing 1 buidl lke
> all 3 agnets, all N agents  no matter the number
> all must agree on 1 single build like that build has all edits that all u made
> not 1 agnet = 1 build, its  N agents = 1 build
> all agents share 1 singel build all agents  communiate and  sync somehow  to ensuer that they are all just building  1 thing
> edits while a build is running is fine just do the smae thing  it shoudlnt kill the exisitng build


## User context

### 2026-12-10T22:13:32.542Z — opencode

<!-- user-context:ctx-6193e96716a8 -->
Context: `ctx-6193e96716a8`
Source reference: `ses_da1be022effehWVKO77dFCO3JI:msg_26204cf360015973ZFlcfeY4l9`

> Start P0 from issue-141261659b8e: add the end-to-end build timer, the pre-link/cache assertion, the build train, and the paging/RAM admission guard. Measure seal → activated before and after. Then split map-editor-commands.cpp.

## Review (implementation-progress)

### 2026-12-10T22:22:51.856Z — build-p0-train

Reviewer: build-p0-train

P0 implementation progress: timer, pre-link assertion, pressure guard, train CLI

Implemented (Python/dev-loop; no game-DLL compile):
- End-to-end timer: `end_to_end` (`seal_utc`, `build_start_utc`, `published_utc`, `seal_to_start_seconds`, `start_to_published_seconds`, `seal_to_published_seconds`) in the build summary, postmortem, and `dev-loop.game-generation.ready`.
- Pre-link assertion: every link object must exist, be non-empty, and be valid COFF; missing/0-byte/288-byte-zero stubs fail as `object_verify_failed` with the exact path before the link.
- Paging/RAM admission: 2048 MB floor, pagefile/paging guard (swap percent/free), 1536 MB reserve and 768 MB per job; admission stays queued under pressure.
- Train CLI: `devscripts/agent-train.py` open/join/ready/resolve/status/seal. It records path hashes and files one integration request with the union paths; conflicts are explicit and resolved by dialogue.
- Hotspot inventory: `devscripts/compile-hotspots.py` ranks TUs and direct header includes from existing evidence.

Before numbers (computed with the new timer):
- 1179: seal 17:09:20.409Z → published 17:27:16.769Z = 1076.36 s; no 1179 activation event observed in the root run.
- 1191: seal 18:53:17.368Z → published 18:54:25.271Z = 67.903 s → activated 18:54:26.157Z = 68.789 s seal→activated; publish→activate 0.886 s.

Measured hotspot ranking: map-editor-commands 607.4 s (4x), map-config 504.3 s, server-gamemode 488.4 s (9x), luau-script-host 481.2 s (8x), engine-tick-camera 476.6 s, server-policy-module 475.8 s, map-editor 467.7 s (9x). Top headers: debug-log.h 268, structured-log.h 216, player.h 139, terminal.h 118, world.h 112.

Validation: Py compile pass; `test_build_coordinator` 8/8; agent-train open/join/conflict/ready/resolve/status pass; pre-link helper rejects empty/288-byte stubs and accepts valid COFF; changelog/spec-lint clean (0 errors).

Gaps:
- The dev-loop daemon still runs the old Python, so the new timer fields need a daemon restart and one real build for the **after** measurement.
- `train seal` files one request but the dev-loop does not yet consume a sealed train manifest; `train-build` snapshot/hash enforcement is the next P0 task.
- `map-editor-commands.cpp` split is not done; the inventory gives the exact order and targets.
- Postmortem does not yet include paging samples directly; admission uses them.

Next: restart the dev-loop (preserve the running EXE), run one build to record after seal→activated, add `train-build` manifest enforcement, then split map-editor-commands.

## Review (implementation-progress)

### 2026-12-10T22:27:32.489Z — build-p0-train

Reviewer: build-p0-train

P0 update: train-build control action + daemon restart

- Added `dev-loop --request train-build --train <id>`. It reads the sealed train JSON, verifies every sealed path SHA-256 against the current tree, rejects with `train.snapshot.mismatch` on any difference, and queues one build with the train id. CLI exposes `--train`; `train-build` is in the manual build actions.
- Restarted the checkout dev-loop to load the new Python. Old daemon pid 24952 → new daemon 11460; watchdog 22288; dashboard 22256. The restart stopped run `20261210_190953`; a replacement run `20261210_222528` (mode 60, rl_arena) was launched. The previous game pair was not preserved; this is recorded rather than hidden.
- The replacement launch used the already-published artifact, so no new game-DLL attempt summary exists and the after seal→activated measurement is still pending. The host reports 1169 MB free, below the 2048 MB admission floor, so a new train-build will intentionally queue until pressure clears.
- Train CLI open/join/ready/resolve/status and conflict detection were tested; seal files one request but has not been exercised with a live build yet.
- `map-editor-commands.cpp` split remains pending; `compile-hotspots.py` ranks it first at 607.4 s (4 samples), then map-config 504 s, server-gamemode 488 s, luau-script-host 481 s.

Next: wait for host pressure to clear, seal a real train and run `train-build` to get the after number; then split map-editor-commands using the inventory.

Validation: py compile pass; spec-lint 0 errors; changelog validated.

## Agent suggestion

### 2026-12-17T02:11:05.671Z — forensics-analysis

Forensic update (2026-12-16): 23/32 recent request-joined attempts carried other agents' changed paths (72 extra paths; 15 failed, 8 published); source_tree_changed_manifest 9 + changed_source_preflight 4 unrequested-file failures + 17/62 codegen drift all show shared-tree integration contamination. Existing agent-train.py and dev-loop.py:3181-3220 verify sealed path hashes only at queue time; actual game_build still snapshots full live tree, so post-seal/unsealed changes can enter or mismatch expected sealed bytes. Next implementation: enforce sealed manifest at build snapshot time using existing overlay/junction snapshot machinery (game_build.py:723-780,1849-1856) from base published generation + exactly sealed paths; emit train.snapshot.mismatch on drift; one sealed train => exactly one integration build; notify all participants (wake continuation); default per-agent verification to preview overlay while train builds. Add test_build_coordinator/test_game_build_snapshot tests for 2 agents + post-seal edit + omitted/mismatch cases. Link new isolation issue.

## User context

### 2026-12-19T19:19:35.851Z — codex-build-friction

<!-- user-context:ctx-6c93cafb56c9 -->
Context: `ctx-6c93cafb56c9`
Source reference: `codex-build-friction-20261219`

> how do we make it so agnets deepseek not stuck on buidling, how do we make it so  agents workign together friction stops

## Agent suggestion

### 2026-12-19T19:19:55.779Z — codex-build-friction

Observed in user-provided output: request c90db5b5a55a remained proposed; a second --auto request coalesced with auto=null and approved=false. In agent_coord.py build_request returns the existing ID before CLI auto evaluation; only the requester can auto-approve. The existing train CLI exists but join/ready use read-modify-replace without interprocess locking; seal records file hashes and files a request. queue_train_build verifies live paths then queues, which alone does not prove immutable snapshot isolation. Recommendation: one root dev-loop-owned dispatcher, atomic join/ready/seal, persist participant paths and issue IDs on coalescing, evaluate approval under policy, enqueue once, return machine-readable status and notifications. Never approve another requester by impersonation. Prove two concurrent participants, proposed duplicate recovery, edit during build, restart recovery, failure notification and no omitted hashes. User wants agents to focus on coding and tests while Python handles coordination.

## User context

### 2026-12-19T20:15:52.319Z — codex-ai-workflow-review

<!-- user-context:ctx-38a365d6d8dd -->
Context: `ctx-38a365d6d8dd`
Source reference: `codex-ai-workflow-review-20261219`

> C:\mimita-v9\docs\specs\ai-workflow\ai-workflow.md
> 
> how to maekthis better
> does this match what is intended or  match how the repo works right now

## Agent suggestion

### 2026-12-19T20:16:14.128Z — codex-ai-workflow-review

Review of ai-workflow.md: the user draft captures the target, including immutable builds and visible proof. Clarify readiness scope (only included participants, bounded batching), snapshot identity and later edits, semantic overlap resolution, bounded automatic repair, and human acceptance. Existing agent-build-queue R-BUILD-TRAIN-01 is draft; agent-train.py records hashes and queue_train_build checks live hashes, while game_build.py has per-attempt source snapshots. End-to-end dispatch, ownership and proof remain to be verified. Keep target contract separate from dated implementation gaps.

## Agent suggestion

### 2026-12-20T21:37:01.571Z — updater-stage1-impl

Stage 1 updater queue blockage 2026-12-20T21:18:33Z: approved request build-request-44fea30ba597 (updater game-side hooks; paths src/update/*, src/gui/menus/main-menu.cpp, src/engine/engine-tick*.cpp, src/gui/gui-main.cpp, src/input/input-commands.cpp, src/game/game-input-module.cpp, src/main.cpp) remains queued with wait_reason queued_behind:build-request-2dadb16806a3. Active build-request-2dadb16806a3 (agent opencode-editor-objects) has been game_building in attempt game-dll-20261220T211833318041Z-bf5bf7 since 21:18:33Z for generation 1437; observer checked through 21:36:32Z (~18 min). No failure yet; launcher rebuild request build-request-4d96d17566f5 also waiting. Evidence: dev-loop --status --json, agent-coord build list. Updater installed runtime proof cannot proceed until the whole-game DLL build slot clears or the active attempt fails/completes.

## Agent suggestion

### 2026-12-20T21:39:41.768Z — updater-stage1-impl

Queue still blocked 2026-12-20T21:39:21Z: build-request-44fea30ba597 remains queued behind build-request-2dadb16806a3 (attempt game-dll-20261220T211833318041Z-bf5bf7, generation 1437). Progress: 219/791 compile, phase=compile after 21 minutes; launcher rebuild request build-request-4d96d17566f5 also proposed. Real installed launcher/game proof cannot start until this slot clears. Local launcher+mock proof and exact-commit local publication tests passed independently.
