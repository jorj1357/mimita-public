# Marker clip editor for ClipForge CMD

## Decision record

- Problem and evidence. The external tool had render plans and overlay presets, but no interactive marker timeline or undo history. The user requested a quick stream clipping workflow. Context source `video-marker-editor-request-20261223`.
- Options considered. A separate editor project would duplicate the JSON format. A second compositor would risk preview and export drift. Rendering an entire stream for every edit would delay interaction.
- Choice. Extend the existing render plan and FFmpeg graph with independent marker instances. Render short preview windows and reuse the same graph for MP4 export.
- Falsifiable check. Decode both outputs at 20.0, 21.0 and 21.5 seconds and during their fades. Compare frames and audio onset, fade and silence. Save and reopen the plan and exercise undo/redo.
- Specification. `docs/specs/creator-tools/video-editor.md`, R-VIDEO-MARKER-01.

## Evidence

- `content/videoeditorcmd/tests/test_markers.py` passed all three tests with FFmpeg on Windows. Nine frame comparisons had mean absolute RGB error at most 0.772 on a 0–255 scale. Audio onset, fade, overlap and final silence assertions passed. Source audio also passed seek-window checks.
- Generated project, rendered MP4, preview and measured values are in `content/videoeditorcmd/output/marker-proof-20261223/`.
- A Tk smoke check loaded a preview frame and exercised insertion, undo and redo.
- Human assessment of playback responsiveness and device audio synchronization remains open. Preview sound uses FFplay separately from the frame display. Loud overlapping sounds can clip.
- No game build was needed for this standalone Python tool.
