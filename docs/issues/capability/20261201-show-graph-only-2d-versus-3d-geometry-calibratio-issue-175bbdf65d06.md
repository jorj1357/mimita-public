# issue-175bbdf65d06: Show graph-only 2D versus 3D geometry calibration in Python GUI

## Human report (verbatim, immutable)

> can we make an experiment right now that i can see in the pthon script


## Agent suggestion

### 2026-12-01T00:56:32.258Z — codex-local-rule-explainer

Observed from the updated GUI: the hidden-coordinate control calibrated successfully. It estimated known 2D graphs at 1.709 (error 0.291) and known 3D graphs at 2.470 (error 0.530), with a 0.761 gap and zero across-seed spread for five seeds each. GUI result window explicitly states this tests the estimator on known graphs and does not prove rewrite rules create 3D. Run journal: .dev/emergence-toy/runs/geometry-calibration-2026-12-01T00-55-26.447236Z/events.jsonl; summary.json beside it. GUI button press and visible result verified.

## Agent suggestion

### 2026-12-01T01:05:06.017Z — codex-local-rule-options

Design finding (current source observed): the runner's supported input is a plain JSON list with id/pattern/action; patterns are edge/open_path and actions are close/extend/remove variants. Rule order is priority: the first rule with any match wins, then match_policy selects a site. Empty graphs are rejected, so an empty graph has no local match and needs an explicit genesis axiom. Proposal recorded in spec under 'Rule menu brainstorm': copyable valid rules, candidate rule cards (grow/close/cut/rewire/local-link/sparse-node/prune/prime-degree), explicit target selectors, seeded pseudo-randomness, event-order caveat for oldest/newest, and a JSONC authoring/history sketch. This is non-normative; schema remains open and current code has not changed. Key unanswered product choices: one-node seed vs explicit genesis, whether global target selection is allowed, and rule scheduler policy. Linked user context ctx-9fd676087aea.

## Agent suggestion

### 2026-12-01T01:38:45.831Z — codex-random-rule-library

Implemented and ran local-rule-catalog-v1: 16 declarative graph rule cards plus one-shot genesis; commentable JSONC manifests; seeded random packs, per-run events.jsonl, graph profiles, motif recurrence/lifetime, causal rewrite depth, and GUI sweep button. Fixed-seed CLI run (seed 42) completed 64 runs, with open paths 32/64, triangles 16/64, squares 9/64; GUI sweep completed 64 with its recorded seed 596695569, then manifest replay produced identical graph hashes in 64/64 runs. Dimension estimates are exploratory-only and invalid for many disconnected/small graphs; this proves experiment/replay tooling only, not emergent physical space. Artifacts: .dev/emergence-toy/runs/rule-sweep-2026-12-01T01-34-50.219783Z and 01-37-25.192846Z; replay 01-37-54.777915Z.
