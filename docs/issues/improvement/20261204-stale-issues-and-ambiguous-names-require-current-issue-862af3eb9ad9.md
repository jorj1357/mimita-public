# issue-862af3eb9ad9: Stale issues and ambiguous names: require current-generation repro identity and canonical naming

## Human report (verbatim, immutable)

> yes do that and make an issue that we have stale issues and isuses needt o get resolved
> 
> also need to decide on names like  just set names and keep using them so all agnets and contributors and human know what is what


## Agent suggestion

### 2026-12-04T00:58:02.903Z — survive-disaster-primitives

AUDIT TABLE 2026-12-04 00:58 UTC (current published game gen 1014; manual-join evidence run 20261203_230922 gen 1012, 46 min, 37 disasters, 0 crashes). Labels: issue-18d36b1868bd PARTIAL-PROOF (Avalanche selected/begin + 14 sphere spawns; contact/cleanup/Jason/fog still unobserved). issue-d073a0da3e34 HARNESS-ONLY (manual client joins/plays; scripted client no hello). issue-0c119b52445f LIKELY-FIXED (no crash on gen 1012; needs one fresh NPC run). issue-285dfe0720b5 DONE (cache-repair resolution already recorded). issue-43e9416576c8 HARNESS-ONLY. issue-15e04a1c9d6e STILL-ACTUAL. issue-b2f29f2f7bac STILL-ACTUAL (invalid selected disaster logs and runs; code at server-gamemode.cpp:3423-3434). issue-3df695f8994a NAMING (canonical-names doc created). issue-862af3eb9ad9 THIS META. Repeatable sweep: list open issues touched in the last 7 days; for each, require generation + run ID + journal + last-repro date; mark NEEDS-RETEST if absent, LIKELY-FIXED if current gen lacks the bad event, HARNESS-ONLY if manual path works, DEFERRED only with a spec/decision link. Do not close on old logs alone.

## Agent suggestion

### 2026-12-04T00:58:42.375Z — survive-disaster-primitives

Stronger manual-join evidence: client pid 19284 in run 20261203_230922 logged network.client.snapshot.received with local_player_id=1, connection_state=Connected, transport=ice, and network.metrics.window showing packets_received_total=390267 / snapshots_received_total=187569 over the run. This confirms the human/manual path is healthy and issue-d073a0da3e34 is specifically the scripted test-client handshake.

## Agent suggestion

### 2026-12-04T00:59:26.535Z — survive-disaster-primitives

The repeatable sweep is now durable in docs/workflows/issue-intake-and-triage.md: staleness labels (REPRODUCED, HARNESS-ONLY, LIKELY-FIXED, STALE, DEFERRED, DONE), the rule that every audit note carries generation + run ID + journal + date, and the six-step sweep. Naming is linked from AGENTS.md, docs/ROUTER.md, and the disaster-primitives spec.

## Agent suggestion

### 2026-12-04T04:17:15.957Z — issue-review-sweeper

PROOF-DISPLAY INTEGRITY PROPOSAL (issue-review-sweeper, 2026-12-04T04:0xZ, from the independent review of issue-5d82fc58a875; read-only observation, no source/behavior change claimed).

Evidence: issue-5d82fc58a875's three open tasks show proof=proven in `observe`/wake TASKS (tasks[].latest_proof.result="proven", status="runtime_proven") for task_proofs ids 76, 77, 78, but `agent-coord.py proof status` recomputes the SAME ids as result="stale" because the recorded source hashes changed (server-gamemode.cpp adf0ae64->431babc7, server-gamemode.h 00eeddc1->A642C472, render-player.cpp e49a16f7->9DCB199C). All five referenced journal_paths return Test-Path False (deleted), and `proof list --issue issue-5d82fc58a875` returns []. So a task summary asserts proven while the evidence is stale and the journals are gone. This is exactly the mechanism that makes a stale issue look done, which is the subject of this issue.

Measurable target: 0 open issues where the task/prompt proof label says "proven" while the recomputed freshness is stale/unproven OR the journal_path is missing; every task proof row surfaces its recomputed freshness and a journal-present boolean. A read-only audit should report mismatches as an integer count (baseline measured now on this issue).

Smallest experiment: add one read-only devscripts check that joins each open task's latest proof to the freshness recompute plus journal existence, run it now (expected: it flags the 3 latejoin task rows / 5 proof rows on issue-5d82fc58a875), then change observe/brief to print recomputed freshness and journal-present instead of the stored result, and re-run to show 0 mismatches. This is tooling/display only: no compiler, no dev-loop build, and no runtime proof claim.
