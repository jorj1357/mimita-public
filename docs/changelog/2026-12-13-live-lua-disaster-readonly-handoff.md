# Live Lua disaster read-only implementation handoff

Date: 2026-12-13

## Summary

Created `docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-readonly-handoff.md` for parent issue `issue-fc2dadbf5bd3`. It maps current Luau file lifecycle, project persistence, disaster catalog/primitives, relevant specs, known Wasp runtime evidence, and an ordered implementation/proof plan for a read/write agent.

## Decision record

- Problem and evidence: the requested implementation agent needs a low-investigation handoff; current source shows known-script edit reload support, but no observed new-script registration path or Lua disaster catalog definition API. Existing project manifest/blob storage and physical-part/native disaster owners may be reused. Wasp runtime evidence exists but does not prove add/edit/delete and is not formally registered as an issue run.
- Options considered: (1) implement a new VM/catalog/physics/damage path, rejected because existing Luau host, project store, and native disaster/physical-part owners already cover much of the behavior; (2) integrate file lifecycle with those owners, selected as the smallest evidence-supported implementation hypothesis; it remains subject to current-tree and spec confirmation by the write agent.
- Falsifiable check: a valid new Lua disaster file must be detected, validated, registered, activated, and cause a replicated crate entity to appear within 60 server ticks, then be cleaned up on deletion, all without a C++ build; invalid edits must preserve the last-good version.

## Validation

Read-only source/spec/issue inspection only. No code, config, build, or runtime was changed or executed. The shared tree was already dirty and dev-loop reported a whole-game build in progress. The handoff explicitly labels uncommitted source as unverified against the published runtime.
