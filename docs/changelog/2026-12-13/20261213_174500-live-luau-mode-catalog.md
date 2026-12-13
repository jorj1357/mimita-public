# Live Lua mode catalog and file change audit

# Task

- Task ID: work-717f94a56193
- Session ID: session-b1ee1be7d9de
- Owner: live-luau-mode-discovery
- Focus: Specify live Luau mode discovery, menu refresh, and durable file change history
- Summary: Appended the requested add/edit/remove Luau mode behavior and acceptance to existing architecture issue `issue-495b31431059`, then recorded the target contract in the live-edit architecture decision log.
- Status: SPECIFIED; implementation and runtime proof pending
- Date, time, timezone: 2026-12-13T17:45:00Z (UTC)
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Requested behavior

Support creating a new game mode entirely in Luau, adding it while MiMITA is running, seeing it appear in the live mode menu, and preserving an audit trail whenever Luau files are added, edited, or removed. The trail should include path, changed lines, and ISO-8601 time.

# Decision record (no source/config change)

## Change: Specify a live Luau mode catalog and auditable file reconciliation

- Problem and observed evidence: Existing `LuauScriptHost::checkExternalFiles` in `src/luau/luau-script-host.cpp` matches external `.luau` files only to existing project documents; it validates/reloads edits but does not register new files or detect deletions. Existing external-change events include relative path and hashes, not line ranges or a dedicated persistent file-operation history. `GamemodeRegistry::loadDirectory` and `pollReload` in `src/gamemode/gamemode.cpp` load JSON modes and monitor known slots but do not rescan directory additions/removals. The running menu has no verified live Luau mode-registration bridge. Existing Lua-first architecture issue: `issue-495b31431059`.
- Options considered:
  1. Treat current script edit reload as complete - rejected because add/remove and mode menu registration are absent.
  2. Add another independent change-history database - rejected because existing project revision storage and runtime event journal should be evaluated/reused first.
  3. Extend the existing Lua-first live-edit architecture contract with mode discovery, safe activation, menu refresh, and persistent operation events - chosen.
- Why this option: It reuses the established project/revision architecture, keeps Lua-only changes out of the native build, and makes file lifecycle observable and recoverable.
- Falsifiable check: In a pinned live run, add/edit/remove a Luau mode and observe correct catalog/menu changes without native compilation; verify ordered events with operation/path/hash/UTC/line ranges, durable history after restart, and last-good preservation after invalid edits.
- Rollback: Revert only the decision-log section added for this request and remove its issue discussion entry; no gameplay or configuration behavior changed.

# Specification alignment

- Specification: `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md`.
- Requirements recorded: live discovery for add/edit/remove; validation and safe-tick activation; menu/catalog update; last-good handling; persisted operation type, normalized path, hashes, ID, observed and persisted UTC timestamps, and line ranges; reuse of project revision/history and event journal.
- Runtime evidence: none. This turn records a desired contract and does not claim implementation, build, or playability.

# Exact implementation changes

## File: `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md`

- Added a 2026-12-13 decision log entry for live Luau mode file discovery and audit history.
- Distinguished detection time from filesystem mtime so the system does not claim to know the exact editor save time when it only observes the file later.

## Existing issue: `issue-495b31431059`

- Appended evidence and acceptance for the live Luau mode catalog, add/edit/remove reconciliation, menu refresh, persisted event history, and runtime proof.
- No duplicate issue was created.

# Changed files and reverse steps

| File | Change | Reverse |
|---|---|---|
| `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md` | Added the dated decision-log section | Remove only that section |
| Existing issue `issue-495b31431059` | Appended proposal/acceptance to its discussion | Use issue discussion correction tooling if the proposal is withdrawn |
| This changelog | Recorded this session | Remove this file only if the session record itself is withdrawn |

# Validation and limitations

- Source inspection commands: `rg -n "checkExternalFiles|reloadRuntime|external_change|relative_path|working/scripts" src/luau/luau-script-host.cpp docs/specs/mods/luau-scripting.md`; `rg -n "GamemodeRegistry::(loadDirectory|pollReload)|pollReload\\(" src/gamemode/gamemode.cpp src/engine/engine-tick-setup.cpp`.
- Changelog validation: pending.
- No source build or runtime trial was performed. Lua-authored mode registration, menu hot refresh, add/remove detection, and durable line-diff history remain unimplemented/unproven.
