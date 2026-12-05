# Creator Studio: project-buffer save WIP (paused)

## Change in progress

Added an editor snapshot API and a shared project-script persistence helper.
The planned in-game command is `worldproject script-save-buffer`; it will use
the editor's base source hash and project head to reject stale saves, reuse the
existing `WorldProjectStore` version path, and update the editor baseline only
after success. The store helper also avoids a redundant version for unchanged
source and reports rollback status on failed persistence.

The code-editor and world-project specifications describe the intended
success, stale-save, and failure behavior. The implementation has not been
built, launched, or runtime-proven. No build request was submitted because the
user paused the goal during this slice.

## Build and coordination state

- Branch: `codex/creative-studio`.
- Existing published DLL remains generation 1044. It does not contain these
  buffer-save changes.
- Pending build notes: `858c944f8435` and fanout correction
  `71739f173c9b`. The current dependency graph reports 4 sources affected by
  `src/luau/luau-code-editor.h`; the first note used a stale estimate of 2 and
  the second records the corrected count.
- No build approval request or compiler attempt exists for this WIP.
- I sent bounded ownership questions about the active editor and live run to
  the reported owner, received no reply in the inspected inbox, and recorded
  that handoff in issue `issue-5534074d9309`. I did not control or stop the
  visible client PID 13300 (`20261204_234604`) or server PID 3124
  (`20261204_230651`).

## Files touched in this slice

- `src/luau/luau-code-editor.h`
- `src/luau/luau-code-editor.cpp`
- `src/mapeditor/map-editor-projects.cpp`
- `docs/specs/creator-tools/code-editor.md`
- `docs/specs/world-projects/world-projects.md`
- `docs/changelog/2026-12-04/20261204_2351-creator-studio-buffer-save-wip.md`

## Resume steps

1. Review the shared working tree and pending build notes; do not assume this
   WIP compiles.
2. Finish source review and command/API wiring, then request an approved root
   dev-loop DLL build.
3. Pin a visible test run, edit and save the existing project script, verify
   persisted source/project hashes and a fresh reopen in the same client, then
   capture the stale-head rejection path.
4. Measure frame and server-tick performance separately; the prior Creator
   Studio run missed the 240 FPS p95 target.
