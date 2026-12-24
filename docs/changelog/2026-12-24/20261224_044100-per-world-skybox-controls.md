# Per-world skybox controls in Map Editor

- Task ID: work-527d2ef86f31
- Session ID: session-37ea99c92781
- Owner: skybox-project-settings
- Issue: issue-acfbf8bbf281
- Context: ctx-43228c328149
- Date: 2026-12-24

## Decision record

### Change: Save skybox motion and stretch with each world

- Problem and evidence: The skybox renderer already reads global rotation
  speed, rainbow hue speed, and stretch from `config/skybox.json`, while the
  Map Editor environment saved only the skybox folder, scale, and offset. These
  global animation settings could not be tuned per project.
- Options considered:
  1. Keep the controls in global `config/skybox.json`, rejected because a
     change would affect every world and would not travel with a project.
  2. Add another world override document, rejected because the existing map
     environment already owns versioned, saved, hashed, and replicated skybox
     settings.
  3. Extend the existing map environment and reuse the current Skybox owner,
     chosen.
- Why this option: It keeps each world's values in its existing saved map
  document and avoids a second source of skybox state.
- Falsifiable check: Save distinct values in two projects, reopen each, and
  observe `env.runtime.applied` values plus visible rotation, hue cycling, and
  stretch. A shared or missing value disproves the change.
- Rollback: Revert only the per-map skybox fields, controls, renderer binding,
  and this spec addition; retain unrelated edits already present in the shared
  checkout.

## Specification alignment

`R-ENVIRONMENT-AUTHORING-PROOF-01` in
`docs/specs/visuals/map-environment-authoring.md` now specifies the project
fields, compatibility defaults, command/UI parity, existing owners, and proof
requirements.

## Implementation

- Added map environment fields for rotation speed and rainbow hue speed. The
  existing X/Y scale fields are labelled Stretch X/Y in the editor.
- Saved, loaded, clamped, and hashed the new fields with the map environment.
- Added the controls to the shared `mapeditor env_set` field path and skybox
  panel, and included the values in environment reports.
- Applied authored rates and stretch through the existing Skybox renderer and
  added the values to `env.runtime.applied`.
- Preserved the currently authored-map defaults for older environment blocks;
  maps without an environment continue to use `config/skybox.json`.
- Preserved the pre-existing child-script edits in `src/mapeditor/map-editor.cpp`.

## Validation

- `git diff --check` passed.
- Approved build request `build-request-b7ff2b19d109` ended as
  `game-dll-20261224T043416688469Z-1314da`. Dev-loop preflight failed after
  52 ms with `disk_low: 247 MB free, need 2048 MB after auto-prune`.
- No compilation, linking, project save/reopen run, or runtime visual proof
  occurred. The exact build postmortem is
  `.dev/build-timings/game-dll-20261224T043416688469Z-1314da.json`.
- Build and runtime proof remain open until the root dev-loop can build after
  disk capacity recovers. A follow-up build note is queued with the owning rule
  ID.
