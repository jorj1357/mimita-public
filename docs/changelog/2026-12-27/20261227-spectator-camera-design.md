# Record live spectator camera proposal

- Date 2026-12-27 UTC
- Owner spectator-camera-design
- Context ctx-c380cb20f714
- Status design proposal documented

## Changes

Added R-SPECTATOR-CAMERA-01 and R-SPECTATOR-CAMERA-02 to
`docs/specs/creator-tools/video-editor.md`. The proposal covers numbered actor
selection, first and third person, automatic and cinematic views, shared
PostFX and camera controls, and evidence expectations.

## Decision record

### Spectator camera and creative controls

- Problem and evidence: The user proposed live actor selection and cinematic presentation. Source inspection found replay spectator orbit in `src/replay/replay-player.cpp`, forced death freecam in `src/engine/engine-tick-camera.cpp`, and existing PostFX parameters in `src/render/post-fx.h`.
- Alternatives: A separate effect system would duplicate existing PostFX. Treating list positions as persistent actor IDs could switch targets when the roster changes. Immediate implementation would commit unresolved automatic angle and cinematic preset choices.
- Chosen option: Document the proposed interface and reuse of existing camera, editor and effect owners for review.
- Why: This preserves the requested creative workflow and makes the unresolved choices visible before implementation.
- Falsifiable check: Selecting entries 1 and 28 must keep the selected actor identity through roster changes, and cinematic preview and export must agree on framing and effect values.

The durable decision is in the video editor specification's spectator camera
decision log. Automatic angle selection, cinematic preset values and team
permission mapping remain open. No runtime behavior or build was changed.

## Review

Source inspection only. Live camera behavior, visual quality and export
agreement remain unverified.
