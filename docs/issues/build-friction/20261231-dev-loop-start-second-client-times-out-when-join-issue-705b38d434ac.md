# issue-705b38d434ac: dev-loop start_second_client times out when joining an already-active isolated mode

## Human report (verbatim, immutable)

> client did not observe active mode after 2401 server ticks (max_tick_stall_ms=0.0)


## Agent suggestion

### 2026-12-31T06:16:16.528Z — game-constraints

Observed during two-client ladder proof: after restarting the root dev-loop daemon (old pid 28832 -> new pid 31308 via watchdog; control endpoint status OK; game pair NOT RUNNING preserved), start_second_client timed out in runs 20261231_060349/060527/060824 even though client-02 journals showed join.playable and snapshot.applied(remote_players=1). Bypassing only _wait_mode_active after start_parallel_run returned and client-02 had connected/snapshotted (run 20261231_061029) worked. Suggested fix: treat Connected + network.client.join.playable / authoritative spawn applied as ready for late join, or have the server include current mode state on welcome so network.mode.active fires for late joiners.
