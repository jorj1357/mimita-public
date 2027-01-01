# issue-82831e7535e5: AI game-operation autonomy roadmap

## Human report (verbatim, immutable)

> I want AI agents to be able to do practically everything I can do inside MiMITA, independently, and prove what actually happened.
> 
> I also want to keep watching the agent's live client through the dev-loop viewer.


## Research finding (implementation)

### 2026-12-31T18:14:49.005Z — autonomy-research

Finding: `finding-de161f4449a9` (pass)

First slice delivered: evidence packets (issue-e69e3db5d882), bounded operator (issue-d5ea6b6b7baf), read-only dashboard evidence strip with Open run/image/clip, and sampled-framebuffer MP4 clips. Plan and limits recorded in docs/handoffs/2026-12-31-ai-game-operation-plan.md. Positive proof run 20261231_180945 gen1752; run remains online for user live view. Hosted-client transition failure recorded on issue-f0b932e4c206.

Data: {
  "generation": 1752,
  "path": "docs/handoffs/2026-12-31-ai-game-operation-plan.md",
  "result": "pass",
  "run_id": "20261231_180945"
}

## Agent suggestion

### 2026-12-31T19:54:07.004Z — creator-capability-audit

Audit in docs/handoffs/2026-12-31-creator-capability-audit.md links autonomous editor and play-test coverage to the creator workflow. Extend declared operator steps and evidence for object inspection, script edits, map load, NPC spacing and observed outcomes. Reuse the existing viewer and preserve per-run identity.
