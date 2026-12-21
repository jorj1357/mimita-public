# Server join live verification

- Owner `server-join-handoff`
- Issue `issue-84b3d602c5ba`
- Rule `R-NET-JOIN-STARTUP-01`
- Status direct join and GUI preset regression passed

## Decision record

The direct connection passed while the community preset launch stalled. A
direct-only regression would miss the GUI journal dependency. The existing
targeted dev-loop command path can exercise the same preset launch function
without creating another launcher. Compare the GUI launch journal fields and
local gameplay readiness after the corrected build is published. The related
GUI source decision is tracked by the owner of the pending correction.

## Verification

- Generation 1437 published after 465 compiled and 326 reused objects. The
  postmortem is embedded in `.dev/build-timings/game-dll-20261220T211833318041Z-bf5bf7.json`.
- Visible isolated run `20261220_220710` passed server readiness, map receipt,
  spawn assignment, client acceptance, map readiness, spawn and snapshot
  application. The pinned EXE SHA-256 was
  `8a0293611889bc1e34e0a5418c0ccf9b00a3b4c402efdb6e255d2278e8c58f9d`.
  The run manifest and journals are under `logs/2026-12-20/20261220_220710`.
- Run `20261220_221054` exercised `server_start_preset vehicle_match_1` through
  the GUI launch function. The launch event had empty journal paths and
  server instance ID. The server reported local gameplay readiness, but the
  GUI reported `network.gui-server.startup-stalled` after 20,003 ms. The
  client journal is under `logs/2026-12-20/20261220_221054/client-01`.
- The sandbox rejected the dev-loop taskkill cleanup command. A subsequent
  process check found all three test-owned processes exited. No human process
  was stopped. The coordinator endpoint was restricted to loopback for this test.
- Generation 1439 published in attempt `483f36`. The postmortem reports 3
  compiled and 788 reused objects. The GUI source snapshot matched the corrected
  source SHA-256 `9146c0301dfd965fd2a8ded197b5cb0f7f8d879fcf693af184aad6dee9a2a06f`.
- Visible run `20261220_225048` invoked the GUI preset launch. Its server
  journal and instance ID were populated. The GUI reported ready, the client
  joined the new endpoint and applied spawn and snapshot, and the server
  received map readiness and assigned spawn. Both processes remained alive
  10 seconds later with no crash or rejection. Journals are under
  `logs/2026-12-20/20261220_225048/client-01` and `server-gui-170943805`.
- The sandbox again rejected taskkill. A process check confirmed all owned
  processes had exited after the test shell ended.
