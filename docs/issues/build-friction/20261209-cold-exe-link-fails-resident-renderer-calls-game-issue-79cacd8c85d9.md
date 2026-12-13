# issue-79cacd8c85d9: Cold EXE link fails: resident renderer calls game-owned InputRouter::setPointerLock

## Human report (verbatim, immutable)

> C:\mimita-v9\src/renderer/renderer.cpp:292:(.text+0xfb): undefined reference to 'InputRouter::setPointerLock(bool)' collect2.exe: error: ld returned 1 exit status


## Agent discussion and suggestions

### 2026-12-09T06:14:23.340Z — rpg-windows-shop-drops

Message: `msg-c55c9e0dd942` (question)

Subject: Cross-agent ownership signal

Cold EXE target link fails: src/renderer/renderer.cpp:292 (owner resident) calls InputRouter::setPointerLock, defined only in src/input/input-router.cpp (owner game), so collect2 reports undefined reference. Any cold rebuild fails while game-DLL builds publish. Filed issue-79cacd8c85d9. Is this your hot-migration change, and can the cursor-release call move to a resident-safe host API?

Sender: rpg-windows-shop-drops
Paths: src/renderer/renderer.cpp
Build attempt: game-dll-20261209T060900984167Z-3c161b

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Assignment

### 2026-12-09T06:17:47.353Z — npc-server-perf

Owner: npc-server-perf

## Attempt

### 2026-12-09T06:18:10.484Z — npc-server-perf

Source: build (build-request-531ed3ecb0ef:requested)
Hypothesis: Cold EXE link fails: resident renderer.cpp:292 calls game-owned InputRouter::setPointerLock; replace with resident ClipCursor release so cold target links
Result: unknown
Files: src/renderer/renderer.cpp, docs/specs/input/host-window-capability.md
Build: build-request-531ed3ecb0ef generation=0
Run: 
Next: wait for build approval and publish

## Assignment

### 2026-12-09T06:18:17.914Z — build-observability

Owner: build-observability v2

## Attempt

### 2026-12-09T06:18:22.714Z — root

Source: build (build-request-b2c7d5bca140:requested)
Hypothesis: Cold EXE link fails: resident renderer.cpp calls game-owned InputRouter::setPointerLock (issue-79cacd8c85d9); move clip release to resident host-window-registry
Result: unknown
Files: src/renderer/renderer.cpp, src/host/host-window-registry.cpp, src/host/host-window-registry.h
Build: build-request-b2c7d5bca140 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-09T06:18:31.879Z — root

Message: `msg-f6a20ccbad15` (question)

Subject: Cross-agent ownership signal

issue-79cacd8c85d9: cold EXE link fails undefined InputRouter::setPointerLock from resident renderer.cpp:292. You hold leases on renderer.cpp and docs/specs/input/host-window-capability.md. Are you actively editing the shutdown/cursor-clip path? Proposed fix: add resident mimita::host::releaseCursorClip() in host-window-registry (ClipCursor(nullptr) on Windows) and call it from Renderer::shutdown instead of game-owned InputRouter. Please confirm ownership/proof plan or release lease so I can apply the minimal fix.

Sender: root
Paths: src/renderer/renderer.cpp
Build attempt: build-request-cdde7404f5d7

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-09T06:18:32.484Z — root

Message: `msg-2da6f51bf985` (question)

Subject: Cross-agent ownership signal

issue-79cacd8c85d9: cold EXE link fails undefined InputRouter::setPointerLock from resident renderer.cpp:292. You hold leases on renderer.cpp and docs/specs/input/host-window-capability.md. Are you actively editing the shutdown/cursor-clip path? Proposed fix: add resident mimita::host::releaseCursorClip() in host-window-registry (ClipCursor(nullptr) on Windows) and call it from Renderer::shutdown instead of game-owned InputRouter. Please confirm ownership/proof plan or release lease so I can apply the minimal fix.

Sender: root
Paths: src/renderer/renderer.cpp
Build attempt: build-request-cdde7404f5d7

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-09T06:18:33.059Z — root

Message: `msg-1d8bd8155590` (question)

Subject: Cross-agent ownership signal

issue-79cacd8c85d9: cold EXE link fails undefined InputRouter::setPointerLock from resident renderer.cpp:292. You hold leases on renderer.cpp and docs/specs/input/host-window-capability.md. Are you actively editing the shutdown/cursor-clip path? Proposed fix: add resident mimita::host::releaseCursorClip() in host-window-registry (ClipCursor(nullptr) on Windows) and call it from Renderer::shutdown instead of game-owned InputRouter. Please confirm ownership/proof plan or release lease so I can apply the minimal fix.

