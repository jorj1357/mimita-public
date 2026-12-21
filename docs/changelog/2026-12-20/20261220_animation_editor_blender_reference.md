# Animation editor Blender reference

- Session ID: work-254f947908a6
- Owner: codex-animation-blender
- Date: 2026-12-20
- Status: Documentation only

## Request and changes

Reviewed the informal animation workflow in animations.md and Blender's
published source and documentation. Added the proposed workflow, source
links, license considerations and verification steps to animation-editor.md.
Context ctx-7f38bda92d9b.

## Decision record

The top of animations.md contains informal workflow notes. The editor spec
owns the desired editor behavior. Directly copying Blender editor code was
rejected because its GPL terms can affect distribution of the combined work.
Independent implementation using existing MiMITA owners preserves the desired
workflow and avoids unreviewed license obligations. The decision is recorded
in the [editor spec](../../specs/animations/animation-editor.md).

The falsifiable check is a visible editor run that keys, scrubs, saves and
reloads a pose with Auto Key both on and off.

## Verification

Checked the documentation diff and source license headers. No engine code
changed. Build, runtime and visual acceptance remain open.
