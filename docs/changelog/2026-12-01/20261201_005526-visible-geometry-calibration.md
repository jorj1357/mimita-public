# Visible graph geometry calibration experiment

- Recorded: 2026-12-01T00:55:26Z
- Status: Python GUI experiment implemented and run; calibration passed on known controls. This is not evidence that rewrite rules generate physical space.
- Request: “can we make an experiment right now that i can see in the pthon script”
- Issue: `issue-175bbdf65d06`; linked context: `ctx-96cb29f6e821`.

## Changed files

- `devscripts/emergence-toy.py` (modified; control builders at 153 and 174, experiment runner at 226, formatter at 318, GUI callback/button at 879/914, CLI option at 1053): added hidden-coordinate 2D/3D lattice controls that become opaque node IDs and adjacency-only graphs before measurement; added shortest-path ball-growth dimension estimator; runs five seeds per known dimension and writes `events.jsonl` plus `summary.json`; GUI button displays estimates, interpretation, and artifact paths; CLI entry is `python devscripts/emergence-toy.py --geometry-calibration`. Before: GUI had no geometry calibration experiment. After: one button runs it and opens the recorded results.
- `docs/specs/simulation/relational-universe-emergence.md` (modified; local-rule explanation begins at 187; decision log at 698): added a plain-language explanation of local graph rewrite rules and distinguished a calibrated geometry measurement from rule-generated emergence. Before: no plain-language starter explanation or scoped authorization for this experiment. After: explainer and experiment-specific authorization are present; other gates remain draft/unapproved. Existing user-pasted notes above the spec were preserved.
- `docs/issues/capability/20261201-show-graph-only-2d-versus-3d-geometry-calibratio-issue-175bbdf65d06.md` (new): records the exact request, acceptance, run proof expectation, and linked user context. No prior file existed.
- `docs/changelog/2026-12-01/20261201_005526-visible-geometry-calibration.md` (new): this record. No prior file existed.

## Results and evidence

- The updated GUI was launched and its “Run 2D vs 3D Calibration” button was pressed. The visible result window reported `CALIBRATED`.
- Five 2D controls (400 nodes, 800 connections each): mean estimate 1.709, absolute error 0.291, across-seed spread 0.000.
- Five 3D controls (8,000 nodes, 24,000 connections each): mean estimate 2.470, absolute error 0.530, across-seed spread 0.000. Difference between means: 0.761.
- The visible explanation states the estimator receives node IDs and connections only, and that calibration does not prove rewrite rules create 3D space.
- GUI run journal: `.dev/emergence-toy/runs/geometry-calibration-2026-12-01T00-55-26.447236Z/events.jsonl`; machine-readable summary is beside it. The summary decision is `calibrated`.
- No automated test suite or game build was run; this Python experiment itself was run from the CLI and the GUI, with its result and journal inspected.
- `git diff --check` on the spec surfaced trailing whitespace in the pre-existing user-pasted notes at the top. Those notes were left unchanged. The Python edit had no diff-check errors (Git noted line-ending conversion).
