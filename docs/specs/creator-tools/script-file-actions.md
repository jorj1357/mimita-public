# Script file actions

## R-EDITOR-SCRIPT-FILE-01

Every project script selected in the map editor exposes Open in File Explorer
and Copy Path beside Open Script, regardless of its script context. Open in
File Explorer selects the actual editable working file. Copy Path copies its
absolute filesystem path. Scratch buffers and missing files cannot be revealed.

The working file belongs to WorldProjectStore. External saves enter the existing
Luau validation and live reload path. A valid save activates at the next safe
boundary while the project is running. Invalid saves retain the last valid
runtime revision and report the error. Published versions remain immutable.

## Evidence

Good events include `code_editor.script_file.revealed` and
`code_editor.script_file.path_copied` with project ID, script ID and absolute
path. External saves must produce the existing
`code_editor.external_change.detected` and reload events for the changed hash.
A failed reveal or copy emits `code_editor.script_file.action_failed` with
the reason. Missing files must never result in copying a logical object ID.

Verify by selecting scripts in the project explorer, copying the path,
revealing the file, saving a valid change in an external editor and observing
the new runtime revision. Invalid source must leave the last valid revision
running. Measure detection-to-activation time from the existing reload event.

## Existing owners

[Code editor](code-editor.md) owns script editing. The map editor owns the
project explorer. WorldProjectStore owns the working files. The Luau script
host owns external change validation and activation.

## Decision log

2026-12-27, user request in script-path-tools-20261227: expose the actual
editable path beside each project script so creators can use VS Code and
see saved changes in the game. Reuse the existing working-copy and reload
owners to keep one source of truth.

## Opening externally edited scripts

When a project script is opened in the in-game editor, the editable working
file is displayed if it differs from the stored project revision. The editor
keeps the stored revision as its project save base and the working text as its
local edit baseline. Loading a working file does not create an unsaved local
edit. Opening a script never overwrites the working file. Invalid or oversized
text is reported without replacing the buffer.

The opening event identifies the stored hash. A
`code_editor.script.external_buffer.loaded` event records the working hash,
stored hash, project and script IDs. A changed buffer must remain protected
against replacing another saved project revision.

Decision 2026-12-27, script-buffer-sync-20261227: show the working text on
open because an external edit can precede Play Test and its runtime watcher.

## R-EDITOR-SCRIPT-FILE-01 — Lua auto reload in the map editor

Editor settings exposes Lua auto reload as a session toggle, initially off.
When enabled, the shared config polling cadence checks the open project
script at most once per second. Scratch buffers and closed documents are
excluded. Read only the selected working file, and compare its content hash
before updating the visible buffer. A successful refresh displays a hot-reload
tip naming the script. Turning the toggle off stops editor refreshes. Existing
server-side project reconciliation remains independent.

Use the existing WorldProjectStore path and Luau script host validation and
activation path. The editor must preserve unsaved local edits on conflict,
retain its undo history, and guard against a changed document revision. Invalid
encoding, oversized or incomplete reads leave the buffer intact. Syntax errors
remain visible for correction while runtime validation keeps the last-good
script active.
Runtime activation occurs at its existing safe boundary while the world runs.
The editor refresh may precede runtime activation. Do not claim execution from
the editor refresh notification.

Good events

| Event | Required evidence |
|---|---|
| `code_editor.lua_auto_reload.toggled` | enabled, rule_id |
| `code_editor.script.external_buffer.refreshed` | project_id, script_id, path, previous_hash, source_hash, buffer_revision |
| `code_editor.script.external_buffer.rendered` | project_id, script_id, source_hash, buffer_revision, draw_submitted |
| `code_editor.external_change.detected` | Existing server detection with old_hash and new_hash |
| `luau.script.reloaded` | Existing runtime activation with from_hash, to_hash and tick |

Bad events

| Event | Required evidence |
|---|---|
| `code_editor.script.external_buffer.conflict` | project_id, script_id, buffer_hash, disk_hash, reason |
| `code_editor.script.external_buffer.rejected` | project_id, script_id, path, reason |
| `code_editor.live_reload.rejected` | Existing runtime rejection with last-good active hash |

At 1 Hz, a stable external save should reach the editor on the next eligible
poll, plus file read and rendering time. Unchanged files produce no refresh
events or tips. Match hashes across the file, buffer, rendered submission and
runtime activation. Drawing submission requires a visible frame check for
human visual acceptance. Exercise toggle off, a dirty buffer, invalid source,
and a change during Play Test.

Decision 2026-12-27, issue-addd4fee479e: reuse the config polling cadence and
existing Luau runtime reconciliation. A separate watcher would duplicate
filesystem work and introduce another change owner. Preserve the independent
server scanner and limit the new editor check to the open document.

The existing `code_editor auto_reload on|off` command invokes the same setting
as the map editor button. This permits repeatable live verification through the
dev-loop when the dashboard cannot host the game window.

Decision 2026-12-27, issue-addd4fee479e: expose the shared setting through the
existing editor command so the runtime path can be exercised in an isolated run.

Decision 2026-12-27, issue-f4dc28f20d1c. Load working text as the local
baseline while retaining the stored project save revision. This allows repeated
opens and subsequent disk refreshes while preserving real unsaved local edits.

A blocked open due to genuine local edits shows a notification even when the
code editor is closed, with code_editor.script.document.rejected recording
unsaved_buffer. Save or undo the local edits before switching documents.
