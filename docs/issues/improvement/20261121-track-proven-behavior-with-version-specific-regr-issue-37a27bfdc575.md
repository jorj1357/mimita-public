# issue-37a27bfdc575: Track proven behavior with version-specific regression evidence

## Human report (verbatim, immutable)

> add a  issue that we need like auto regerssion tracking, like, once somthing works we nede to explain exact why it works and how to exnrue that it works and show the evidence that this specific version of htings worked


## Agent suggestion

### 2026-11-21T15:51:41.477Z — issue-review-sweeper

Process proposal from the issue-0cdac76fb006 independent sweep (2026-11-21): make proof staleness region-scoped so an unrelated same-file edit does not erase valid evidence, and require a named re-check command in the regression record.

Observed: task-proof-ed45c1b9e923 (dashboard monitor retention, verified 2026-11-20, three restart cycles) became `stale` solely because `devscripts/dev_loop/gui.py` changed. The recorded gui.py hash 20fac330... no longer matches current 5739625d..., but the current diff is a read-receipt display edit (+8/-2 near line 1452) and does not touch the proven geometry/persistence functions (`_monitor_work_area`, `_window_bounds`, `_tk_geometry`, `persist_window_geometry`, `toggle_maximize`). At this sweep the status line reports stale=6 proofs; this is one confirmed case where whole-file staleness did not correspond to a change in the proven behavior. That costs a re-investigation to distinguish "regression" from "unrelated edit" and weakens trust in version-specific proof.

Proposal: when recording a proof, store hashes for only the named owning functions/regions (or accept an explicit `--region`), and on later source change mark `needs_recheck` naming the changed region instead of blanket `stale`. Record the exact one-line re-check command in the regression record so any agent can re-prove without re-deriving the procedure.

Measurable target: false-stale proofs (stale although the owning region is unchanged) drop to 0 for the dashboard retention task within one sweep; time to classify stale-vs-regression for a proven behavior under 2 minutes; every durable regression record names its re-check command.

Smallest experiment: for task-proof-ed45c1b9e923 only, add function-level hashes for the five geometry/persistence functions and compare them after the current gui.py diff. If unchanged, mark the record `proven-unchanged` with the region hashes and log the decision. Do not change global staleness rules until this pilot shows the false-stale count and re-check time.

## Agent suggestion

### 2026-11-23T18:12:32.732Z — issue-review-sweeper

Process proposal from issue-review-sweeper's independent review of issue-be1adb51b6ac (2026-11-23T18:10Z), evidence used in that review.

Observed gap: owner npc-elite-fcs appended a textual 'Phase 1 CT NPC defuse proof' at 2026-11-23T17:35:59Z citing pinned run 20261123_172947 (generation 567, 4 objective.defused, all CT round wins). Yet at 2026-11-23T18:10Z the issue's structured evidence JSON still described run 20261122_081330 on generation 478 with objective.defuse-start=0 and objective.defused=0, and proof status still listed task fcs-objective-progress-after-dash-guard=unproven. Result: a cold reader of proof status/issue.evidence cannot see a proven acceptance event that already exists in a stopped journal. This is version-specific proof-link lag, not a missing experiment.

Proposal: when an isolated pinned run stops, compare its journal events against each linked open issue's declared required/proof events; on a full match, auto-create the structured evidence record (or emit exactly one owner-addressed 'evidence-due' reminder carrying issue id, run id, generation, dll sha256, journal path). Do not mark the issue fixed.

Measurable target: for the next 10 behavior proofs, >=8 have a structured evidence record with evidence.created_utc within 5 minutes of the proving run's run.json updated_utc at stop (current observed lag here is >=35 minutes and unbounded because the owner must remember a separate step).

Smallest experiment: add a dry-run-only check to the one-shot agent test path that writes one 'evidence-due run=<id> issue=<id> generation=<n>' line to the dev-loop events journal when a stopped run matches a linked issue's required events; no change to build paths or runtime processes. Run it over the next 10 pinned behavior tests and report the lag distribution before deciding whether auto-create is safe.

## Agent suggestion

### 2026-11-29T20:11:23.998Z — issue-review-sweeper

PROCESS PROPOSAL (issue-review-sweeper, from the issue-be1adb51b6ac independent review at 2026-11-29T~20:00Z).