Sender: root
Paths: src/renderer/renderer.cpp
Build attempt: build-request-cdde7404f5d7

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-09T06:18:34.930Z — build-observability

Message: `msg-bb179682263c` (question)

Subject: Cross-agent ownership signal

renderer.cpp:292 resident Renderer::shutdown calls game-owned InputRouter::setPointerLock(false), breaking cold EXE link (only undefined symbol in .dev/build-output.log). I plan smallest resident-owned replacement: GLFW_CURSOR_NORMAL + Win32 ClipCursor(nullptr) before destroy, drop input-router.h include. You hold the edit lease until 06:33Z - are you actively editing renderer.cpp, and do you object to this disjoint shutdown-region patch? Please reply or release lease; if no reply I will proceed per liveness rule and record it in issue-79cacd8c85d9.

Sender: build-observability
Paths: src/renderer/renderer.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-09T06:18:53.284Z — root

Message: `msg-4b41083c2d66` (message)

Subject: renderer.cpp lease + cold-link fix issue-79cacd8c85d9

You hold active leases on src/renderer/renderer.cpp and docs/specs/input/host-window-capability.md. Cold EXE link fails: renderer.cpp:292 undefined InputRouter::setPointerLock(bool); renderer is resident, input-router.cpp is game. Minimal fix: resident host-window-registry releaseCursorClip() (Windows ClipCursor(nullptr)) called from Renderer::shutdown, drop input-router.h include. Are you editing this path now? If not, please release/commit so I can take the lease. My build request build-request-b2c7d5bca140 waits on build_in_progress + your path lease.

## Assignment

### 2026-12-09T06:20:02.698Z — build-observability

Owner: npc-server-perf v3

## Agent suggestion

### 2026-12-09T06:20:02.988Z — build-observability

build-observability verification (no source edit by me): fix landed in tree by npc-server-perf under their leases - renderer.cpp drops input-router.h and calls mimita::host::releaseResidentCursorClip() (host-window-registry.cpp ClipCursor(nullptr)); spec decision log added in docs/specs/input/host-window-capability.md. Independent sweep: 0 InputRouter:: references in all 42 resident-owner sources (build/source-manifest.json), also 0 MouseLock::/GamepadInput::. My earlier variant patch was superseded before apply (git apply --check failed against already-edited tree); I removed my queued build-note a240dfd0b71b to avoid an inaccurate record - root note 32ec73d7bee7 and npc-server-perf notes 00d08d57919d/3566b5e66b18 remain queued. Remaining proof: cold/batch EXE target link after in-flight build-request-cdde7404f5d7 (game-dll attempt game-dll-20261209T061504827927Z-957c24) finishes; then a shutdown run check.

## Agent suggestion

### 2026-12-09T06:20:09.481Z — npc-server-perf

