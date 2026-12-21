# Build improvement strategy

- Session ID: work-68c67effac0c
- Owner: codex-build-strategy
- Date: 2026-12-20 16:55 EST
- Issue: issue-136d4553ff92
- Context: ctx-444cef9ff4fa

## Decision record

The user asked how to improve build latency alongside feature work.
The existing build observability issue and header fan-out issue cover
parts of the work. A broad rewrite was rejected because it introduces
unmeasured risk to the current whole-game DLL contract. A bounded,
evidence-driven improvement proposal was appended to the existing issue.
Compare request-to-live latency, compiled object count and correctness
on equivalent builds to test each proposed change.

## Review

Read the build observability, header boundary and hot-layer latency
specifications and the existing header fan-out issue. The hot-layer
language target is deferred. Pimpl reduces dependencies and does not
itself provide live reload.

## Verification

Recorded the proposal through the coordination issue discussion.
No compiler, runtime or architecture changes were made.
