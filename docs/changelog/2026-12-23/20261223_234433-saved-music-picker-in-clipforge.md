# Saved music picker in ClipForge

- Task ID: work-d5e25a476a7b
- Session ID: work-d5e25a476a7b
- Owner: music-picker
- Issue: issue-a1a8d04c7fd5
- Context: ctx-cb0fa8cb2a47
- Date: 2026-12-23

# Decision record

## Change: Saved background music in the external editor

- Problem and evidence: The current picker asked for a file manually while the older tool stored 26 song entries with source offsets.
- Options considered
  1. Keep manual entry, rejected because it loses the saved selection workflow.
  2. Reuse the local library and shared audio renderer, chosen.
- Why this option: The same source range is available to the editor, saved plan, preview and export.
- Falsifiable check: Decode preview and export with a 1.25 second source offset and a 1.5 second range. Check matching audio and silence after the range.
- Rollback: Revert only this session's picker, library, plan and audio graph changes while preserving other edits.

# Specification alignment

R-VIDEO-MUSIC-01 in docs/specs/creator-tools/video-editor.md describes the picker and evidence.

# Implementation

| File | Change |
| --- | --- |
| `content/videoeditorcmd/core/music_library.py` | Load and save song ranges |
| `content/videoeditorcmd/editing/music_picker.py` | Provide the picker |
| `content/videoeditorcmd/core/render_plan.py` | Persist background music |
| `content/videoeditorcmd/editing/filtergraph.py` | Reset trimmed audio timestamps |

- core/music_library.py loads legacy offsets and saves local song ranges.
- editing/music_picker.py provides search, preview, add, edit and delete.
- editing/marker_ui.py applies and removes background music with undo and redo.
- core/interactive.py exposes the saved picker in the CLI.
- core/render_plan.py persists background music and clamps playback to clip length.
- editing/filtergraph.py resets trimmed audio timestamps.
- editing/renderer.py validates and includes the selected audio input.
- README.md documents usage.

# Validation

Python compilation passed. The full videoeditorcmd unittest suite passed,
including decoded preview and export audio tests with a nonzero source offset
and bounded end. The interactive desktop picker and device playback still
require human review. No game DLL build was needed for these Python changes.

## Change: Per-song volume multiplier and default MiMITA outro

- Problem and evidence: The picker had no direct loudness control, and the CLI intro/outro prompt skipped branding on Enter even though the repository has a MiMITA outro asset.
- Options considered
  1. Adjust volume after export, rejected because the requested level should be part of preview and project settings.
  2. Store a multiplier on the selected music track and use the existing FFmpeg audio graph, chosen.
  3. Leave Enter as skip, rejected because it makes the bundled MiMITA asset require extra manual work.
- Why this option: A multiplier of 1 preserves the source level and values such as 0.5 reduce it predictably. The default logo keeps custom-file and skip choices available.
- Falsifiable check: Inspect the plan and audio graph for the chosen multiplier. Confirm Enter selects the existing MiMITA asset, a custom path remains selectable, and the skip choice clears it.
- Rollback: Revert only the volume and intro/outro default additions.

The earlier full test suite passed before these follow-up changes. The volume multiplier and branding prompt have not been re-tested.

## Change: Reveal the successful export

- Problem and evidence: The user asked for a new File Explorer window with the finished file selected when the export completes.
- Options considered
  1. Open only the output folder, rejected because it leaves the new file unselected.
  2. Run Explorer with the new-window and select-file switches, chosen.
- Why this option: It directly opens the exported MP4 and selects it on successful completion.
- Falsifiable check: Complete an export and observe a new Explorer window with that MP4 selected. A failed export must not open Explorer.
- Rollback: Remove the reveal call from the export success handler.
