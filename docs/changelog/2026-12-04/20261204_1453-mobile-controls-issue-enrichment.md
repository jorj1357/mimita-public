# Mobile controls issue — recon enrichment addendum

Date: 2026-12-04

## Result

Appended an architecture-recon addendum to the existing touchscreen-controls
issue `issue-3fa886e967d7` (created earlier the same day) in response to user
context `ctx-6990586f4d49` ("can you add mobile controls issue and put as much
info in it as u can"). No new duplicate issue was created. Acknowledged the
context in the coordination brain.

## Evidence captured (source recon only; no build or runtime proof)

- `InputRouter` has no Touch source (`src/input/input-router.h:15`); host event
  ABI has no touch kind.
- The action/binding model is physical key-integer based
  (`src/input/input-commands.h:113-116`), so `touch:`/`pad:` tokens are not
  consumable yet.
- Several gameplay actions bypass the named-action layer via raw GLFW key reads
  in `src/input/input-poll.cpp` (interact/revive F, ragdoll G, shield Q, grab E,
  hotbar 0-9, arrow movement, primary/secondary mouse), so a touch layer cannot
  drive them until they move onto named actions.
- GUI/spec already anticipates touch (`docs/specs/gui/guiv2.md:771-794`,
  `docs/specs/gui/inventory.md:19,35,149`); no mobile build/toolchain exists
  (Windows/GLFW resident host only).

The addendum records a proposed staged first slice, action inventory, proposed
good/bad proof events, open decisions, and risks.

## Next actions

Resolve open decisions (first target device/OS, first mode, orientation, layout)
and write `docs/specs/input/touch-controls.md` before implementation. Do not
claim touch behavior without a pinned real-device run journal.
