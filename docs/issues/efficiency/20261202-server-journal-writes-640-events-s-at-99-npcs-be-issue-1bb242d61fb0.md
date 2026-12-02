# issue-1bb242d61fb0: Server journal writes ~640 events/s at 99 NPCs because per-actor 1 Hz probes scale with actor count

## Human report (verbatim, immutable)

> Measured while validating the jugger_horde 60 Hz work: server journal for run 20261202_132627 held 96,088 lines in about 2.5 minutes (about 640 events/s, a 100 MB rotated events file). Top emitters were npc.slope-probe 14,159, weapon.contact.shape 13,382, npc.movement-metric 13,085, npc.nav.result 8,839, npc.collision.fall-sample 8,815. Each of those is rate-limited per actor at 1 Hz, so 99 actors produce ~99 events/s per family.

