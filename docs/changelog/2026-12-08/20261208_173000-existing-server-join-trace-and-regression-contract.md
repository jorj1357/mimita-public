# Existing Server Join Trace and Regression Contract

# Task

- Task ID: issue-91d829eed477
- Session ID: session-0ab74cd4cda8
- Owner: existing-server-join
- Focus: issue-91d829eed477
- Summary: Added a join-stage validator to the canonical network trace, four focused validator tests, and a networking spec rule/coverage contract. Recorded a successful local positive-control join. The reported existing-server failure was not reproduced; per-packet matrix and automatic dev-loop trigger remain open in the issue.
- Status: partial; reported failure and broad automation remain open
- Date, time, timezone: 2026-12-08T17:30:00+00:00
- Branch/base/final: codex/creative-studio / 95190b08d325aafa4b12f64832a573c9d6ed96f6 / 95190b08d325aafa4b12f64832a573c9d6ed96f6
- Git status: changed paths checked individually; unrelated submodule status is inaccessible
- Diff stat: captured below
- Build identity: existing run artifact `2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`, source generation 5; stale relative to current checkout
- Generation: current game DLL generation 1124; no build requested for Python/spec changes
- Artifact: `.dev/builds/2026-12-06T19-03-00.569282Z/mimita.exe`
- Journal path: `logs/2026-12-08/20261208_171924/client-01/events.jsonl`

# Pre-existing changes

- A running client was present before this investigation. It was inspected read-only and left running. The active published EXE is stale relative to the checkout. The server-specific journal named by the manifest is absent; server events were co-located in the client journal.
- A separate root dev-loop build was active for another task; this session did not start or alter a build.
- `git status` at repository scope reports a libjuice submodule permission error; the exact files below were checked with scoped status/diff.

# Requested behavior

Joining an existing server must either complete acceptance, map readiness, and authoritative spawn, or identify the first failed/missing networking stage. Every active packet should have explicit regression coverage, and networking regressions should run automatically when networking changes.

# Decision record

## Change: Add first-pass join tracing and record the full networking target

- Problem and observed evidence: the user reported being stuck at “waiting for server acceptance.” `evidence-watch.py list --json` initially found no processes. The active dev-loop run `20261208_171924` later provided a local positive control: client PID 17188 sent hello to `127.0.0.1:1357`; server PID 7648 accepted it and sent WELCOME; client applied acceptance, sent map-ready, and applied authoritative spawn. The screenshot of the active game also showed `Connected`. This was not the failed remote/existing-server attempt. Before the change, `network_trace.py` returned no errors but did not validate initial join order.
- Options considered:
  1. Change join or server behavior immediately - rejected because the failed endpoint/transport and first failing stage are unknown, while the observed local join succeeds.
  2. Extend the canonical trace, add focused tests, and put the packet-coverage/automatic-gate target in the networking spec and issue - chosen.
- Why this option: the trace now identifies the first missing initial-join stage without inventing a protocol fix. The issue preserves the remaining packet matrix, dev-loop automation, and remote reproduction work.
- Falsifiable check: `python devscripts/quality/test_network_trace.py` passes four cases; `python devscripts/network_trace.py --run 20261208_171924 --json` reports one accepted initial join with no missing stage. The reported failure remains unproven until a failing attempt is captured.
- Rollback: revert `devscripts/network_trace.py` and `docs/specs/networking/networking.md`; remove `devscripts/quality/test_network_trace.py` and this changelog. Keep the append-only issue evidence and append a correction if any observation is later disproved.

# Specification alignment

- Current specification paths: `docs/specs/networking/networking.md`, `docs/specs/networking/network-event-contract.md`, `docs/workflows/runtime-scenario-validation.md`.
- Exact requirements: the join stages must be traceable with paired client/server events; packet dispatch must keep one authoritative path per role; an unexercised scenario must remain `NOT_COVERED`; the spec decision is recorded under “Existing owners and reuse map — initial join and packet regressions”.
- Why the change follows the specification: it extends the existing trace tool and dispatch owners, uses the existing event names, and separates the local positive control from proof of the reported failure.
- Conflicts or decisions: `R-NET-JOIN-01` and the complete packet/automatic-validation contract are recorded as pending issue `issue-91d829eed477`. The broad packet matrix and automatic dev-loop trigger are not implemented in this activation.

