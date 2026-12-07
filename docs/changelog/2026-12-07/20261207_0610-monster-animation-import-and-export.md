# Monster Blender animation import and export

- Date: 2026-12-07
- Owner: export-monster-animations
- Issue: [issue-080f9d15a74f](../../issues/capability/20261204-monster-animation-export-and-practical-triangle--issue-080f9d15a74f.md)
- User context: `ctx-2c8b55b68372`
- Specification decision: [blender-animation-authoring.md](../../specs/animations/blender-animation-authoring.md), “2026-12-07 — Isolate Blender monster imports by source”
- Source: `C:\important\quiet\blender-projects\mimita sizing 9.blend` (modified 2026-11-21 16:32)

## Summary

Added a safe `--source-id` option to the existing batch exporter and inventory-time root-basis classification. Exported 25 version-2 JSON clips from the latest Blender file into `config/animations/library/imported/mimita_sizing_9/`. The source manifest is `config/animations/imports/mimita_sizing_9.json`.

The selected monster clips cover Chainsaw Boss, Charger, Crawler, Mutant Wasp, Normal Zombie, and Stabber. Each exported JSON contains one clip with its sampled part poses and duration. The source `.blend` was opened read-only by the background exporter and was not saved.

## Evidence

- Initial full-source inventory: 134 rig roots; 67 ready, 10 review, 51 skip, 6 unsupported.
- Monster selection inventory: 134 roots remain visible; 25 ready, 10 review, 93 skip, 6 unsupported. Nonselected roots are explicitly marked `excluded by --only selection`.
- Blender batch export exited 0: 25 exported, 0 skipped during export, 0 failed. Each JSON is under the source-specific output directory.
- The 10 review entries are five Boomer clips and five Brute clips. Their root quaternion differs from the calibrated default-player basis; the exporter does not convert them.
- Griever collections have no supported six-part animation clips in this source. The manifest keeps the incomplete rigs as unsupported; empty model/duplicate collections remain skipped.
- `python -m py_compile tools/mimita_animation_batch.py` passed.
- `python devscripts/animation_json_check.py` recognized the 25 new files and reported no errors for them. Repository-wide result: 4 errors in pre-existing files: `config/animations/library/avatar/shared/death.json`, `.../jump.json`, and the two `mimita_sizing_6` dash clips, each with an invalid keyframe tick.
- The four pre-existing validation errors are tracked in [issue-9b114b7f26b4](../../issues/bug/20261207-four-version-2-animation-clips-declare-durations-issue-9b114b7f26b4.md). Inspection showed each final keyframe is tick 59 while `durationTicks` is 1 or 5; intended timing is unresolved, so no timing values were changed.
- No avatar profile was changed; runtime playback, matching each monster's GLB rest pose, sounds, weapon actions, and hitboxes remain unproven and were not inferred from the animation data.

## Decision record

- Problem: the batch script was pinned to `mimita_sizing_6`, and exporting an entire newer Blender scene would mix unrelated player clips with monster clips. Some monster roots also use a different basis and cannot safely pass the calibrated exporter.
- Options considered:
  - Reuse the old fixed source ID and overwrite its manifest/output: rejected because this would mix sources and risk replacing existing assets.
  - Force the default basis conversion for every rig: rejected because the exporter explicitly requires the calibrated quaternion and this could create incorrect poses.
  - Add source isolation, selected-root inventory, and a visible review state for mismatched bases: chosen because it preserves the existing clip schema, prevents overwrite, and keeps every source rig visible.
- Chosen: `--source-id` selects the manifest/output namespace; `--only` restricts ready entries while the full inventory remains visible; rigs with a nonmatching basis are marked `review` before export.
- Falsifiable check: inventory the source with `--source-id mimita_sizing_9` and the same repeated `--only` roots, then export. The manifest must retain 134 roots, show 25 ready and 10 review, and the export report must show 25 exported and zero failures. The animation checker must show no errors in the new source directory.

## Human and runtime review still needed

The 25 JSON files are exported assets, not proof that the animations look right on the in-game monster avatars. Before avatar profiles reference them, calibrate a matching monster GLB rest pose and inspect the clips in runtime. Resolve Brute/Boomer basis conversion and any missing monster clips in a follow-up. Attack clips are generic animation clips and have no damage phase markers or weapon/sound/hitbox bindings.
