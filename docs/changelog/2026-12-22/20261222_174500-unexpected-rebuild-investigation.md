# Investigate unexpected rebuilds

- Task ID: rebuild-investigation
- Session ID: codex-rebuild-investigation-20261222
- Owner: rebuild-investigation
- Issue: issue-196c3045b4cb
- Status: investigation complete, cache attribution remains open

## Decision record

- Problem and evidence. Generation 1478 compiled 130 of 792 units with no
  reported changed paths after generation 1476 was stopped. Both attempts
  recorded generic header input identity mismatches.
- Options. Quarantining the whole cache forces a cold rebuild. Splitting one
  header alone cannot explain identity misses without a named changed header.
- Chosen option. Preserve the cache and investigate the exact identity misses
  and interrupted-build reuse before changing invalidation rules.
- Why. The current evidence cannot establish whether the misses came from a
  changed header, absent metadata or an object written during interruption.
- Falsifiable check. On a pinned snapshot, classify each stale object and
  show the responsible header or missing metadata. Repeating the unchanged
  build should reuse all valid objects.
- Decision log. [Header hygiene](../../architecture/headers/header-hygiene.md)
  and [preflight](../../specs/dev-loop/build-preflight-and-admission.md) define
  the existing dependency and fan-out rules.

## Evidence

- Generation 1437 compiled 465 of 790 units. Its changed-header report named
  two headers but attributed zero dependents to each. The record cannot
  explain the entire compile set.
- Generation 1476, attempt `game-dll-20261222T035927319612Z-383bb5`,
  stopped on human request after 125 compiles. Generation 1478, attempt
  `game-dll-20261222T043523276301Z-b85f31`, compiled 130 and skipped 662.
- Generation 1492 compiled 3 and skipped 789 in 32.083 s. The current
  manifest check found 791 valid object identities and one missing object.
- The historical whole-cache quarantine in issue-f9cc49c2ea26 forced 651
  translation units for a 98-unit NPC header closure.
- No game build was started and no compiler input or cache was changed.
