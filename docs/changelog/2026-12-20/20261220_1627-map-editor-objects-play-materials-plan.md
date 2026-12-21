# Map Editor insertion, simulation and material sound plan

- Session ID: work-8a036f245eff
- Issue: issue-1fde7fee00b1
- Status: plan ready, integration pending

# Decision record

The fixed context menu creates child blocks for attachments. The editor freeze flag only partially covers the requested live workflow. Local and remote footsteps currently select generic walk sounds. The user supplied three placeholder recordings.

1. A separate GUI-only object implementation was rejected because code and GUI need the same operations and persistence.
2. Reusing the existing editor, constraint, project and audio owners was chosen. It preserves shared identity and undo.
3. A render-only rope or a visual freeze was rejected because the user needs actual physics and a paused authoritative tick.

The falsifiable check is a selectable attachment hierarchy and physical rope that swings after resume, while paused edits remain available. Walking on three surfaces must select the supplied assets. Revert these documentation additions and staged assets if the plan is withdrawn.

# Changes

- Added the plan in `docs/handoffs/2026-12-20-map-editor-objects-play-materials.md`.
- Added decisions in `docs/specs/entity-editor/entity-editor.md` and `docs/specs/creators/materials-and-surface-sounds.md`.
- Copied the supplied grass, metal and woodplastic MP3 files to `assets/sound/surfaces/`.
- Added exact-file exceptions to `.gitignore` at lines 49–51 so the placeholders can be tracked.
- Created issue-1fde7fee00b1 with seven dependency-linked tasks.

# Verification

The supplied files were present and copied with SHA-256 hashes recorded during the session. Source inspection found existing material densities, generic footsteps, a fixed attachment menu and a partial freeze flag.

The editor controls, hierarchical points, authoritative pause and surface audio playback remain unimplemented. No game build or runtime proof was performed in this session.
