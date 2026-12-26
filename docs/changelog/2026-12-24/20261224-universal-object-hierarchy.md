# Universal object hierarchy clarification

## Decision record

The user clarified that actor limbs should be general parts and that ropes,
rods and attachments should all participate in arbitrary parent/child nesting.
A folder-only drop path cannot satisfy this. Reuse common hierarchy operations
with separate runtime constraint endpoint ownership. Verify mixed-kind nesting,
cycles, transform preservation, endpoint integrity and live drag/drop.

## Changes

- docs/specs/entity-editor/entity-editor.md: universal hierarchy clarification.
  Before: general operations contract without universal hierarchy details.
  After: "### Universal authored hierarchy clarification — R-MAP-EDITOR-OBJECT-OPERATIONS-01"
- issue-0ab11baa2e13: appended the implementation clarification.

## Limits

Specification and handoff only. No source code or build changed. Runtime
semantics for constraint parent-frame changes still require implementation
and proof.
