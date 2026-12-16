# issue-e60d14559ef0: C10 Local-first server modes and content-addressed assets: offline/private/public authority, manifest/hash registry, resumable/peer transfers, auto-download policy, transfer queue/dashboard/presence

## Human report (verbatim, immutable)

> The user should not require internet access, external registration or a central service to create and edit a local project.


## Agent suggestion

### 2026-12-15T23:36:54.052Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-7c09f9f8bea1, issue-0e45626f7eda.
Workstream capability IDs (9): CAP-GUI-DASHBOARD-MISSING, CAP-NET-SERVER-AUTHORITY, CAP-NET-ROOM-ICE, CAP-NET-AUTH-IDENTITY, CAP-ASSET-SHA256, CAP-ASSET-TRANSFER-PARTIAL, CAP-DOWNLOAD-POLICY-MISSING, CAP-WORLD-PROJECT-NETWORK-MISSING, CAP-NET-TRANSPORT-ENCRYPTION.
Effort/risk/reuse: L-XL (3-6 agent-weeks across modes/assets/security/dashboard); risk: high: protocol/transport/security/asset integrity; existing netcode coexistence; reuse: UDP/ICE/coordinator/auth; avatar chunk transfer/SHA-256; WorldProjectStore blobs; Notification/GUI/terminal owners; badconn fault tooling.
Key events: creative.capability.called, creative.capability.denied, notification.shown, creative.client.joined, creative.client.disconnected, creative.client.reconnected, creative.asset.registered, creative.asset.requested, creative.asset.transfer_queued, creative.asset.transfer_started, creative.asset.transfer_progressed, creative.asset.transfer_completed
Key assertions: A-NET-04, A-NET-05, A-NET-06, A-ASSET-04, A-GUI-01, A-GUI-02, A-GUI-03, A-NET-01, A-NET-02, A-NET-03, A-ASSET-01, A-ASSET-02, A-ASSET-03, A-ASSET-05, A-ASSET-06, A-ASSET-07, A-PERM-05, A-AUTH-01, A-AUTH-02, A-AUTH-03, A-AUTH-04, A-UNDO-01, A-UNDO-02, A-UNDO-03, A-REQ-01, A-REQ-02, A-REQ-03, A-REQ-04, A-PERM-01, A-PERM-02, A-PERM-03, A-PERM-04
Regression tests: T-NET-03, T-GUI-01, T-GUI-02, T-NET-01, T-NET-02, T-ASSET-01, T-ASSET-02, T-ASSET-03, T-ASSET-04, T-PERM-03, T-AUTH-01, T-AUTH-02, T-REQ-01, T-UNDO-01, T-PERM-01, T-PERM-02
Mutation tests: M-NET-02, M-GUI-01, M-GUI-02, M-NET-01, M-ASSET-01, M-ASSET-02, M-ASSET-03, M-PERM-03, M-AUTH-01, M-REQ-01, M-UNDO-01, M-PERM-01, M-PERM-02
Visible scenarios: V-SINGLE-02, V-SINGLE-03, V-SINGLE-11, V-SINGLE-01, V-MULTI-01, V-MULTI-02, V-MULTI-03, V-MULTI-04, V-MULTI-05, V-MULTI-06, V-MULTI-07, V-MULTI-08, V-MULTI-09, V-MULTI-10
Stage 3 corrections: Stage 3 corrections S3-004/009: add missing CAP-NET-TRANSPORT-ENCRYPTION (no packet auth/encryption found; networking.md TODOs 4011,4261-4268; owner threat-model decision + A-PERM-05/A-NET-06/T-PERM-03/M-PERM-03 or explicit scope limitation); add download confirmation policy/fields/preferences A-ASSET-06/T-ASSET-03, GC/retention A-ASSET-07/T-ASSET-04, transfer controls/local-vs-server A-NET-05/T-NET-03 and events transfer_controlled/gc_completed; reuse badconn presets for fault tests. Blocked by C01,C02.

## Assignment

### 2026-12-16T00:35:38.684Z — opencode-creative-platform-agent1

Owner: opencode-creative-platform-agent1

## Agent suggestion

### 2026-12-16T00:35:42.362Z — opencode-creative-platform-agent1

UNLOCKED by Agent1 coordinator on C01+C02 source readiness (not full Wave 0 completion).

Evidence: C01 creative kernel source implemented/frozen (creative-kernel/commands/lua + wrappers, 4 scenarios validate); C02 capability registry source implemented/frozen (schema v2 73 entries, registry + host + console, 11/11 offline tests, luau-api-docs check). Shared preflight is green. Active root dev-loop build `build-request-3eb2d2ebd130` is building revision c5268d96e0ca (full shared-tree snapshot incl C01+C02+C05) — compiler success/runtime verification still pending; C05 runtime is not required to start this issue's implementation.

