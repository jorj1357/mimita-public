# issue-e69e3db5d882: Bounded evidence packets and causal windows for agent actions

## Human report (verbatim, immutable)

> A button click should correlate pointer input, widget identity, owner event, state change and a screenshot.


## Research finding (test)

### 2026-12-31T18:13:44.558Z — autonomy-research

Finding: `finding-9efef22a81f7` (pass)

Evidence packet v1 implemented and unit-tested; real run 20261231_180945 has 10 evidenced steps and move displacement 29.3098 m ticks 1095-1184; run 20261231_012402 marks missing widget failed at delivered/target_missing while successful Luau click remains evidenced.

Data: {
  "collected_utc": "2026-12-31T18:13:44.446Z",
  "commit": "ae44e9a2d99e1d50b21fea72fbeffd61cbea6bb7",
  "dirty": false,
  "file_sha256": "a38470efb25f82ad01717788869376a0784b048124e661e35fd9cc9c865c9ea7",
  "generation": 1752,
  "path": "logs/2026-12-31/20261231_180945/evidence/operator.json",
  "result": "pass",
  "run_id": "20261231_180945"
}
