# Player fix proposals and hosted forks

## Summary

Document player proposals and independently hosted game forks, including the
five-to-60-second world timeout example.

## Decision record

- Problem and evidence: The user requested a Git-like way for players to propose
  fixes or host their own versions. World projects already specify fork lineage.
- Alternatives: Directly editing the hosted game would bypass owner review.
  Copying the game without lineage would lose attribution and the base revision.
- Decision: Extend the existing world project specification with proposals and
  independent hosting. Reuse version lineage and creative review requests.
- Rationale: Preserve the original game while letting players try a fix.
- Falsifiable check: A fork uses its own supported timeout and leaves the parent
  unchanged. An accepted proposal creates a new parent version.
- Durable decision: [World projects](../../specs/world-projects/world-projects.md#player-fixes-and-hosted-forks).

## Evidence

Documentation and specification review only. Runtime implementation and human
acceptance remain unverified. Review used the specification and behavior review
and documentation checker checklists.