# Exact implementation changes

## File: `devscripts/network_trace.py`

- Lines/functions/headings: `validate_initial_joins`; summary and text output in `main`.
- Old content or behavior: the tool checked reconnect timing and generation-swap consistency; initial join events could be missing while the trace still returned no errors.
- New content or behavior: each recorded connect attempt reports acceptance/rejection/incomplete outcome and the first absent stage through client acceptance, map-ready, server spawn, and client spawn. A first datagram other than WELCOME (type 2) or JOIN_ACCEPT (type 21) does not prove acceptance. Runs without a join say `NOT_COVERED`.
- Reason: make the reported wait state diagnosable using the existing journal.
- Why unrelated behavior is preserved: reconnect checks and packet dispatch owners are unchanged.

## File: `devscripts/quality/test_network_trace.py`

- Lines/functions/headings: `InitialJoinTraceTests`.
- Old content or behavior: no focused regression tests covered initial-join trace stages.
- New content or behavior: four tests cover a complete legacy WELCOME join, a join stalled before server receipt, explicit server rejection, and a wrong first packet type.
- Reason: prevent the trace from silently treating a missing acceptance step as a successful join.
- Why unrelated behavior is preserved: tests call only the pure trace validator and do not launch processes or modify game state.

## File: `docs/specs/networking/networking.md`

- Lines/functions/headings: “Existing owners and reuse map — initial join and packet regressions”; `R-NET-JOIN-01`; “Packet coverage and automatic validation”.
- Old content or behavior: the networking event and packet contracts existed, but there was no specific rule for the reported waiting state or end-to-end per-packet coverage gate.
- New content or behavior: defines join success/rejection evidence, the existing `timeouts.connect_timeout_ms` owner, per-packet coverage statuses, automatic validation target, and explicit separation of synthetic/runtime/human proof.
- Reason: preserve the user’s requirement as durable implementation scope before broad networking changes.
- Why unrelated behavior is preserved: packet IDs, wire layouts, and runtime behavior are unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/network_trace.py` | no initial-join assertions | reports join outcome and first missing stage | make join failures localizable | `git checkout -- devscripts/network_trace.py` |
| `devscripts/quality/test_network_trace.py` | absent | four focused tests | keep join trace regression visible | `Remove-Item -LiteralPath 'devscripts/quality/test_network_trace.py'` |
| `docs/specs/networking/networking.md` | no join-specific rule/coverage gate | adds R-NET-JOIN-01 and packet validation target | record user intent durably | `git checkout -- docs/specs/networking/networking.md` |
| `docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md` | absent | full issue with verbatim quote, evidence, acceptance, and remaining work | durable work tracking | append a superseding correction; preserve original report |
| `docs/changelog/2026-12-08/20261208_173000-existing-server-join-trace-and-regression-contract.md` | absent | this record | session audit trail | `Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_173000-existing-server-join-trace-and-regression-contract.md'` |

# Validation and evidence

- `python devscripts/quality/test_network_trace.py` — passed, 4 tests.
- `python devscripts/packet_registry_codegen.py --check` — passed, 84 packet IDs.
- `python devscripts/quality/test_packet_registry_codegen.py` — passed, 4 tests.
- `python devscripts/spec-lint.py --changed --json` — no errors; one unrelated stale-review warning in `docs/specs/vehicles/rl-freeplay-1to1.md`; `R-NET-JOIN-01` is pending `issue-91d829eed477`.
- `python devscripts/network_trace.py --run 20261208_171924 --json` — one local initial join `PASS`, no missing stage. This uses a stale executable and does not prove the reported existing-server failure or the changed source at runtime.
- No game build was requested. No user-reported remote endpoint was available. No root-cause source fix, per-packet matrix, or automatic dev-loop test trigger is claimed complete.

# Open work

- Reproduce the failed existing-server attempt with its endpoint/room code, transport, mode/map, pinned identities, and both process journals; fix the first failing stage.
- Complete the active packet ID coverage matrix and wire networking-focused regression checks to the root dev-loop for networking source/schema/config changes.
- Run fresh real host/client join, rejection, map-ready, spawn, and reconnect scenarios after the required approved build; preserve human review separately.

## Captured scoped git state

```text
 M devscripts/network_trace.py
 M docs/specs/networking/networking.md
?? devscripts/quality/test_network_trace.py
```
