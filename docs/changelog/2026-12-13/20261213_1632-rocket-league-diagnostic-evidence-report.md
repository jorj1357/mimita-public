# Rocket League diagnostic evidence report

- Date: 2026-12-13 UTC
- Scope: read-only source/reference inventory and extraction of existing scenario definitions and historical results.
- Gameplay or config behavior changes: none.
- Temporary instrumentation: none.

## Decision

- Problem and observed evidence: the user requested a comprehensive source, reference, and live-operation diagnostic report. The checkout had a pinned RocketSim reference and a large existing parity audit; live status showed a visible `rl_arena` run and an unrelated shared DLL build at 98.86% CPU / 3729.3 MB. The live run ended before journal inspection.
- Options considered: (1) run new experiments immediately, rejected because the shared build was active under near-total CPU pressure and the published runtime was stale; (2) add instrumentation, rejected because the user asked to keep gameplay unchanged and did not authorize instrumentation changes; (3) export source facts, existing exact scenario definitions, historical baseline verdicts, reference comparison and explicit evidence gaps, chosen because it preserves the requested scope without fabricating measurements.
- Chosen option: create `rl-diagnostics.json`, `rl-tests.json`, and `rl-reference-comparison.json` with static and historical data; label every unrun experiment and unavailable operation-level observation.
- Falsifiable check: all three files parse as JSON; every scenario listed in the suite is included in `rl-tests.json`; every experimental measurement not actually observed is null/NOT RUN.

## Evidence

- RocketSim revision: `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`.
- Candidate regression baseline is dated 2026-12-06, generation 1092; it is explicitly marked historical.
- Current requested 13-experiment matrix was not run. No current operation-level measurements or trajectory comparisons are claimed.
- Canonical journal paths from the live run are listed in `rl-diagnostics.json`; historical logs cited by the audit were absent from the checkout.

## Validation

- `python -c "import json; [json.load(open(p, encoding='utf-8')) for p in ['rl-diagnostics.json','rl-tests.json','rl-reference-comparison.json']]"`
- Outcome: passed.
