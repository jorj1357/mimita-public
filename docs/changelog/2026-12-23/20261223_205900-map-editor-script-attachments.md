# Open and edit Map Editor Script attachments

- Task ID: work-1df9cacc9400
- Session ID: session-0a9440c0bcbb
- Owner: codex-map-script-editor
- Issue: issue-e3ffc99a9dd8
- Context: ctx-9925267eadee
- Date: 2026-12-23

# Decision record

## Change: Child Script source and editor workflow

- Problem and evidence: Project script rows open through `openWorldProjectScript`, but MapAttachment Script rows only select the attachment. The runtime synthesizes `attach_<attachment-id>` from inline attachment source, while the project editor and external-file workflow operate on working script documents.
- Options considered
  1. Add a separate inline editor/save path for attachment values. Rejected because creating a second source bypasses the existing project version and external reload owner.
  2. Keep attachment scripts runtime-only and expose no source file. Rejected because withholding a source file prevents editing the same content in the in-game editor and VS Code.
  3. Adopt each attachment once as `working/scripts/attach_<id>.luau`, chosen.
- Why this option: The stable attachment ID and parent remain in the map; the project script document owns the editable source, existing save/revision/reload paths continue to apply, and the runtime's existing ID collision check avoids adding a second VM.
- Falsifiable check: In a pinned live run, double-click a child Script, save and reopen, edit its copied source file externally, and confirm matching script ID, hash and context in the runtime journal.
- Rollback: Revert this session's Rule `R-MAP-EDITOR-SCRIPT-01`, Map Editor click/copy-source controls and project attachment-document bridge. Preserve the pre-existing map Boolean and other unrelated edits.

# Specification alignment

`R-MAP-EDITOR-SCRIPT-01` and its decision record are in `docs/specs/entity-editor/entity-editor.md`. Logical Copy Path stays distinct from the new Copy Source action. Whether scripts can switch between spatial attachments and non-spatial service entries remains open.

# Implementation

| File | Change |
| --- | --- |
| `src/mapeditor/map-editor.cpp` | Double-click child Script rows to open the project document; add Copy Source for the absolute working file. |
| `src/mapeditor/map-editor-projects.cpp` | Adopt legacy inline source once as the attachment's project script document and resolve its on-disk path. |
| `src/mapeditor/map-editor-projects.h` | Expose attachment open and source-path preparation helpers. |
| `src/luau/luau-script-host.cpp` | Expose the existing header parser's script context for adoption. |
| `src/luau/luau-script-host.h` | Declare the context query. |
| `docs/specs/entity-editor/entity-editor.md` | Define source identity, open/save/path and parent-independent runtime behavior. |

# Validation

`git diff --check` completed without whitespace errors. `python devscripts/evidence-watch.py list --json` found no visible checkout runtime, so no live behavior was observed. No compile or runtime proof is claimed: the latest dev-loop status has a pending Mode 3 batch generation 80 containing these paths and overlapping Map Editor/Boolean geometry work. A coordination question was sent to `boolean-map-editor`; no reply was observed before this handoff. The required postmortem and pinned live script open/save/external-edit/runtime checks remain outstanding. Shading, gizmo ordering and texture picker behavior have not been re-tested in-game.

Two build notes were queued because the first note omitted the mandatory behavior rule ID; notes are `f152b61c851d` and `1e730ff8ecc2`. Both name `R-MAP-EDITOR-SCRIPT-01`-related paths. No build request was started to avoid competing with the shared pending batch.
