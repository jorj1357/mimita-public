# issue-c318afb992d4: Server config reload fans out to 14 per-tick pollers and polls RoleMovementCache twice

## Human report (verbatim, immutable)

> measured config_avg_ms 5.6-12 ms per outer loop at 0 actors (run 20261202_071341)

