# Map Editor collectible direction

Session work-4a67a641337d, 2026-12-27 UTC. Documentation only.
Context ctx-6372635deda0, issue issue-73e7221e5ac4.

## Decision record

Problem and evidence: the user wants map collectibles to appear on permanent
website profiles and prioritizes Lua modes. The existing achievements draft
defines account unlocks separately from world-local inventory.
Options considered:
1. Implement progression immediately. Rejected because Lua modes take priority.
2. Record the direction in the existing draft. Chosen to preserve scope and reuse.
Falsifiable check: the draft identifies Lua priority, account ownership and the
open eligibility decisions. Rollback by removing the addition below.

## Exact changes

File: docs/specs/data-saving/quests-and-achievements.md lines 238-254.
Before: no text at this location.
After, verbatim:

```markdown
### 2026-12-27 — Map Editor collectibles and Lua modes first

Decision: prioritize Lua-authored modes before the Map Editor progression
integration. Creators should eventually be able to place a sign or text object
for instructions and a collectible that grants an achievement when collected.
The confirmed achievement should appear on the player's public MiMITA profile,
subject to profile visibility settings. Link progression with levels and consider
rankings as follow-up design work.

Rationale: creators need a reusable way to reward exploration across worlds.
Use the account unlock contract above for permanent ownership; world-local RPG
items remain scoped to their world. The exact editor controls, reward eligibility
for creator worlds, XP/level mapping and ranking categories remain open. A sign
alone does not grant a reward. This decision does not authorize deployment or
change the existing Lua implementation queue.

Context `ctx-6372635deda0`; related draft `issue-73e7221e5ac4`.
```

File: docs/changelog/2026-12-27/20261227_051055-map-editor-collectible-direction.md
Before: no file. After: this session record.
Reverse: remove this new changelog and the addition above.

## Review and evidence

Reviewed docs/skills/spec-behavior-review-v1.md and
docs/skills/documentation-checker-v1.md against the existing progression,
Lua scripting and mode points specs. The draft remains unimplemented.
No code, configuration, build, runtime, website or deployment was changed or
verified. Provider, eligibility, level mapping and ranking design remain open.
