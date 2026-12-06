# Evaluate a linked knowledge index

## Decision proposal

A generated linked index is likely useful if it reduces rediscovery while
keeping the source facts in existing Markdown, code, and tests. A separate,
manually maintained wiki database would add sync work and stale copies.

## Staged approach

1. Add a bounded related-knowledge section to `agent-coord issue brief
   --prompt`: exact linked IDs first, then matches from the router and
   repository search across specs, regressions, tests, code owners, features,
   and changelogs. Explain why each item matched.
2. Measure search effort, time to first correct change, first-attempt success,
   and duplicate issue/regression rate on a small sample.
3. If useful, generate a static Markdown/JSON index from canonical metadata and
   validate its links. Add semantic ranking only if exact links and text search
   still miss useful records.

The proposal is appended to `issue-4023ec6d0092`. No wiki implementation or
search behavior changed in this session.