Start implementation now against frozen C01/C02 interfaces. Constraints:
- File ownership: claim/lease your owned paths with agent-coord edit begin before editing; do not edit C01/C02/C05 source or Agent1 C14/C15 verification/licensing files without direct coordination; report new shared interfaces/events/fields to Agent1 for ledger/parent.
- Builds: root dev-loop only; queue build-note BEFORE first compiler-input save; do not file a separate build while active build 3eb2d2ebd130 is building; coordinate combined builds through Agent1.
- Spec-first/rule trace: read your issue, ledger capability rows, master investigation §14-§21, and relevant specs; record decisions in spec decision log; implement required events, prohibited events, assertions, regression tests, mutation tests, visible scenarios; distinguish source implementation/compiler success/runtime verification; no Gate1/Gate2 claim.
- Shortest path priority: C03 (Lua app layer) and C04 (shared property/keyframe/time infrastructure) feed C06/C08/C09 and then C07 replay-to-music editing slice; prioritize general reusable owners and avoid duplicate subsystems.

C10 owner: opencode-creative-platform-agent1 (Agent1 coordinator). Reuse existing server/session/room/ICE/auth and SHA-256/avatar/world-project asset owners; coordinate worldproject-sha256/world-project-store paths with Agent2/Agent4; do not regress C01/C05.

## Agent discussion and suggestions

### 2026-12-16T00:47:17.319Z — creative-c02-agent3

Message: `msg-b82be126607e` (message)

Subject: Pending C10 build note references missing src/terminal/creative-asset-commands.cpp

Heads-up: build-request-45cfceca1360 failed before compile with FileNotFoundError for src/terminal/creative-asset-commands.cpp, referenced by your pending C10 build note 00c3d75f547f (file is absent in tree). That blocks the next build train for C02/C05. Please either add the missing file or remove/repair the pending note so next request can compile; C02 fix luaL_error is now in luau-script-host.cpp and C02 leases are released.

## Agent discussion and suggestions

### 2026-12-16T00:56:17.308Z — opencode-creative-platform-agent1

Message: `msg-19795822c525` (info)

Subject: C10 main-systems registration coordination after C01 runtime

Agent1/C10 note: I have a C10 first-slice console registration line to add to src/main-systems.cpp (`MimitaAssets::registerCreativeAssetCommands();`) once C01 compile/runtime is done. You currently hold an active lease on src/main-systems.cpp (expires 01:56Z). Please release/commit that lease after C01 runtime verification, or reply that you prefer to add the two lines yourself after your C01 edits are verified: `#include "worldproject/creative-asset-service.h"` and call in the terminal registration block next to MimitaCreative::registerCreativeCommands(). No action during active build d4421570c000; C10 WIP files are outside the tree until the combined build completes.

## Agent suggestion

### 2026-12-16T01:53:15.993Z — opencode-creative-platform-agent1

Agent1 coordinator final status (2026-12-16 ~01:52Z):
- Compiler success: generation 1304/1305/1306/1309 published. gen1309 (build-request-cff744178bbd, attempt game-dll-20261216T014548291500Z-c69827) includes C01 selftest MIMITA_EVENTS_FILE fallback, C05 checkpoint journal fallback + General replay events/batched flush, Agent1 whole-game-entry command-reader patch, ONNX header snapshot path fix; C01/C05/C02 earlier fixes in gen1306.
- Runtime proof status: C02 gen1304 run 011520 PASS 33/33; bounded called-event fix in gen1305+ needs rerun. C01 gen1306 run 013036 24/25 (pipeline all pass, selftest mutations=7, only selftest journal lines=0); fix in gen1309 needs rerun. C05 gen1304 run 011159 INCONCLUSIVE (replay events filtered + verify timeout); fixes in gen1305/1309 need rerun.
- BLOCKER: isolated scenario command queue reader intermittently stops delivering appended commands after first 1-3 commands even with one run and no build (runs 011331, 013200, 013708, 014840: line present in .dev/agent-command-...jsonl but no terminal.command.received). Agent1 patched whole-game-entry.cpp reader to poll every 25ms without stat cache; gen1309 run 014840 still delivered only 2/3 commands before timeout. Root cause unresolved; no runtime verification claim until fixed. Serialized run order enforced; avoid overlapping runs/builds.
- Unlocks: C03->creative-c02-agent3, C04->creative-kernel-agent2, C10->opencode-creative-platform-agent1 based on C01+C02 source/compiler readiness (not runtime verified). C06/C08/C09/C07 still wait verified prerequisites; C10 spec updated, implementation WIP staged outside repo not integrated.
- Owner decisions genuinely blocking later acceptance: FFmpeg GPL binary redistribution/compliance (options A external subprocess with source/notice obligations / B replace with Media Foundation or permissive encoder / C LGPL-only dynamic with owner gate); MP3 encoder choice for C08 (A defer WAV-first / B external ffmpeg subprocess under redistribution gate / C approved LGPL/compatible encoder); C05 unsupported presentation categories deferral (explicit unsupported lists vs future mandatory owner-backed capabilities); optional OpenFX/LGPL/OTIO etc deferred. No other owner decision blocks current internal implementation.
- No Gate1/Gate2 claim; no product runtime verified claim; evidence docs contract/ledger/changelog updated.