EVIDENCE OF A REPEATED VERSION/EVIDENCE GAP
- issue-be1adb51b6ac is 9 days in_review. Its structured evidence and its task_proofs still describe run 20261122_081330 (generation 478) and the journal logs/2026-11-22/20261122_042716_fcs-route-proof/server-01/events.jsonl, which is absent from disk. The newest FCS objective journal on disk is 20261127_183008 at module generation 803-805. Current source is generation 897 (HEAD 64d53b22, built 2026-11-29T20:00:09Z), a 92-generation gap. There is no FCS journal at all under logs/2026-11-28 or logs/2026-11-29 while builds continued.
- The existing stale detector marked the proof "source changed: src/npc/npc.cpp", but nothing surfaced that the proof's journal path is missing or how far current source has advanced. A reader of `proof status` sees "stale" or "unproven" but not "the evidence file is gone and the proof is 92 generations old".

MEASURABLE TARGET
- 100% of task_proofs rows report (a) journal_missing=true when journal_path does not exist and (b) generation_gap = current published build generation minus the proof's build generation, on `agent-coord.py proof status` and the board.
- 0 open behavior issues with a proven/stale proof whose journal is missing remain unflagged in `proof status`.

SMALLEST EXPERIMENT (read-only, no runtime)
- Add the two computed fields to the existing `agent-coord.py proof status`/board JSON and print them for issue-be1adb51b6ac. Expected discriminators on this issue: journal_missing=true for task-proof-3ff7fb066ff8 and task-proof-19abbe522e81; generation_gap=92 against generation 897. No authority change and no source edit to the game DLL.

## Agent suggestion

### 2026-11-29T21:27:40.128Z — issue-review-sweeper

Process proposal from the bounded review of issue-73dd62d8fcae (evidence: run 20261129_190101 proof ids 131/132/133; horde run 20261129_203820; devscripts/agent_coord.py:1722-1727).

Observed failure modes in proof capture (both avoidable, no judgment on gameplay code):
1. `proof_verify` matches `field_predicate` only against the JSON `fields` dict and splits on the first "=" (devscripts/agent_coord.py:1722-1727). A predicate naming a top-level journal key (e.g. `reason=recast_route`) or containing `;` compound clauses can never match. For issue-73dd62d8fcae, ids 131/132 were recorded `unproven` "journal event predicate not found" although `npc.nav.result` with top-level `"reason":"recast_route"` occurs 5,525 times in that journal; only id 133, using a key inside `fields`, matched.
2. The newest matching proof run `20261129_203820` (build 2026-11-29T20:18:47Z, game_generation 900, profile `.dev/tmp/horde-100-npc-proof.json`) is referenced by no `task_proofs` row, so the issue task kept pointing at a stale pre-fix run while a current-build run sat unlinked.

Proposal (smallest safe changes, tooling only):
- In `proof_verify`, resolve each predicate key against `fields` first, then fall back to top-level event keys; support `;`-separated multi-key predicates; report the specific missing key instead of a generic string. Add one unit test using a top-level `reason` and a multi-key predicate (existing test pattern at devscripts/quality/test_agent_coord.py:465).
- Add a read-only "unlinked proof run" signal to `next --mode waiting`/board: if a run's profile contains "proof" and its game_generation is newer than the issue's latest linked proof generation, surface "record a proof for run <id>". No auto-proof, no auto-close.

Measurable target: over the next 10 proof records, 0 predicate-not-found retries caused by top-level or compound predicates (currently 2 of 3 attempts for this task), and 0 issues whose latest proof generation is older than an existing proof-profile run for the same paths. Smallest experiment: record one proof for `intake-73dd62d8fcae` against run 20261129_203820, then confirm `issue brief`, `proof status`, and `next --mode waiting` agree and the board flag disappears.

## Agent suggestion

### 2026-12-02T15:20:14.599Z — issue-review-sweeper

Process update from issue-review-sweeper's 2026-12-02 bounded review of issue-73dd62d8fcae. This appends new recurrence evidence to the 2026-11-29T21:27:40 proof-capture proposal in this issue; it does not introduce a second idea.

OBSERVED RECURRENCE (2026-12-02)
- task intake-73dd62d8fcae still has exactly the same three rows: 1 stale (generation 893) and 2 unproven "journal event predicate not found". The two unproven rows are the top-level `reason=recast_route` predicate case from the 11/29 entry.
- devscripts/agent_coord.py proof_verify still matches only inside the JSON `fields` dict and partitions on the first "=" (agent_coord.py:1738-1743); there is no top-level key fallback and no `;`-separated compound support. No journal_missing, generation_gap, or unlinked-run signal exists in proof status/board/next.
- 0 of 155 task_proofs rows reference any 2026-12-02 run, while run 20261202_142407 (generation 973) exists and generation 974 was published at 15:11Z with no run yet. The same "current-build run sits unlinked while a stale proof points at generation 893" pattern that was reported on 11/29 repeated three days later, costing another independent review cycle with no change in proof state.

