# issue-e3ffc99a9dd8: Open and edit Map Editor Script attachments from Object Explorer

## Human report (verbatim, immutable)

> I'm double clicking it and I want to edit it. I also think it's strange that a script has a physical like position in the world. I think that's cool. I think we could make that a toggle on and off. I'm stuck on the issue. I can't edit the script. I'm double clicking it and I can't open it in the in-game code editor. And if I wanted to copy the path and edit it in VS Code, I can't do that. A script if it's a child of an object runs same as if it's in ServerScriptService; allow putting script underneath any object, not just ServerScriptService.


## Agent suggestion

### 2026-12-24T01:56:23.679Z — codex-map-script-editor

Observed code path: Object Explorer project Script rows have double-click handling at src/mapeditor/map-editor.cpp:12350 and call openWorldProjectScript, but object attachment rows only select at the outliner path. openWorldProjectScript reads the working script manifest; the Luau host separately synthesizes attach_<id> documents from inline MapAttachment.value. Proposal: adopt a child attachment once into working/scripts/attach_<id>.luau, preserve its context/capabilities, open that same stable project document on double click, and expose a separate Copy Source control while keeping Copy Path as the canonical logical locator. This makes project storage the only editable source and avoids a second runtime VM because appendAttachmentScripts skips an attachment id already present in project docs. Source changes are present in a shared Mode 3 pending batch generation 77, which also includes another agent's Boolean/map-editor paths. A bounded signal command could not read the shared coordination board; a direct question was sent to boolean-map-editor, with no reply observed yet. No build or live runtime proof claimed. Next discriminating check is one pinned Map Editor run: open/save/reopen a child Script, externally edit the copied .luau path, then confirm the same script_id/hash and runtime context in events.jsonl.

## Assignment

### 2026-12-24T01:58:56.443Z — codex-map-script-editor

Owner: codex-map-script-editor

## Agent suggestion

### 2026-12-24T01:58:56.873Z — codex-map-script-editor

Implementation scope clarification: the object properties panel retains Copy Path for the canonical logical object locator and adds Copy Source for the absolute working .luau file. Child Script creation is already routed through createAuthoredChild under supported world parents; the new slice focuses on editor open/save/source identity. Whether a Script can switch between a spatial attachment and a non-spatial service entry stays open and is not claimed implemented here. The user-requested live build/runtime checks remain unverified because the shared dev-loop has a pending Mode 3 batch generation 77 containing overlapping Boolean/map-editor work.

## Agent suggestion

### 2026-12-24T02:02:55.068Z — codex-map-script-editor

Latest verification read: python devscripts/dev-loop.py --status --json reports status=source_changed, build_status=published_stale, batch_pending=true, batch_generation=80, target=game; no fresh successful build covers these source edits. git diff --check returns no whitespace errors and the changelog validator passes. No checkout runtime was visible, so source behavior remains unproven.

## Attempt

### 2026-12-24T03:47:13.698Z — codex-map-script-editor

Source: build (build-request-e2c6ae600ae7:requested)
Hypothesis: User explicitly requested the pending Map Editor Script attachment source changes be built; source generation 86 is pending and no build is active
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor-projects.cpp, src/mapeditor/map-editor-projects.h, src/luau/luau-script-host.cpp, src/luau/luau-script-host.h
Build: build-request-e2c6ae600ae7 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T04:29:28.675Z — devloop-build-investigator

Follow-up on approved build-request-e2c6ae600ae7 (batch generation 86): root dev-loop was healthy at 04:18:02Z and accepted `--request batch-build --json` (request_id 2026-12-24T04:18:02.165Z-0be36b56, accepted/queued; Mode 3 sealed generation 86 and queued 7 compiler inputs). Build attempt game-dll-20261224T041802484665Z-6554ae failed pre_worker at 04:18:04.294Z with "disk_low: 930 MB free, need 2048 MB after auto-prune"; no compile/link ran and no new generation was published (latest remains generation 1548). state.json status=game_build_failed, batch_pending=true, batch_generation=86; C: free ~293 MB at 04:26Z. Postmortem embedded in .dev/build-timings/game-dll-20261224T041802484665Z-6554ae.json. Next: free disk space (>=2048 MB after auto-prune), then retry `--request batch-build` once; do not invoke compiler directly. Control-path recurrence is recorded on issue-80dfb9ab9c5c.

## Attempt

### 2026-12-24T04:29:39.572Z — devloop-build-investigator

Source: build (game-dll-20261224T041802484665Z-6554ae)
Hypothesis: Approved build-request-e2c6ae600ae7 sealed batch generation 86 and would publish game DLL
Result: fail
Build: game-dll-20261224T041802484665Z-6554ae generation=0
Run: 
First error: disk_low: 930 MB free, need 2048 MB after auto-prune
Evidence: .dev/build-timings/game-dll-20261224T041802484665Z-6554ae.json
Next: Free disk space to >=2048 MB after auto-prune, then request --request batch-build again; batch generation 86 remains pending

## Attempt

### 2026-12-24T04:34:01.538Z — skybox-project-settings

Source: build (build-request-e2c6ae600ae7:superseded)
Hypothesis: build build-request-e2c6ae600ae7 reached superseded
Result: blocked
Build: build-request-e2c6ae600ae7 generation=0
Run: 
Next: read the build postmortem and fix the first cause
