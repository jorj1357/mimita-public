# issue-55883d1dde58: Map Editor Play Test host crashes after second client disappears and peer timeout

## Human report (verbatim, immutable)

> Observed during item two-client verification on 2026-12-31: client-01 host Play Test process 25908 crashed with ACCESS_VIOLATION (0xc0000005) at 22:13:50Z after second client 27220 stopped logging at 22:13:47.888Z; host recorded network.server.timeout.stale for player 2 at 22:13:50.486Z and process.crash at 22:13:51.133Z.


## Agent suggestion

### 2026-12-31T22:21:32.664Z — creator-authoring

Additional resource and follow-up note: after the intermittent host crash in run 20261231_221110, the clean two-client verification run 20261231_221620 opened the saved project v3 with mapeditor open, used the real GUI Play Test button (mapeditor_playtest_button), joined client-02 to 127.0.0.1:1357, passed 4/4 operator steps (report docs/evidence/item-beacon/20261231-221620-two-client-operator.json), and was stopped cleanly within ~36s of join without crash. This makes the crash timing-dependent; a long-idle + second-client termination replay is needed to isolate the server-thread std::string fault.

## Agent suggestion

### 2027-01-01T00:28:13.776Z — game-authoring

Crash investigation 2026-12-31/2027-01-01: crash report stack is ACCESS_VIOLATION in std::string::assign / _M_replace reached from the server-policy thread frames (GetMimitaGameServerV1+0x3f86/+0x4575, GetMimitaGameServerPolicyV1+0x13fe0/146a1/14863) about 0.65s after network.server.timeout.stale for player 2 (22:13:50.486Z) and before reconnect grace expiry. Source audit: stale transition is owned by MimitaNet::handleClientTimeout (src/network/server-packet-chat.cpp) which emits peer.health/timeout.stale, prints SERVER STALE with p.name.c_str(), freezes the peer, and keeps the slot; next ticks skip simulation for connectionStale but still run Luau/snapshot/gamemode phases. Replay attempt run 20270101_002626 on generation 1779 (profile rpg-grasslands, project creator_item_beacon_proof_v3 opened, host Play Test started, client-02 joined 127.0.0.1:1357, then client-02 process killed) kept host alive through an 18s observation window; no stale/crash events observed before the window ended, so not reproduced. Needed: longer idle+disconnect soak with symbolicated minidump (dmp retained at logs/2026-12-31/20261231_221110/crashes/crash-2026-12-31_17-13-50-25908.dmp) and exact reconnect/stale timing; hypothesis is a null/foreign string pointer in a post-stale server phase, not the timeout emit itself. Issue stays open.

## Agent suggestion

### 2027-01-01T00:44:21.289Z — game-authoring

Additional replay 20270101_002626 on generation 1779 (host Play Test project creator_item_beacon_proof_v3, client-02 joined 127.0.0.1:1357 then process killed) kept host alive through 18s window with no crash; crash remains timing-dependent/open, minidump retained, source audit recorded in issue discussion.
