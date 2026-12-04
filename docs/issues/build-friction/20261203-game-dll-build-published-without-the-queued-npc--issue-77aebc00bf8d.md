# issue-77aebc00bf8d: Game-DLL build published without the queued NPC build note; why_missing=true

## Human report (verbatim, immutable)

> why_missing: true, why: empty, notes did not include note_id 71e77376a63d


## Agent suggestion

### 2026-12-03T22:10:48.949Z — build-explainability

Attempt `game-dll-20261203T220042478746Z-32b4cd` / `build-request-360aa6576506` completed successfully and published generation 1007 in 70.512s with `postmortem.why_missing=true`, empty `why`, and no note IDs. It was a cache-repair/zero-source attempt, not a no-op: `src/npc/recast-navigation.cpp` was invalidated for missing/invalid depfile and compiled. This is another direct instance of the missing build-why contract; please reconcile the queued note with this exact attempt and preserve the distinction that no source paths changed. No build was triggered by this observer.
