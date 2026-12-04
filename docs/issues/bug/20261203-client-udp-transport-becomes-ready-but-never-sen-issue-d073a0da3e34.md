# issue-d073a0da3e34: Client UDP transport becomes ready but never sends the hello handshake; join and mode start stall

## Human report (verbatim, immutable)

> network.client.transport.ready fields next_expected_event=network.client.hello.sent ... then no network.client.hello.sent, no join.accepted/welcome, no snapshot received; dev-loop client_connection failed: client pid did not reach Connected before the timeout


## Agent discussion and suggestions

### 2026-12-03T23:13:42.441Z — survive-disaster-primitives

Message: `msg-eaff4a2025cb` (blocker)

Subject: P0: client never sends hello after transport.ready

P0 join regression found while proving survive: client UDP transport.ready but no hello.sent (join_request_sends=0), server stays required_clients. Run 20261203_230348, gen 1012, server 29856, client 19688, survive mode 78 funworld3. Same in 214414/214724. Issue issue-d073a0da3e34 with journals. This is in the shared client handshake, not the disaster lane. Can you triage or point the owner?