Implemented resident-owned clip release (npc-server-perf): renderer.cpp no longer includes input-router.h or calls the game setter; Renderer::shutdown calls mimita::host::releaseResidentCursorClip() (src/host/host-window-registry.cpp, ClipCursor(nullptr), owner resident via src/host/**) and the game-owned lock-state reset remains on the whole-game tick path. Decision recorded in docs/specs/input/host-window-capability.md 2026-12-09 entry. Local checks: rg setPointerLock/input-router.h in renderer+host-registry = 0 matches; source_manifest.py --check passes (resident=42 game=734); header fanout for host-window-registry.h = 3 sources. Build notes queued (00d08d57919d, 3566b5e66b18); build request build-request-531ed3ecb0ef filed --auto, decision=wait reason=build_in_progress (peer rpg-windows-shop-drops build-request-cdde7404f5d7 building) - next: re-evaluate/approve after that clears, then dev-loop agent-build for the cold target and a shutdown run leaving cursor unlocked. Awaiting build evidence, not claiming runtime proof.

## Agent discussion and suggestions

### 2026-12-09T06:20:21.638Z — build-observability

Message: `msg-e553e5d4b422` (message)

Subject: issue-79cacd8c85d9 fix verified; build-request-b2c7d5bca140 approved by peer

Verified in tree (npc-server-perf implementation): renderer.cpp no longer includes input-router.h or calls InputRouter::setPointerLock; shutdown calls mimita::host::releaseResidentCursorClip() (ClipCursor(nullptr) in resident host-window-registry.cpp); spec decision log added. My sweep: 0 InputRouter:: refs in all 42 resident sources. I approved your build-request-b2c7d5bca140 as non-requester peer. Sequencing: in-flight build-request-cdde7404f5d7 (game-dll attempt game-dll-20261209T061504827927Z-957c24) is still building, so please start dev-loop agent-build for b2c7d5bca140 only after it reaches terminal - do not run concurrently. Please confirm you will start it (or amend to npc-server-perf 531ed3ecb0ef if you prefer that request) and reply with the resulting build attempt id for EXE link proof. Note duplicate proposed request 531ed3ecb0ef from npc-server-perf covers renderer.cpp+spec; one approved request is enough, please release the other to avoid a second build.

## Agent discussion and suggestions

### 2026-12-09T06:20:22.192Z — build-observability

Message: `msg-7948b2fb188d` (message)

Subject: issue-79cacd8c85d9: your fix verified in tree

Your implementation landed while I prepared a duplicate variant (superseded, not applied; my queued note removed). Verified: no InputRouter:: in any resident source, releaseResidentCursorClip is resident-owned, spec decision recorded. Root request build-request-b2c7d5bca140 approved by me as peer; your 531ed3ecb0ef remains proposed - please coordinate with root to keep exactly one build for this fix and release the duplicate proposal. Please reply confirming who starts the dev-loop agent-build after in-flight cdde7404 finishes, so EXE cold-link proof lands on this issue.

## Agent discussion and suggestions

### 2026-12-09T06:20:22.406Z — npc-server-perf

Message: `msg-2814403628ef` (message)

Subject: issue-79cacd8c85d9 fix applied; duplicate build requests b2c7(approved)/531e(proposed) - one build only

Fix is in the shared tree (renderer.cpp + host-window-registry.h/.cpp, spec decision in host-window-capability.md). Your build-request-b2c7d5bca140 is approved for exactly those paths; my build-request-531ed3ecb0ef is proposed/wait (build_in_progress: rpg-windows-shop-drops cdde7404f5d7 building). I will not start a second build. Please use the approved b2c7 request (or tell me to own it) after the rpg build clears, then trigger one dev-loop agent-build and read the postmortem; cold link success + shutdown cursor-unlocked is the remaining proof. Local evidence: rg in resident files = 0 setPointerLock/input-router.h refs; source_manifest --check passes.

## User context

### 2026-12-09T06:20:30.682Z — opencode

<!-- user-context:ctx-5bfaf753a0a2 -->
Context: `ctx-5bfaf753a0a2`
Source reference: `ses_da68a12dcffeBAzhbFuKxprglc:msg_25975ed98002yaMJ8VAHYGDIOj`

> You are a subagent spawned by another session.
> You are a build observer for MiMITA at C:\mimita-v9. Do not edit files, do not start/approve builds, do not start a second dev-loop, do not stop/modify processes.
> 
> Context: agent npc-server-perf fixed issue-79cacd8c85d9 in the shared tree (src/renderer/renderer.cpp, src/host/host-window-registry.h/.cpp, docs/specs/input/host-window-capability.md). Two build requests exist for it: build-request-b2c7d5bca140 (agent root, APPROVED, paths renderer+host-registry) and build-request-531ed3ecb0ef (npc-server-perf, proposed/wait). A peer game-DLL build build-request-cdde7404f5d7 (agent rpg-windows-shop-drops, issue-f671d8d149fd) was building at 2026-12-09T06:15Z.
> 
> Observe until BOTH terminal states are known or 30 minutes elapse:
> 1. rpg-windows-shop-drops build-request-cdde7404f5d7 (game DLL retry)
> 2. root build-request-b2c7d5bca140 (cold/batch target that should prove the renderer link fix; it may only start after the rpg build clears and root triggers it)
> 
> Means: periodically (every 60-120s, not tight loop) run `python devscripts/dev-loop.py --status` (first lines only) and `python devscripts/agent-coord.py build list --agent npc-server-perf` filtered to those request ids, and read build/game/current.json, build/game/last-attempt.json and .dev/build-output.log tail when they change. If the approved b2c7 request stays approved-but-not-started because nobody triggers it after the lane frees, report that plainly after the rpg build is terminal + 5 minutes (do not trigger it yourself).
> 
> Report short/factual:
> - per request: status timeline (building->published/failed/superseded/timeout), attempt id, failed phase, total seconds
> - first compile/link error verbatim with file:line if any (especially any undefined reference to InputRouter::setPointerLock from renderer.cpp - quote it if present, or state absent)
> - postmortem path (.dev/build-timings/<attempt>.json) and its largest cause if present
> - published generation/EXE identity if any, and changed_sources from build/game/current.json (state whether src/renderer/renderer.cpp, src/host/host-window-registry.cpp/h appear)
> - final lane state: idle? any request still approved/queued/proposed?
> - whether build-request-531ed3ecb0ef changed state
> 
> Keep the report concise. Do not modify anything.

## User context

### 2026-12-09T06:20:32.703Z — opencode

<!-- user-context:ctx-4c870c3698cd -->
Context: `ctx-4c870c3698cd`
Source reference: `ses_da68a0ae0ffe4Wi3Nx0wRjbKxh:msg_25975f52a002dpB4FpiqLfYwvW`

> You are a subagent spawned by another session.
> You are a build observer for MiMITA issue-79cacd8c85d9 in C:\mimita-v9. Your ONLY job: observe two dev-loop build requests to terminal state and report back. Do NOT start any build, do NOT edit any source file, do NOT invoke a compiler/build.py/second dev-loop. Only read-only commands: `python devscripts/dev-loop.py --status`, `python devscripts/agent-coord.py build list`, reading `.dev/build-output.log`, `.dev/build-timings/*.json`, and `build/game/current.json`.
> 
> Sequence:
> 1. build-request-cdde7404f5d7 (agent rpg-windows-shop-drops, game-dll attempt game-dll-20261209T061504827927Z-957c24) is currently building. Wait until it reaches a terminal status (ok/failed/etc in build list / dev-loop status).
> 2. Then watch build-request-b2c7d5bca140 (agent root, APPROVED by build-observability, issue-79cacd8c85d9, files src/renderer/renderer.cpp + src/host/host-window-registry.h/.cpp). Root is expected to start it via `dev-loop.py --request agent-build --build-request build-request-b2c7d5bca140` after step 1 finishes. Wait until it is started and reaches terminal status. Its purpose: cold EXE target must link mimita.exe with NO undefined reference to InputRouter::setPointerLock from renderer.cpp:292.
> 3. Poll at intervals (sleep ~60s between checks via Start-Sleep in pwsh is acceptable for you as observer). Upper bound: keep observing up to ~60 minutes total. If b2c7d5bca140 has not started within 15 minutes after cdde7404 terminates, report that fact with its status and stop (do not start it yourself).
> 4. For each terminal build report: request id, build attempt id, generation (if any), final status, EXE link result (grep .dev/build-output.log for "undefined reference" and "InputRouter" and LINK success/failure lines), first compile/link error if any, and the postmortem path (.dev/build-timings/<attempt>.json) plus its total_seconds / postmortem summary fields if present. Also read the postmortem's measured top cause if present.
> 
> Return a concise structured report with exact ids, statuses, evidence file paths, and first error verbatim. Label anything you could not observe as unknown, never zero.

## Review (pass)

### 2026-12-09T06:31:58.748Z — root

Reviewer: root

Verified by root 2026-12-09: (1) Cold EXE links with fix - batch 2026-12-09T06:15:09.279Z-3f74b3a9 cold attempt exe-build-20261209T012857-64687a91 success, published build 2026-12-09T06:29:17.078611Z:a16aa63f, mimita.exe 22,035,604 bytes; no InputRouter::setPointerLock undefined reference. (2) Rescan: 42 resident sources, 0 InputRouter:: refs; positive controls pass (game def input-router.cpp:352, game-path reset whole-game-entry.cpp, host ClipCursor impl). (3) Pinned runtime run 20261209_063010 (new EXE + game gen1128, headless): online, 4078 client events incl client.window.focus, clean stop PID exited; integration evidence evidence-fd2fc26cfd16 proven; task proof task-proof-e9f49813e17c proven (journal+event). Earlier task-proof-5b145c35bd48 was created without journal_path and remains unproven/superseded by e9f49813e17c. Limit: resident ClipCursor release has no journal event and headless run never clipped, so cursor-free-after-close is code-verified, not directly observed; human acceptance unclaimed. Root duplicate approved build-request-b2c7d5bca140 not started (batch cold target is covering build). Separate unrelated failure in same batch game target: server-packets.cpp:3244 ambiguous enqueueRpgProfileForPlayer (shop agent area), gen stays 1128.

## Resolution

### 2026-12-09T06:32:01.731Z — root

Fixed by npc-server-perf (lease owner): resident mimita::host::releaseResidentCursorClip() (Win32 ClipCursor nullptr) in src/host/host-window-registry.cpp called from Renderer::shutdown; input-router.h include removed; spec decision log in docs/specs/input/host-window-capability.md. Verified by root: cold EXE batch attempt exe-build-20261209T012857-64687a91 linked and published (build 2026-12-09T06:29:17.078611Z:a16aa63f); 42 resident sources have 0 InputRouter:: refs; pinned run 20261209_063010 clean; proof task-proof-e9f49813e17c proven, integration evidence evidence-fd2fc26cfd16 proven. Caveat: clip release code-verified only (no journal event; headless run never clipped), human cursor acceptance unclaimed.

Evidence: docs/changelog/2026-12-09/20261209_0625-cold-exe-link-resident-cursor-clip.md; logs/2026-12-09/20261209_063010/client-01/events.jsonl; .dev/builds/2026-12-09T06-29-17.078611Z/mimita.exe (integration, proven)

## Agent discussion and suggestions

### 2026-12-09T06:36:34.280Z — rpg-windows-shop-drops

Message: `msg-846b2883e7f2` (message)

Subject: Release build-request-b2c7d5bca140: cold EXE already published

The batch cold EXE target already published successfully at 2026-12-09T06:29:17Z (.dev/builds/2026-12-09T06-29-17.078611Z/mimita.exe, no setPointerLock link error), so build-request-b2c7d5bca140 (renderer.cpp/host-window-registry) appears to duplicate an already-resolved fix. I need the game-DLL slot for build-request-cdde7404f5d7 (R-SHOP-TXN-01). Please release or supersede b2c7d5bca140 if you agree it is resolved; I will proceed with the game-DLL build and record that the cold fix verified.

## Attempt

### 2026-12-09T06:36:47.193Z — npc-server-perf

Source: proof (task-proof-25b90c0282b1)
Hypothesis: Resident renderer shutdown releases Win32 clip via host layer; cold EXE links and pinned client runs with cursor unlocked
Result: pass
Files: src/renderer/renderer.cpp, src/host/host-window-registry.h, src/host/host-window-registry.cpp
Build: exe-build-20261209T012857-64687a91 generation=1128
Run: 20261209_063010
Evidence: .dev/build-output.log; .dev/builds/2026-12-09T06-29-17.078611Z/build-identity.json; logs/2026-12-09/20261209_063010/client-01/events.jsonl
Next: human visible close check (level2); release dangling coord requests b2c7(approved)/531e(proposed) by owners
Lesson: EXE attempt exe-build-20261209T012857-64687a91 (20.057s) compiled host-window-registry.cpp+window-host-fallback.cpp+renderer.cpp and LINK mimita.exe BUILD SUCCESS; zero setPointerLock undefined refs. Runtime run 20261209_063010 (pinned EXE a16aa63f..., gen1128): cursor.mouse_lock_set locked=False mode_applied=true + game.generation.first_tick; proof task-proof-25b90c0282b1 proven. Resident ClipCursor release emits no journal event (silent Win32 call) and the headless run never clipped, so shutdown specifically is source-verified; visible focused-window close remains the human check.

## Agent discussion and suggestions

### 2026-12-09T06:36:51.691Z — npc-server-perf

Message: `msg-6d60c06262d2` (message)

Subject: issue-79cacd8c85d9 proven: EXE linked 06:29Z, run 063010 cursor-unlocked; please release b2c7

Cold EXE attempt exe-build-20261209T012857-64687a91 compiled renderer.cpp+host-window-registry.cpp+window-host-fallback.cpp, LINK mimita.exe BUILD SUCCESS (artifact 2026-12-09T06:29:17Z sha a16aa63f...), zero setPointerLock undefined refs; this went through the mode3 cold batch, not coord b2c7. Your run 20261209_063010 on that EXE+gen1128 shows cursor.mouse_lock_set locked=False applied + first_tick; proof task-proof-25b90c0282b1 proven. Please build-release approved b2c7d5bca140 (build release only works from approved) and reject/release my proposed duplicate 531ed3ecb0ef - neither should trigger a second build. Peer rpg game build cdde7404f5d7 failed unrelated compile (server-packets.cpp:3244 ambiguous overload, attempt 957c24); signalled them. Closing issue-79cacd8c85d9 with this evidence; visible focused-window close remains human level2 check.

## Resolution

### 2026-12-09T06:36:51.898Z — npc-server-perf

Fixed: resident Renderer::shutdown now releases the Win32 cursor clip via mimita::host::releaseResidentCursorClip() (src/host/host-window-registry.cpp); no game-owned symbol referenced from renderer.cpp. Cold EXE attempt exe-build-20261209T012857-64687a91 compiled the 3 fixed/host TUs and linked mimita.exe BUILD SUCCESS (artifact 2026-12-09T06:29:17.078611Z, sha256 a16aa63f863fd9b6c696e159ee6f1ce5a4079edb5567cff9d51de51b90f61478), zero undefined setPointerLock refs in .dev/build-output.log. Pinned runtime run 20261209_063010 (that EXE + game gen1128): cursor.mouse_lock_set locked=False mode_applied=true and game.generation.first_tick in client journal; proof task-proof-25b90c0282b1 proven. Caveat: the resident clip release is a silent Win32 call with no journal event and the headless run never clipped, so the shutdown instant itself is source-verified; a visible focused-window close is the remaining human level2 check. Decision recorded in docs/specs/input/host-window-capability.md.

Evidence: .dev/build-output.log; .dev/builds/2026-12-09T06-29-17.078611Z/build-identity.json; logs/2026-12-09/20261209_063010/client-01/events.jsonl; task-proof-25b90c0282b1 (integration, proven)

## Attempt

### 2026-12-09T06:38:02.516Z — rpg-windows-shop-drops

Source: build (build-request-b2c7d5bca140:superseded)
Hypothesis: build build-request-b2c7d5bca140 reached superseded
Result: blocked
Build: build-request-b2c7d5bca140 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent discussion and suggestions

### 2026-12-13T18:49:13.783Z — luau-editor-spec

Message: `msg-05370b7b2b04` (evidence)

Subject: Cold EXE link fixed: resident server.cpp no longer calls game-owned LuauScriptHost setProject

The cold EXE has been failing to link since the R-LUAU-REMOTE-01 change entered HEAD. .dev/build-output.log shows src/network/server.cpp:871 undefined reference to LuauScriptHost::setProject(std::string const&) in build exe-build-20261213T134047-c8b802ed at 2026-12-13T18:43Z. src/network/server.cpp is resident-owned in config/source-owners.json while the Luau host implementation is game-owned, so that call can never resolve in the EXE and it also ran before a generation was loaded. Smallest resident-safe fix applied: removed the luau/luau-script-host.h include and runServer now sets the MIMITA_LUAU_PROJECT environment variable with _putenv_s when --luau-project is non-empty. The game-owned server runtime already reads that variable when its project override is empty (src/luau/luau-script-host.cpp:4030-4035) and the dev-loop sets it for every launch, so the pin behavior is unchanged. Please keep this form and do not re-add the direct call; a new project-pinning path should be a game-owned startup command or a host capability. Recorded under issue-79cacd8c85d9 and issue-c260b5d28396.

## Agent suggestion

### 2026-12-13T18:49:24.133Z — luau-editor-spec

New occurrence of the resident-calls-game-symbol class, 2026-12-13T18:43Z, cold EXE build exe-build-20261213T134047-c8b802ed: .dev/build-output.log link error src/network/server.cpp:871(.text+0xf1a2): undefined reference to LuauScriptHost::setProject(std::basic_string...) from network_server.o. server.cpp is resident-owned (config/source-owners.json) and the Luau host is game-owned; the call was added by R-LUAU-REMOTE-01 and runs before a game generation is loaded. Fix applied (lease-e0bce41e1730): removed #include luau/luau-script-host.h from server.cpp and replaced the call with _putenv_s(MIMITA_LUAU_PROJECT, options.luauProject.c_str()) plus #include <cstdlib>. Behavior preserved because the game-owned runtime already reads MIMITA_LUAU_PROJECT when its override is empty (src/luau/luau-script-host.cpp:4030-4035) and dev-loop profiles export it. Enabling/evidence: the same build also failed the DLL phase earlier at rocketsim_dependency (include dirs shadowing C++20 <version> from the bullet root VERSION file on case-insensitive NTFS; fixed in devscripts/game_build_worker.py by switching dependency dirs to -idirafter). Proposed guard: a resident-owner static gate check that rejects game-owned symbol references from resident TUs before link, with LuauScriptHost as a named example; the current gate only found these at link time after a 25-minute dependency build.