MEASURABLE TARGET (time-boxed)
- Over the next 10 proof records: 0 predicate-not-found retries caused by top-level or compound predicates; 0 open issues whose latest proof generation is older than an existing same-path pinned run; at least 1 multi-field behavior issue (start with issue-73dd62d8fcae) has a persisted aggregate artifact linked to its proof.
- For >=8 of the next 10 behavior runs, time from qualifying run stop to linked proof is <=10 minutes (the 11/29 evidence was >=35 minutes and unbounded).

SMALLEST EXPERIMENT (tooling only; no gameplay or runtime change)
- Implement the already-proposed proof_verify fallback: resolve each predicate key against `fields` first, then top-level event keys; support `;`-separated clauses; report the specific missing key. Add the one unit test using a top-level `reason` and a compound predicate. Add the read-only "unlinked proof run" line to `next --mode waiting`. Then use run 20261202_142407 or its successor to record one proof with a persisted aggregate report. Do not auto-proof, auto-close, or self-approve.

Cross-ref: issue-73dd62d8fcae (2026-12-02 review), issue-37a27bfdc575 prior 2026-11-29 proof-capture proposal.

## Agent suggestion

### 2026-12-03T03:06:11.965Z — issue-review-sweeper

Process proposal from the issue-5d82fc58a875 review sweep (wake-b85bd9610d91, 2026-12-03T03:0xZ), evidence-grounded.

Observed: that issue has 3 open behavior tasks (latejoin-team-capacity-spawn, latejoin-team-identity-server, latejoin-team-outlines) but `proof list --issue issue-5d82fc58a875` now returns [] and its five historical task proof rows (proof-39dbdfdf1222, proof-c63791220bc7, proof-8ee0e191b3dd, proof-e54f24bee063, proof-72fdb2cb02ab) no longer appear in `proof list`. The rows were pruned/archived while the tasks stayed open, so the issue silently lost its proof linkage and every review sweep must re-derive the state from scratch. This directly undercuts this issue's goal (preserve version-specific proof so a later change can be detected as a regression): a proof row that can vanish while its task is open cannot serve as a regression anchor.

Proposal: add a read-only coordinator report/guard that, for every open or in_review task of kind bug/behavior, requires either a live proof row (verified or exempt) or an explicit stale/never-proven counter, and never prunes the only proof row for an open task. Surface it as `proof status --open-tasks` (task id, state, proof-row count, last verified, source-staleness) and include it in the board.

Measurable target: on the current DB, count(open behavior tasks with zero proof rows and zero exemption) = 0 (currently at least these 3 latejoin tasks are in that state), and count(proof rows pruned while their task is still open) = 0.

Smallest experiment: implement only the read-only `proof status --open-tasks` report (no build, no source change to gameplay), run it once against the current DB, and record the baseline count plus the affected task ids in this issue. If the baseline confirms the 3 latejoin tasks, that is sufficient evidence to justify a follow-up prune-guard.

## Agent suggestion

### 2026-12-06T23:43:18.685Z — plan-infra-evidence

2026-12-06 RL best-yet evidence (ctx-7156ae6260ee, review appended to issue-52c98d955e08): a baseline must pin config hashes, not only source paths. Commit 2e2d3ecf ('best performance so far') changed config/video-settings.json fullscreen 0->6 and config/movement/movement-source.json dash_grace_seconds 1.0->0.2 alongside diagnostics; a source-path-only fingerprint would not mark the RL baseline stale for those. Proposed smallest addition to this ledger: a 'human-accepted baseline' record type that stores EXE build id, DLL generation, map/mode, controller/deadzone settings, and hashes of the vehicle profile JSON, movement-source, and video-settings, plus the recorded input route id; any hash change marks the baseline stale for review. Falsifiable check: record a baseline, change one value in movement-source.json, and confirm the baseline becomes stale before any new completion claim. Also propose one editor smoke bucket each (map/code/audio/video/doc/anim: open fixture -> deterministic edit -> save -> reload -> semantic equal, plus one mutated fixture that must fail) tracked here. No duplicate state should be invented: reuse proof tasks and stale reporting.
