# PC VR OpenXR implementation prompt — corrected 2026-12-26

Continue `issue-8109043933b1` from the corrected specification
`docs/specs/vr/pc-vr-openxr.md` and the detailed capability ledger
`docs/specs/vr/pc-vr-capability-matrix.md`. The previous draft and plan were
corrected before implementation: read the full corrected spec rather than the
earlier chat summary.

## Read first

- `AGENTS.md`, `docs/ROUTER.md`, the cold issue brief
  `python devscripts/agent-coord.py issue brief issue-8109043933b1 --cold`,
  and the issue prompt.
- `docs/specs/vr/pc-vr-openxr.md` (corrected rules and event contract).
- `docs/specs/vr/pc-vr-capability-matrix.md` (detailed baseline ledger).
- `docs/specs/input/input-router.md`, `docs/specs/binds/binds.md`,
  `docs/specs/hotreload/hotreload.md`,
  `docs/specs/cross-platform/cross-platform-support-program.md`,
  `docs/specs/debug-logging/debug-logging.md` (Logging Catalog),
  `docs/specs/gui/guiv2.md`, `docs/specs/networking/networking.md`,
  `docs/specs/entity-editor/entity-editor.md`,
  `docs/specs/world-projects/world-projects.md`,
  `docs/specs/replay/replay.md`, and `docs/specs/creators/*` / creator specs
  selected by the router.
- Review `issue-c5d14c0342a9` (presentation/input) and
  `issue-22e043046cd0` (shared input ownership).

## Non-negotiable corrections

1. `shouldRender` comes from `xrWaitFrame`; never set or override it. Every
   began frame ends once with `xrEndFrame`; zero layers when `shouldRender` is
   false or no valid layer exists. Keep the XR session resident while hot-reload
   swaps generations; obey focus/session states and teardown order.
2. One authoritative binding store: extend `config/input/binds.json` with
   backward-compatible v2 arrays/`vr` section and shared settings/terminal
   owners. Do not create `vr-binds.json`. Do not add a parallel input owner;
   hard-coded gameplay key reads must converge on the shared named-action owner.
3. `5 s` startup and `1%` missed-frame values are proposed targets. Pin
   runtime/headset/GPU/refresh, measure baseline and frame timing on the actual
   Quest Link hardware, and keep unmeasured targets unproven.
4. Detailed capability rows in `pc-vr-capability-matrix.md` are the parity
   ledger. Incomplete desktop rows (`INC-*`) are separate. OS dialogs and
   desktop fallback are not automatically parity; resolve each with an
   in-headset route or record an explicit limitation for user approval.
5. `input.normalized`, `camera.look-input`, `ui.button_input`, `terminal.*`,
   `game.generation.*`, etc. are existing names; new `vr.*` events and
   `input.context.changed` are proposed and must be registered in the Logging
   Catalog and `config/debuglogger.json` before implementation. Use exact
   producers, rates, counts and falsifiers from the spec.
6. Verify resident OpenXR ownership, GL context/thread lifetime, game
   generation ABI, one simulation/UI update per frame and per-eye rendering
   against the actual source and OpenXR requirements before editing.

## Implementation order

Use the dependency-ordered tasks on `issue-8109043933b1` (capability baseline;
OpenXR loader/probe/resident session/launch/fallback/`vr` commands; stereo
pipeline; shared VR input/bindings; in-VR UI/pointer/text; gameplay/modes/
chat/multiplayer; creators/editors; developer/debug/logs/hot reload; paired
validation). Start with the capability baseline and the loader/runtime
preflight; do not claim stereo or parity from source inspection, ADB, a
compilation, a desktop mirror or a stereo demo.

## Gates and proof

Follow the root dev-loop build-note and approved-build process; never invoke a
compiler or second loop. Preserve other agents' files and processes. Spec-first
and coordination gates apply before any code edit. Full completion requires
paired desktop and physical VR evidence for every supported capability,
including developer workflows, with pinned build/generation/runtime/GPU/headset
run IDs and client/server journals. Report exactly what changed, what remains
uncertain and whether the issue is ready for implementation.
