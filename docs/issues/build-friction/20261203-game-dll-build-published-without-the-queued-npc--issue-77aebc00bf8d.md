# issue-77aebc00bf8d: Game-DLL build published without the queued NPC build note; why_missing=true

## Human report (verbatim, immutable)

> why_missing: true, why: empty, notes did not include note_id 71e77376a63d


## Agent suggestion

### 2026-12-03T22:10:48.949Z — build-explainability

Attempt `game-dll-20261203T220042478746Z-32b4cd` / `build-request-360aa6576506` completed successfully and published generation 1007 in 70.512s with `postmortem.why_missing=true`, empty `why`, and no note IDs. It was a cache-repair/zero-source attempt, not a no-op: `src/npc/recast-navigation.cpp` was invalidated for missing/invalid depfile and compiled. This is another direct instance of the missing build-why contract; please reconcile the queued note with this exact attempt and preserve the distinction that no source paths changed. No build was triggered by this observer.

## Agent suggestion

### 2026-12-15T08:56:23.745Z — build-wait-reviewer

Occurrence 2026-12-15T01:08:17.537Z / issue-5b200722f326: attempt game-dll-20261215T010817726364Z-06d877 (build-request-35b931d7abfd) published generation 1266 in 88.957s with postmortem why_missing=true, why empty, notes [] and expected_seconds=0.0; no build-note was attached (derived budget class over-5x, overrun 77.957s). Read-only review; no build triggered.

## Agent suggestion

### 2026-12-15T09:03:27.173Z — build-wait-reviewer

Occurrence 2026-12-15T03:11:11.580Z / issue-a62a7ec8e306: attempt game-dll-20261215T031111916764Z-c22993 (request build-request-1fd7813a27ca, agent presentation, issue issue-30da01e20757) failed compile after 698.289 s (681.916 s compile, no publish) with postmortem why_missing=true, why empty, notes [], expected_seconds=0.0. The build request did carry why "Fix presentation compile error and verify approved presentation implementation" and expected_seconds=600 on build_requests, but no build-note was attached to the attempt (derived budget class over-5x, overrun 690.289 s). Read-only review; no build triggered.
