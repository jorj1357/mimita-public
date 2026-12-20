# 3D map editor repository baseline audit

- Session: session-028642036474 / work-235b5d8ac964
- Agent: audit-3d-editor
- Timestamp UTC: 2026-12-19T01:58:17Z
- Branch: codex/creative-studio
- Base/final HEAD: 85e1976acd007242b6e249a7585b5019dbb6f24d
- User context: ctx-6876d4e5b2fd
- Related issue discussion: issue-848a5ba01470

## Requested behavior

Audit the repository against the journal in Pasted text (2)(1).txt using Pasted text(7).txt prompt. Create new audit docs only. No product edits.

## Pre-existing changes

The initial checkout was dirty: config/analytics.json; config/maps/grasslands.json; devscripts/blender-ai; docs/issues/README.md and existing issue files; docs/specs/entity-editor/entity-editor.md; deleted docs/specs/creator-tools/3d-models.md; untracked docs/specs/creator-tools/3d-map-editor-models.md, generation-1382 evidence and another agent's changelog. Those files were not edited by this audit. Other agents can modify the shared tree independently; do not revert them.

## Decision record

Documentation-only: the observed current map editor differs from the universal graph and has partial existing proof. Options: implement features now (rejected because the user explicitly requested investigation, not implementation), treat prior specs as complete proof (rejected because code and historical visual results disagree), or create a separate evidence-labeled baseline (chosen). Falsifiable check: matrix JSON and CSV have matching unique row IDs, search positive control works, six requested deliverables plus search metadata exist; no build or source/config edits by this session. Audit files can be reviewed/replaced independently of product code.

## Changed files and reverse steps

| File | Change |
|---|---|
| docs/audits/2026-12-18-3d-editor/3d-editor-audit.md | New report |
| docs/audits/2026-12-18-3d-editor/3d-editor-feature-matrix.json | New 283-row inventory |
| docs/audits/2026-12-18-3d-editor/3d-editor-feature-matrix.csv | Same inventory |
| docs/audits/2026-12-18-3d-editor/3d-editor-search-method.json | Exact search method and positive control |
| docs/audits/2026-12-18-3d-editor/3d-editor-behavior-contracts.md | Proposed interaction contracts |
| docs/audits/2026-12-18-3d-editor/3d-editor-open-questions.md | 20 pending decisions |
| docs/audits/2026-12-18-3d-editor/3d-editor-implementation-roadmap.md | Proposed dependency stages |

Reverse: remove only the seven new audit files if requested; preserve pre-existing edits. Coordinator issue suggestion appended through supported CLI, never rewrite it.

## Validation / evidence

- Matrix 283 distinct IDs, JSON/CSV counts match. 238 rows have source matches; 149 document matches. Search exact regex/roots and counts in search-method JSON; positive control 2 lines exit 0.
- python devscripts/quality/test_map_editor_slice.py: exit 0 PASS 11 mutations.
- python devscripts/quality/test_map_gizmo_contract.py: exit 0 PASS.
- python devscripts/check-reference-coverage.py: exit 0, 31/31 consumed.
- python devscripts/evidence-watch.py list --json: zero processes, no diagnostics.
- Existing gen1383 run 20261218_045002 11/11 plus gen1372 77/77 Gate 1, human Gate 2 failed/open. These are historical evidence, not new runs.
- Build: not requested; no source edits. Runtime, deployment and human acceptance: not performed.
- Limitations: broad feature discovery plus selected actual owner traces; not exhaustive implementation proof. Unknown statuses require targeted follow-up. No coverage percentage inferred.

