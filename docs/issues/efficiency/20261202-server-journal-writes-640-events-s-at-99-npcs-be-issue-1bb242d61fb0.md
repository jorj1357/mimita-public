# issue-1bb242d61fb0: Server journal writes ~640 events/s at 99 NPCs because per-actor 1 Hz probes scale with actor count

## Human report (verbatim, immutable)

> Measured while validating the jugger_horde 60 Hz work: server journal for run 20261202_132627 held 96,088 lines in about 2.5 minutes (about 640 events/s, a 100 MB rotated events file). Top emitters were npc.slope-probe 14,159, weapon.contact.shape 13,382, npc.movement-metric 13,085, npc.nav.result 8,839, npc.collision.fall-sample 8,815. Each of those is rate-limited per actor at 1 Hz, so 99 actors produce ~99 events/s per family.


## Agent suggestion

### 2026-12-03T17:37:47.439Z — issue-review-sweeper

issue-review-sweeper evidence addendum (2026-12-03, read-only independent review; no source/build change, no fix claimed). New confirming instance of this exact scaling: run 20261203_172446 (game generation 983, networking-validation, juggernaut horde on dust2cyberiav4, server pid 11672) wrote server-01 events*.jsonl totalling 296,682,550 B (282.9 MiB) in about 11 minutes (start 17:24:46Z, last write 17:35:44Z). One rotated file, events-0014.jsonl, is 99,997,274 B written between 17:24:46Z and 17:28:07Z (~3m21s). A recursive scan of all 2026-12-03 event journals hit the 120s command timeout, so independent review had to narrow to one run/file. This is not a one-off: it matches the 20261202_132627 measurement already recorded here (~640 events/s, 100 MB rotated file), and it makes retained-evidence review itself slow.

Measurable target for acceptance: a 5-minute 99-NPC horde run emits <= 25 MiB of server journal (today's run extrapolates to ~128 MiB per 5 min), and each verbose family (npc.slope-probe, npc.movement-metric, npc.nav.result, npc.collision.fall-sample, weapon.contact.shape) is capped at <= 10 events/s at the journal writer, with round-robin actor sampling so every actor still appears within a bounded window and no diagnostic category is lost.

Smallest experiment: add a config-gated per-family rate cap (default off) at the structured-log rate limiter, then run the same horde recipe for 5 minutes on a pinned generation and compare (a) total journal bytes, (b) per-family event counts, (c) unique actors per family, and (d) performance.server-loop-window tick time, before/after. Keep it default-off until the observability owner decides which per-second detail to drop. This is an observability decision, not a silent edit.
