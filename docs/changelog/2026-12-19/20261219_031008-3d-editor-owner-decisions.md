# Record owner answers to 20 3D editor design questions

- Session: session-be47feafbe22; work-ab81fcec3985; agent editor-decisions.
- Branch: codex/creative-studio; HEAD unchanged 85e1976acd007242b6e249a7585b5019dbb6f24d.
- Issue: issue-848a5ba01470; user source reference chatgpt-3d-editor-audit-20-answers-20261218.
- Date: 2026-12-19 UTC (2026-12-18 local).
- Scope: documentation only, owner-confirmed intent versus unresolved decisions and technical proposals.

## Decision record

Problem: audit identified 20 design gaps. User answered them and materially changed the proposed Play/Stop model. Existing placement ledger also conflicted with the now explicit 10 m camera-front fallback. Alternatives: leave answers in chat (rejected, transient); silently implement all decisions (rejected, cross-owner open choices); record exact decisions with links and amend the relevant map editor ledger only (chosen). Reason: preserve owner direction without inventing implementation commitments. Falsifier: missing answer, incorrect priority, mandatory Stop/Play flow, or undocumented assumption presented as owner-approved.

## Changed files

| File | Change |
|---|---|
| docs/specs/creator-tools/3d-editor-owner-decisions-2026-12-18.md | New 20-decision record and proposed evidence/falsifiers, with explicit open choices. |
| docs/specs/entity-editor/entity-editor.md | Update ledger PART-PLACEMENT-01, SELECTION-01, GIZMO-01, SIM-01 and add decision cross-reference. |
| docs/issues/improvement/20261120-map-editor-feature-slices-through-proof-issue-848a5ba01470.md | Coordinator issue suggestion records decisions and review needs; append-only. |

Pre-existing dirty checkout and audit preserved. No product code or config edited. No implementation/build/runtime/human acceptance claims. Existing historical evidence included and clearly distinguished. Reverse by reviewing only this session's doc additions; do not revert unrelated existing edits or immutable context/discussion.

## Validation

Textually inspected new record and updated ledger. Exact 20 numbered decisions, explicit open decisions, 10 m fallback, vertex > grid > surface, no mandatory edit/play restart. No build needed. Cross-owner specification reconciliation and runtime proofs remain pending.
