# Shop scripting and Object Explorer

- Session: session-7f450ce3b606
- Owner: codex-shop-editor
- Status: source changes pending build and runtime proof

## Decision record

### Change: Object labels and Copy Path

- Problem and observed evidence: issue-e20d192e3519 reports all Add Object results as Attachment. The editor stores typed children in MapAttachment and displays the storage kind.
- Options considered:
  1. Split the storage kind for every child. Rejected because it changes references and persistence.
  2. Display the existing authored type and retain stable storage references. Chosen.
- Why: preserves existing map data and makes the visible type useful.
- Falsifiable check: create a StringValue and Attachment, inspect distinct row labels, copy the shop counter path and compare the map, kind and ID.
- Specification: docs/specs/entity-editor/entity-editor.md, R-MAP-EDITOR-OBJECT-01.

### Change: Shop example

- Problem and observed evidence: rpg2012_shop_counter has no tags and its saved interaction opens the native shop at 4.5 m. Luau shop APIs use the global native catalog.
- Options considered:
  1. Implement a separate balance writer. Rejected because it bypasses the authoritative purchase transaction.
  2. Stage a physical-stand example using the existing shop owner. Chosen.
- Why: authors can select offers and ranges in Luau while existing validation remains authoritative.
- Falsifiable check: activate a configured stand in a pinned world and observe exactly one server purchase or rejection with the expected balance change.
- Specification: docs/specs/mods/luau-scripting.md, R-LUAU-PROMPT-01.
- Follow-up: issue-c79fe5c9a6af tracks per-project catalogs and shop UI integration. issue-f042f294edb2 tracks folders and selection scripts.

## Validation

- git diff --check passed for the edited tracked files.
- Verified declared Luau capabilities and sample offer exist in the registries.
- Build request build-request-289deae0c168 remains proposed. The active build and resource pressure prevented approval.
- Live control endpoint was unreachable. The example was not installed in rpg2012. No runtime or visual proof was obtained.
- Other agents' existing edits in map-editor.cpp and entity-editor.md were preserved.
