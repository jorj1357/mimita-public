# Map editor text and signs

- Session ID: work-beb4ae454301
- Owner: map-editor-text
- Date: 2026-12-20 09:45 EST
- Branch: codex/creative-studio
- Issue: issue-848a5ba01470
- Status: Documentation only

## Request and changes

Appended the user's verbatim request as context ctx-ecd55b92d42d and added a proposal to the map editor issue for text objects, surface signs and floating world-space GUI. The proposal lists properties, persistence, replication and visual acceptance checks.

The object names and standalone text geometry remain design proposals. No engine code, configuration or specifications were changed. Other working-tree changes were left untouched.

## Decision record

The existing map editor issue already tracks editor feature slices. A separate issue would fragment the requested workflow. Recording the request there preserves the shared history. The GUI specification already describes shared screen-space and world-space primitives, so the proposal refers to that architecture.

The check is that the issue contains the original quote and the proposed sign workflow. Implementation and runtime proof remain open.

## Verification

Confirmed the appended proposal in the generated issue document. No build or runtime test was needed for this documentation change. Visual acceptance remains open.
