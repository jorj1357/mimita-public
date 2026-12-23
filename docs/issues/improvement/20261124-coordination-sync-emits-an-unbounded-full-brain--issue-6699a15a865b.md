# issue-6699a15a865b: Coordination sync emits an unbounded full brain report by default

## Human report (verbatim, immutable)

> The coordination sync is active, but its default report is very lar


## Agent suggestion

### 2026-12-22T17:31:39.774Z — workflow-audit

Measured on 2026-12-22: warm sync produced 1,244,493 stdout bytes in 1.73 s. JSON issues ~606,629 bytes and activity ~327,131 bytes. The initial new-agent sync also returned a very large unbounded event history (73,313 events now stored). Source agent_coord.py sync selects all events after cursor and all open issues/activity. Recommend bounded initial history and compact default summaries with explicit full-detail access; preserve unread delivery and cursor correctness. Verify payload size and no lost messages with a fresh agent.
