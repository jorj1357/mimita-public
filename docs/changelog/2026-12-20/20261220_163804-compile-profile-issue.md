# Compile profile issue proposal

- Session ID: work-958e57d2f812
- Owner: codex-compile-profile-issue
- Date: 2026-12-20 16:38 EST
- Issue: issue-136d4553ff92
- Context: ctx-f620fb9e8f14

## Changes

Appended the requested Compile profile dashboard panel to the existing
build observability issue through the coordination issue discussion.
The proposal includes slow files, compiler stages, available function names,
dependencies, memory, comparisons and drill-down evidence.

## Review

The spec-behavior review in docs/skills/spec-behavior-review-v1.md found
existing compiler profile and postmortem data to reuse. Per-function elapsed
times need separate instrumentation. Missing measurements must remain unknown.

## Verification

Confirmed the proposal appears in the issue document. No dashboard code,
build or runtime behavior changed. Visual acceptance remains future work.
