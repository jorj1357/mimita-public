# Agent 3 — `infra-evidence` handoff

Read first: `AGENTS.md`, `docs/ROUTER.md`, `docs/handoffs/2026-12-06-performance-program-master.md`, this file.

## Mission
Fix the evidence and tooling infrastructure: make the journal logger hot-reloadable, make agent-wake open a visible GUI tab, prove the journal continues past 100 MB, and keep changelog/spec validation green.

## Current state
- `src/debug/structured-log.cpp` is **resident/EXE** (owner `resident`: process-wide logging, crash handling, diagnostics sinks). The no-drop rotation fix is compiled into EXE artifact `2026-12-06T01:10:15.187977Z`; the >100 MB continuation is not yet runtime-proven.
- `issue-dbe71fdad85c`: make the logger hot over time with a crash-safe resident sink.
- `issue-2e93921ac6dd`: agent-wake should open a visible GUI tab the user can see, not the current behavior.
- `changelog.py --validate` and the Decision-record template are in place.

## Owned files
`src/debug/structured-log.*`, `src/debug/crash-handler.*`, `devscripts/**`, `docs/specs/dev-loop/**`, `docs/changelog/**`, `docs/handoffs/**`.
Do not edit `src/npc/**`, `src/render/**`, or `src/actor/**`.

## Steps
1. **Hot-reloadable logger** (`issue-dbe71fdad85c`):
   - Investigate why `structured-log.cpp` is resident; design a split: hot formatting/policy/rotation vs resident crash-safe file sink + crash handler.
   - Keep the file handle/mutex valid across a DLL unload; a failed generation must not disable logging.
   - Prove a same-PID hot swap changes logger behavior without an EXE rebuild.
2. **Agent-wake visible tab** (`issue-2e93921ac6dd`):
   - Make `devscripts/agent-wake.py --adapter opencode` create/focus a visible GUI tab labeled with the wake reason/agent/issue; record the session identity.
   - Verify one wake produces a selectable tab.
3. **Journal > 100 MB proof**: run a client/server long enough to reach the cap; confirm the journal continues (at most one rotation-failure warning) and record the run ID.
4. **Tooling**: keep `changelog.py --validate` green; optionally add a spec contradiction lint (the user asked for it separately).
5. **Proof**: runtime evidence for each item; build-only is not enough.

## Cautions
- The logger is resident/EXE: an EXE build is an owner/human seal. Coordinate before sealing.
- One build at a time; use the build note/request/approve protocol.
- Do not touch the human-owned live run `20261206_002739`.
- Don't edit other lanes' files; use `edit propose`.

## First action
Open `issue-dbe71fdad85c`, map the resident logger pieces and their owners, and write the hot/resident split design into the relevant spec before coding.

## Execution state — 2026-12-06 14:17Z (agent `infra-evidence`)

- **>100 MB proof: recorded on `issue-dbe71fdad85c`.** Run `20261206_020520`
  (EXE `2026-12-06T01:10:15.187977Z`, source 52, pids 10596/23676) sealed 44
  server + 25 client segments, 4,425,815,748 B + 2,574,101,417 B, seq
  2→2,833,392 / 2→2,023,672, no rotation-failure line. It stopped at the
  configured 7,000,000,000-byte tree cap; the last accepted client record
  carried `quota_dropped_records_before_this=25`. Cross-linked
  `issue-879697346dab`.
- **Hot/cold logger split: spec + code landed.** Owner map, contract, events,
  and Decision log are in `docs/specs/debug-logging/debug-logging.md`
  ("Hot/cold journal split — 2026-12-06"); the stale audit references were
  corrected. Resident sink samples a game-DLL `LogRotationPolicyV1` once at
  generation activation (`src/host/abi/log-capability.h`,
  `src/host/log-rotation-policy.h`, `src/host/host-runtime.cpp`,
  `src/debug/structured-log.cpp`, `src/game/host-log-bridge-module.cpp`).
  Bridge rev 1 is `segment_bytes=0` (config fallback).
