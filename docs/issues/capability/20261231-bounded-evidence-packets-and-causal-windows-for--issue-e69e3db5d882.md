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

## User context

### 2026-12-31T20:02:50.714Z — game-authoring

<!-- user-context:ctx-1048a126bcd1 -->
Context: `ctx-1048a126bcd1`
Source reference: `ses_d363eccdeffebBw5jxUQ0TaUWl:msg_2cdaf7efb001d4Q5UqfdZ6vsSu`

```text
Continue the existing game-authoring and AI-operation plans. Integrate the proven primitive actor capabilities with the bounded autonomous operator. Demonstrate a playable character built from editable Parts, inspectable in Explorer, with an attached Luau animation script. Have the AI create, edit, play-test, save and reopen it through actual game interactions. Reuse existing systems, fix confirmed failures, and verify two-client replication. Provide synchronized screenshots, events and a short recording through dev-loop. Continue using the existing issues and document remaining limitations.
```

## Agent suggestion

### 2026-12-31T22:20:52.922Z — game-authoring

Evidence packets now read rotated events-*.jsonl segments before active events.jsonl with monotonic combined line and journal_line, map new Map Editor/code editor/actorfield owner events and support multi-client screenshot image lists. Unit tests 4 pass. Run 20261231_221119 packet 35/35 evidences after 100MB rotation; run 20261231_221858 two-client result complete. Proof doc docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md.
