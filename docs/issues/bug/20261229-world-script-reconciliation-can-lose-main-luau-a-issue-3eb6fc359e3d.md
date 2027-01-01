# issue-3eb6fc359e3d: World script reconciliation can lose main.luau after a replace failure

## Human report (verbatim, immutable)

> Observed code_editor.external_change.rejected with message cannot replace file: Permission denied; working/scripts/main.luau was subsequently absent and scripts.json contained only settings_menu.


## Assignment

### 2027-01-01T07:20:37.277Z — creator-authoring

Owner: creator-authoring

## Agent suggestion

### 2027-01-01T07:21:02.583Z — creator-authoring

Exact cause confirmed on gen 1791 run 20270101_071108 during live tdm-client save: server-gui external poller adopted the writeAtomic temp scripts/.write-*-tdm-client.luau (it has .luau extension, 40 code_editor.external_file.detected events t=78.84-81.48), and client-01 save failed at phase=validate reason cannot replace file: Resource device after old working/scripts/tdm-client.luau was already removed (orphan temp and absent target observed, scripts.json unchanged baseline). writeAtomic deletes target before rename and ignores remove errors, violating atomic replacement. Use existing MimitaPaths::writeTextAtomic (path.tmp.pid non-luau staging + MoveFileExW replace retry preserving old target). Will prove with forced lock rejection retaining hash, release+successful save, and final TDM acceptance.

## Attempt

### 2027-01-01T07:22:36.378Z — creator-authoring

Source: build (build-request-660fdd872d67:requested)
Hypothesis: Fix issue-3eb6fc359e3d world-project atomic replacement data-loss race via shared MimitaPaths::writeTextAtomic for final integrated TDM live-edit acceptance
Result: unknown
Files: src/worldproject/world-project-store.cpp
Build: build-request-660fdd872d67 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2027-01-01T07:22:49.382Z — opencode

<!-- user-context:ctx-57fa51bd778f -->
Context: `ctx-57fa51bd778f`
Source reference: `ses_d2fdec4f7ffeSSz90dNqFz247L:msg_2d0213c02001PBJZGLR6nP4Ylh`

```text
You are a subagent spawned by another session.
You are the build observer for repository C:\mimita-v9 (Windows PowerShell). Do NOT edit files, do NOT start a build, do NOT run compilers/build.py, do NOT stop processes. Only observe and report.

A root dev-loop whole-game DLL build was queued for approved request `build-request-660fdd872d67` (requester creator-authoring; build note e154724283af; issue-3eb6fc359e3d, plus shared-tree changes from other agents). Wait until `build-request-660fdd872d67` reaches a terminal state (published/passed or failed/rejected/superseded/expired), or until its new generation is published. Poll every ~20-30 seconds read-only using `python devscripts/dev-loop.py --status`, `build/game/current.json`, `.dev/build-timings/game-dll-*.json`, and read-only agent-coord build list/show. Keep bounded (max ~55 minutes). Do not use build or stop commands.

When terminal, report concisely:
1. build request ID and build/attempt ID,
2. published generation, DLL path, SHA-256 if published,
3. status and first compile/link error if failed,
4. postmortem summary path and total_seconds / main cause/suggestion,
5. whether game-generation.ready.postmortem updated.
Do not claim runtime proof.
```

## Agent suggestion

### 2027-01-01T07:27:57.556Z — creator-authoring

Patch applied: src/worldproject/world-project-store.cpp writeAtomic now delegates to MimitaPaths::writeTextAtomic (stages path.tmp.<pid> non-luau, MoveFileExW REPLACE_EXISTING|WRITE_THROUGH with bounded retry, preserves destination on failure, removes only temp); removed duplicate timestampForName. Spec docs/specs/world-projects/world-projects.md updated with atomic replace/staging rule and 2027-01-01 decision log. Build note e154724283af, approved request build-request-660fdd872d67 building.

## Agent suggestion

### 2027-01-01T07:28:16.737Z — creator-authoring

Build evidence: approved request build-request-660fdd872d67, attempt game-dll-20270101T072243256054Z-9ae226 published generation 1792 (build/game/generation-1792/game-g1792.dll SHA-256 897ece2e130652be75c24383ab3ee2f0ba0319343e315eedde33c44238bd04b4), 2 TUs compiled, exit 0. Postmortem .dev/build-timings/game-dll-20270101T072243256054Z-9ae226.json: total 64.133 s, compile 31.649 s, link 11.621 s, publish 2.441 s; main observation resource pressure mean host CPU 85.35% peak 98.4%, min available memory 2374 MB; worker capacity reduced 7->2; suggestion move concurrent builds/tests off critical path or schedule off-peak. Runtime proof in progress.

## Agent suggestion

### 2027-01-01T08:19:02.895Z — creator-authoring

Fixed and runtime-proven on pinned generation 1793, run 20270101_081122. Root cause confirmed: WorldProjectStore::writeAtomic staged '.write-<ts>-<file>.luau' inside watched working/scripts, deleted the destination first and ignored remove errors, then renamed; server reconciliation adopted the temp file and a concurrent save failed after losing tdm-client.luau. Fix: src/worldproject/world-project-store.cpp writeAtomic delegates to the existing MimitaPaths::writeTextAtomic owner (stages path.tmp.<pid> non-.luau extension, atomic MoveFileExW REPLACE_EXISTING|WRITE_THROUGH with bounded retry, preserves destination on failure, removes only temp); duplicate timestampForName removed. Spec: docs/specs/world-projects/world-projects.md updated rule + 2027-01-01 decision log. Build: gen 1792 request build-request-660fdd872d67 (attempt game-dll-20270101T072243256054Z-9ae226), carried into gen 1793. Runtime proof run 20270101_081122: forced lock on working/scripts/tdm-client.luau then 25,197-byte script-save (request parallel-969716ff45f8451b) rejected at code_editor.script.save_rejected phase=validate source_hash=ce17f9b9... at 08:12:31.297Z; readable file hash before/after b0670ca6... unchanged, scripts.json bytes unchanged, temp leftovers=[]; after release the operator valid save succeeded, reloaded both clients (e3415588...), invalid compile retention/restore and baseline restore followed; zero code_editor.external_file.detected events for temp/hidden files. Diagnostic follow-up: rejection reason says 'atomic replace failed (win32=0)' because MimitaPaths::writeTextAtomic reads GetLastError after temp cleanup; behavior correct. Proof record evidence-496e7d21bcf8 (proven). Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md.

## Resolution

### 2027-01-01T08:19:02.940Z — creator-authoring

Fixed: WorldProjectStore writeAtomic reuses MimitaPaths::writeTextAtomic with non-luau staging, preserving destination on failure; gen 1792 build, runtime proven gen 1793 run 20270101_081122 forced-lock rejection preserved hash/manifest then save succeeded. Evidence docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md; proof evidence-496e7d21bcf8.

Evidence: docs/evidence/luau-tdm/20270101-081122-final-integrated-tdm-acceptance.md (integration, proven)
