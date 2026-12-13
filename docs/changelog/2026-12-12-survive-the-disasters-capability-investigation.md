# Survive the Disasters capability investigation

Date: 2026-12-12. Scope: read-only investigation and report artifacts.

## Decision

- Problem/evidence: the proposed executable-flow specification has 86 requirement IDs spanning UI, editors, Luau, gameplay and shared proof infrastructure; repository code, historical proof and current live journals must be distinguished.
- Options considered: implement missing feature work while investigating (rejected because the request explicitly prohibits feature implementation); report only broad feature status (rejected because it cannot seed precise issues); create a machine-readable per-requirement matrix plus a readable evidence report (chosen).
- Chosen option: document current source owners, known historical runtime evidence, current unrelated journal evidence, existing generic test infrastructure, gaps and unresolved ownership conflicts without modifying production code.
- Falsifiable check: the matrix lists all 86 IDs from the named Page, preserves each action/acceptance text, and includes an independent implementation/event/assertion/regression/runtime classification. Confirm with JSON parsing and an ID count of 86.

## Artifacts

- `docs/investigations/2026-12-12-survive-the-disasters-capability-matrix.json`
- `docs/investigations/2026-12-12-survive-the-disasters-capability-report.md`

## Evidence

- Investigated commit: `0a323033c75859ac50b73a7f9282f7a4371ac076`.
- Current 2026-12-12 run manifests identify RL Free Play, not Survive mode. Their disaster package load events are only catalog discovery evidence.
- Historical generation-1012 evidence is summarized from `docs/changelog/2026-12-03/20261203_2025-survive-core-first-playable.md` and `docs/changelog/2026-12-03/20261203_2100-survive-disaster-primitives-runtime.md`.
- No gameplay tests were executed. CLI help was read to identify supported command shapes.
- Validation: matrix parses as valid JSON; 86 unique requirement IDs and 12 evidence profiles; changelog validation passed (documentation-only work).

## Decision record link

The durable behavior decisions are owned by the existing Survive, disaster Luau, points ledger, and canonical JSONL specifications. This investigation records their conflict; it does not change them.
