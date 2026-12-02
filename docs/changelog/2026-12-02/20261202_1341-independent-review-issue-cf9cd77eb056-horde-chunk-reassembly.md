# Independent review issue-cf9cd77eb056: horde chunked-snapshot reassembly divergence

# Task

- Task ID: wake-3aaaf91ab852
- Session ID: ses_dc90b99d8ffeWMBjZ7LcVIoVrK
- Owner: issue-review-sweeper
- Focus: issue review, networking observability, coordination
- Summary: Read-only bounded review of issue-cf9cd77eb056. Found a new high-rate, horde-specific client chunked-snapshot reassembly divergence on generation 971: 158 `client.snapshot.chunk-timeout` events (17 expected, 1-16 received) while the server logged 17 chunks / 34 sent / 0 failed, reproducible across 6 consecutive horde generations and absent in all non-horde runs today. Appended one append-only issue review to issue-cf9cd77eb056 and one process proposal to issue-b396205aaecf. No source, config, build, stop, or runtime change.
- Status: review and proposal appended; no code changed
- Date, time, timezone: 2026-12-02T13:41:00+00:00
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 05299bdf6f1d8910246bc5497ae3af7fc7566627
- Final commit: 05299bdf6f1d8910246bc5497ae3af7fc7566627

# Pre-existing changes

- Many unrelated working-tree edits existed before this session; this session did not create or revert them.
- Files created or modified by this session: `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` (issue review append), `docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md` (issue suggestion append), and this changelog.

# Requested behavior

- Complete one bounded independent review of issue-cf9cd77eb056 with observed facts, inference/uncertainty, contrary evidence, and one next discriminating check; then append one evidence-backed development-process proposal to the best existing improvement issue.

# Specification alignment

- Followed docs/ROUTER.md task flow for issue review and docs/specs/networking/networking.md plus docs/specs/networking/network-event-contract.md for event meaning. No spec text was changed.

# Exact implementation changes

- No source or config change. Only append-only issue discussion entries and this changelog were written.

# Evidence

- Artifact: EXE build 2026-12-02T11:50:21.385428Z (sha 2ebde528...), game generation 971 / DLL sha 93e526e3...
- Run: logs/2026-12-02/20261202_132627, juggernaut horde, dust2cyberiav4, server PID 27336, client PID 23748, explicit stop 13:29:38.810Z.
- Connection: 1 network.connection-state.changed, 0 network.client.reconnect.scheduled, 1 join accepted.
- Divergence: 158 client.snapshot.chunk-timeout (ticks 364-8113) vs server snapshot.send 17 chunks / sent_chunks 34 / failed_chunks 0. Server's 34 = previous-tick resend (17) + current tick (17), src/network/server-packets.cpp:3539-3614.
- Reproducibility: horde runs gen 966-971 had timeouts 29/258/86/8/61/158 with 0 reconnects; all 19 horde runs today gen 953-971 show 2-258; all non-horde runs today show 0.
- Onset: server.policy.startup npc_count=5; mode.start countdown npc_count=99/participants=100 at tick 361; first timeout tick 364; server tick 362 stalled 688.8 ms (npc 683.4).
- Client >250 ms frames: 5 of 847, post-startup max 576.9 ms (EngineTick::Simulate).
- Metadata: run.json server room_code empty vs room-code.txt/journal LPWWB9M.
- Journal volume: server ~120 MB + client ~75 MB in ~191 s; already filed as issue-1bb242d61fb0 (cross-referenced, not duplicated).

# Validation

- Build status: no build requested or run (read-only review).
- Runtime evidence: journals and run manifests only; no process was launched, adopted, or stopped.
- Proof: `proof list --issue issue-cf9cd77eb056` remains empty; related_build remains EXE 2026-11-22 / gen 446.

# Agent handoff context

- Owner: issue-review-sweeper
- Next exact step: owner root-connection-reliability should instrument the client reassembler per snapshot_tick (missing chunk indices, late arrivals after the 1000 ms discard, UDP receive drops, prior-vs-current tick tag) and A/B the server prior-tick resend; then link one gen-971 proof and refresh related_build.
- What another agent should not redo: do not re-derive the 158-timeout count or the horde-vs-non-horde scope; use the run paths above.

# How to reverse

- Remove this changelog file; the issue-doc appends are append-only and should be preserved unless a human corrects them.
