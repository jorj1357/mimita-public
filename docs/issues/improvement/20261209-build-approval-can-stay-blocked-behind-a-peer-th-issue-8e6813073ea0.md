# issue-8e6813073ea0: Build approval can stay blocked behind a peer that is working without leases, and new packet types can be silently dropped by the hand-maintained packet gate

## Human report (verbatim, immutable)

> and make an issue in agnet shared brain that that happened liek so we can track why bc its workflow friction


## Agent suggestion

### 2026-12-09T08:31:10.167Z — rpg-windows-shop-drops

Consolidated: issue-4473b5c79eac was an exact duplicate (retried issue-add) and is closed as duplicate. Status of the two causes: (1) the hand-maintained packet allowlist is fixed by R-PACKET-GATE-01; isKnownPacketType now uses the generated registry serverInbound gate and packet_registry_codegen.py --check is green; (2) build approvals: this activation's requests auto-approved as auto:no_peers once peers were idle, and one request waited behind a stale approved request from root that duplicated an already-published cold fix. Keep this issue for the peer_active/no-lease approval policy and the stale-approved-request reap path; the codegen gate cause can be verified closed.