- **Wake tab: implemented and tested.** `devscripts/agent-wake.py --surface tab`
  opens `opencode://new-session` with a bounded prompt; status `awaiting-send`;
  `opencode session list` reconciliation records the real session id for both
  tab and headless wakes. 15/15 focused tests pass. A real tab request
  `wake-40fba39a8ec0` was dispatched and is awaiting the human Send.
- **Builds:** game generation **1062** published from the batch; it contains the
  bridge rev 1. EXE build for the host capability is queued under approved
  `build-request-587565d33132` (expected 1200 s). Next: build bridge rev 2
  (`segment_bytes=2000000`), then prove the same-PID swap and segment sizes.
- **Not done yet:** same-PID hot-swap proof, rejected-policy proof, changelog,
  final postmortem, process/run cleanup.

### Update 14:23Z

- EXE `2026-12-06T14:16:35.666221Z` published (sha `904e74fb...`, 5 TUs, 36.9 s
  compile, no errors; presentation-DLL optional phase failure is pre-existing).
- Fresh pair `20261206_142109_01` on that EXE + gen 1062: server pid 17860,
  client pid 10420. Both journals show `log.policy.activated`
  `segment_bytes=0`, `revision=journal-policy-v1` (base case).
- Rev 2 game-DLL build `build-request-6640f7c11cc2` is approved and queued:
  bridge `segment_bytes=2000000`, `revision=journal-policy-v2`. Expect
  `game.generation.activated` and `log.policy.activated` on the same PIDs,
  then sealed segments near 2 MB.
- Wake: `wake-58ac0b180640` reconciled to `ses_db45f4237ffeAarsQxyujIbwSi` and
  is now `delivered` instead of falsely retried; tab request
  `wake-40fba39a8ec0` is still `awaiting-send`.
- Rejected-policy semantics are documented honestly: an invalid policy falls
  back to the configured cap and keeps logging; a failed **generation load**
  keeps the last-good active value.

### Final evidence — 14:30Z

- Same-PID proof complete on run `20261206_142109_01` (server 17860, client
  10420, EXE `2026-12-06T14:16:35.666221Z`):
  - gen **1063** (rev 2) `log.policy.activated {segment_bytes:2000000,
    revision:journal-policy-v2}` at 14:22:20.973Z / 14:22:21.510Z; sealed
    segments 1,996,946-1,999,705 B.
  - gen **1064** (rev 3 invalid) `log.policy.rejected {segment_bytes:1000}` and
    `log.policy.inactive {generation:1064}`; journals kept advancing.
  - gen **1065** restored the final production policy
    `{segment_bytes:0, revision:journal-policy-v1}` at 14:29:21Z on the same
    PIDs.
- Proof records: `task-proof-9e9d8f860092` (rev 2), `task-proof-d7399f970e47`
  (rejected), `task-proof-3088c6d57d68` (wake tab request) — all proven.
- Wake: `wake-58ac0b180640` is `delivered` with
  `ses_db45f4237ffeAarsQxyujIbwSi`; `wake-40fba39a8ec0` is still
  `awaiting-send` for the human visual check.
- Changelog: `docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md`.
- Remaining: human confirms the visible tab; stop the proof run; commit edit
  leases; end the coordination session.

### Closeout

- Proof run `20261206_142109_01` stopped; journals preserved under
  `logs/2026-12-06/20261206_142109_01/` (server/client/dev-loop). The dev-loop
  watchdog/daemon was restored with `--ensure-running`; no proof run is active.
- Final game state: generation **1065**, bridge `segment_bytes=0` /
  `journal-policy-v1`; the live pair observed that value on the same PIDs before
  shutdown.
- Edit leases: the coordinator reports no lease held by `infra-evidence` (the
  begin calls were not retained); no lease to release. The files are left with
  the intended content.
- Human review still needed: the OpenCode tab for `wake-40fba39a8ec0` is
  `awaiting-send`; after the human sends, `agent-wake.py reconcile` will record
  the session id and `tab-linked`.
