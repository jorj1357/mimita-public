# issue-0cdac76fb006: Make small desktop behavior fixes discoverable and proof-gated

## Human report (verbatim, immutable)

> can u launch the dashboard and mkae it so  its a issue to be traqckd and figured out how come dashbaord still resetting its position, nad issue is to expadn ai awareness of these things like little thigns like  the dashboard position idk how  to make that  known but generalized known so that these things  are proven to work and then when it proven working then  it is counted as  afix, also u can close and restart the gui , keep doing that until u prove that it moves andthen doenst get moved back to the other monitor


## Task linked

### 2026-11-20T04:55:43.483Z — dashboard-position-proof

Task: small-desktop-state-evidence-standard (step 0)

## Triage

### 2026-11-20T04:56:02.805Z — dashboard-position-proof

Summary: Specify and pilot an AI intake/proof path for small persistent desktop behaviors, using the dashboard's move/restart/monitor-retention cycle as the example; no behavior is called fixed without observed before/after proof.
Owner: dashboard-position-proof
Priority: high

## Scheduled independent review

### 2026-11-21T15:34:07.725Z — general-issue-review-scheduler

A bounded independent review was queued as wake wake-d3c001075d14 after 134 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-21T15:50:23.081Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-21 (read-only; no source edit, build, close, or fix claim).

SCOPE
issue-0cdac76fb006 deliverable (reusable small-desktop proof standard), its linked task, proof records, the exemplar dashboard monitor-retention evidence, and the current dashboard keepalive/state.

OBSERVED
1. `issue brief issue-0cdac76fb006`: readiness score 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=triaged; owner=dashboard-position-proof; task small-desktop-state-evidence-standard is the only linked task.
2. Deliverable still absent. The task is state=open with latest proof task-proof-bac2b095c7af = result=unproven, evidence empty, verified_utc empty. Its acceptance requires a documented checklist covering setup, action, persisted state, restart/recovery cycle, measured before/after state, repeat count, and separate visual acceptance, with dashboard position as the example. A repo search of docs for those criteria ("small desktop", "persistent desktop", before/after, repeat count) found no reusable standard document. Only the generic `docs/workflows/issue-intake-and-triage.md` and `docs/specs/dev-loop/agent-proof-and-verification.md` cover intake/proof, and the hashes recorded for both in task-proof-bac2b095c7af no longer match current files (issue-intake-and-triage.md 56d48ea9... -> f3d370b5...; agent-proof-and-verification.md still 9d2eaefb...). So even the unproven record is not pinned to the current workflow doc.
3. The exemplar dashboard monitor-retention fix was proven on 2026-11-20 under issue-6e59229d7386: evidence-7acdda6eaee9 and `docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md`; three close/reopen cycles (PIDs 27672, 14700, 26504) produced `dashboard.healthy` rect [-1920,25,-1040,785] and saved geometry 880x760+-1920+25.
4. That proof's task record task-proof-ed45c1b9e923 is now result=stale, reason "source changed: devscripts/dev_loop/gui.py". Recorded gui.py sha256 20fac330..., current 5739625d.... The current gui.py diff is an unrelated read-receipt display edit (+8/-2 near line 1452), not the geometry/persistence functions named in the 2026-11-20 changelog.
5. Current state has no new retention proof: `.dev/dashboard-ui.json` (mtime 2026-11-21 10:37:49) is geometry "786x759+234+25" with bounds x=234 (primary display), not the proven x=-1920. Dashboard PID 29868 has run `dev-loop.py --dashboard --no-terminal-relaunch` since 10:34:04. `.dev/dashboard-keepalive/events.jsonl` last wrote 2026-11-20 14:29:05; its final event is `dashboard.start` with reason "no dashboard process was present", and the preceding healthy rects were [-1877,42,-997,802], not the proven [-1920,25,-1040,785]. There are no 2026-11-21 keepalive events although a dashboard is running.

INFERENCE / UNCERTAINTY
- The current x=234 geometry and [-1877,42,...] rect show the dashboard is not where the 11-20 proof left it, but this is NOT proof of a snap regression. A human move or a primary-monitor default is equally consistent. Cause is unverified.
- Because no keepalive events are being written on 2026-11-21, live monitor-retention is currently unobserved; the 11-20 proof is point-in-time.
- The stale exemplar proof does not show the geometry fix broke. Staleness is file-granular and was triggered by unrelated gui.py text; whether the owning functions changed is not established.

CONTRARY EVIDENCE
- The exemplar regression record is FIXED with three independent restart cycles and no newer snapping report in issue-6e59229d7386, so the drift may be benign user placement.
- The generic intake/proof workflow already encodes cold handoff, claim labels, build-vs-runtime separation, and proof expectations; part of the intended standard exists implicitly. The gap is specifically the persistent-desktop checklist and its enforcement, not total absence of guidance.

NEXT DISCRIMINATING CHECK
From a known DISPLAY5 position (x=-1920), run keepalive and restart the dashboard three times, recording each cycle's `dashboard.healthy` rect and `.dev/dashboard-ui.json`. If any cycle returns to primary (x>=0) with no human move, retention regressed; if all stay negative, the current x=234 is user placement and the standard is the only remaining deliverable. In parallel, re-verify task-proof-ed45c1b9e923 noting the current gui.py diff is outside the geometry functions, and re-pin task-proof-bac2b095c7af to the current issue-intake-and-triage.md.

NO NEW EVIDENCE that the deliverable (the standard) is implemented; no fix is claimed or closed by this review.

## Agent suggestion

### 2026-11-21T23:39:05.312Z — issue-review-sweeper

Process proposal from the issue-abac88bacd0d sweep (issue-review-sweeper, wake-b7248bd0b19e). This is evidence of repeated missing evidence, not a one-off: `.dev/dashboard-keepalive/events.jsonl` holds 6,040 events ending 2026-11-21T22:28:36Z, but the only 2026-11-21 sample is that dashboard-restart moment, after a ~32 h gap (2026-11-20T14:29:05Z to 2026-11-21T22:28:36Z); the earlier 2026-11-21T15:50Z independent review on this issue reported the same stale-journal condition. No continuous keepalive process exists. `dev-loop --status` prints `visibility=` from the game-launch policy (dev-loop.py:7668-7671), so the obvious status field is not a dashboard-window measurement. The watchdog only checks dashboard PID liveness (dev-loop-watch.py:123-144), so window-level visibility can be stale, hidden, or on another monitor with no automated, agent-readable health cadence. Result: a human or agent must manually run `devscripts/dashboard-keepalive.py` to learn whether the dashboard window is visible; this is a human-only evidence step repeated across at least two independent reviews.

Proposal: make dashboard window health a first-class, continuously observed fact while `dashboard-policy.json` required=true. Measurable target: window-level health (pid, hwnd, visible, minimized, rect, monitor) is written to `.dev/dashboard-keepalive/events.jsonl` at least every 10 s with zero observation gaps >30 s over a measured 24 h run, a read-only command exposes the latest sample without changing window state, and the run creates zero duplicate dashboards. Smallest experiment: start the existing loop `python devscripts/dashboard-keepalive.py --interval 5` for a measured 10 minutes in this checkout (no `--focus`) and record event cadence, maximum gap, CPU cost, and dashboard count; accept only if maximum gap is <=30 s with one dashboard PID. If acceptable, wire that bounded loop under the existing watchdog tick; if CPU is excessive, replace the per-iteration PowerShell process scan with a native/read-only probe before wiring. This advances this issue's proof-gating goal and gives issue-abac88bacd0d a real reliability dataset instead of a single point-in-time sample.

## Scheduled independent review

### 2026-11-22T17:24:10.076Z — build-wait-reviewer

A bounded independent review was queued as wake wake-08c3032d2373 after 311 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-22T17:52:56.555Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-22 (read-only; no source edit, build, close, fix claim, or issue-state change).

SCOPE
Re-checked issue readiness, the small-desktop standard task and its proof, the exemplar dashboard monitor-retention proof, current dashboard state, and the keepalive journal, and compared them with the 2026-11-21 sweep.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: glob + rg over docs found no reusable small/persistent-desktop proof checklist. Only this issue doc, the generic docs/workflows/issue-intake-and-triage.md and docs/specs/dev-loop/agent-proof-and-verification.md, and the exemplar regression record touch the topic.
3. Task proof task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Its pinned source hashes are now stale for BOTH files: issue-intake-and-triage.md 56d48ea9... -> f3d370b5..., and agent-proof-and-verification.md 9d2eaefb... -> c05d407e... The second was still 9d2eaefb at the 11-21 sweep, so drift increased.
4. Exemplar proof task-proof-ed45c1b9e923 is still result=proven in the store but is dynamically reported stale for gui.py. Current gui.py working hash is 267e69ea... (11-21 sweep: 5739625d...). `git diff 935c0e7e^ HEAD -- devscripts/dev_loop/gui.py` contains no hunk touching window_bounds/_window_bounds/_tk_geometry/persist_window_geometry/GetWindowRect; the last commit to touch _window_bounds and the window_bounds persistence is d3368058 (2026-11-20), i.e. the proven fix. devscripts/dashboard-keepalive.py still matches the recorded d3cc3e94....
5. Dashboard state moved again but is still on primary: `.dev/dashboard-ui.json` mtime 2026-11-22 12:30:57, geometry 786x748+290+46, window_bounds x=290 (11-21 sweep: 786x759+234+25). Dashboard PID 21072 (`dev-loop.py --dev-loop-role=dashboard ... --no-terminal-relaunch`) has run since 2026-11-22 09:08:52.
6. Keepalive remains non-continuous: `.dev/dashboard-keepalive/events.jsonl` holds 6,040 events - 6,039 on 2026-11-20 and one 2026-11-21 sample at 22:28:36 (rect [-986,40,-200,788]); zero 2026-11-22 samples while PID 21072 runs, and no keepalive process is present. Live 2026-11-22 monitor retention is unobserved.

INFERENCE / UNCERTAINTY
- x=290 on the primary monitor is NOT proof of a snap: a human move is equally consistent, and the file was written at 12:30:57 while the dashboard had run since 09:08:52.
- The region-level gui.py reading indicates the proven geometry code is unchanged; this is inference from diff hunks and commit history, not an exact hash match. The store records a working-tree sha256 (20fac330...) while git blobs use LF, so blob equality is not equivalent.
- No live retention cycle was captured on 11-22, so the 11-20 proof remains point-in-time.

CONTRARY EVIDENCE
- dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles and no newer snapping report; the 11-22 primary placement may be benign.
- The generic intake/proof workflow already encodes cold handoff, build-vs-runtime separation, and proof expectations; the missing piece is specifically the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK
Start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window with the dashboard already on DISPLAY5 (x<0), then close/reopen the dashboard three times while it runs; record each dashboard.healthy rect and `.dev/dashboard-ui.json` after each cycle. If any cycle lands at x>=0 with no human move, retention regressed; if all stay negative, the 11-22 x=290 is user placement and only the standard remains. In parallel, re-pin task-proof-bac2b095c7af to the current doc hashes (both changed) and re-verify task-proof-ed45c1b9e923 by named geometry region instead of whole-file hash.

PROCESS REVIEW
None new found in this sweep. The two relevant gaps already have open proposals: continuous dashboard window health is proposed on this issue (2026-11-21T23:39) and now has a second day of confirming evidence; region-scoped staleness plus a named re-check command is proposed on issue-37a27bfdc575 (2026-11-21T15:51). This sweep adds no distinct proposal and does not duplicate them.

No new evidence that the deliverable (the standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-11-23T18:15:57.763Z — bloodtest-bodycam-runtime

A bounded independent review was queued as wake wake-08fae4589031 after 428 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-23T18:28:08.200Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-23 (read-only; no source edit, build, close, fix claim, or issue-state change).

SCOPE
Re-checked readiness, the small-desktop standard task and proof, the exemplar dashboard monitor-retention proof, current dashboard live/saved state, the keepalive journal, and a direct geometry/close-path comparison against the proven fix commit.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: a docs search for "persistent desktop|small desktop|before/after state|repeat count|restart/recovery" returned no reusable standard; the only hits are unrelated (docs/gold/...npc-collision, docs/issues/README.md). The generic intake/proof docs remain the only related guidance.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Its pinned hashes remain stale but unchanged from the 11-22 sweep: issue-intake-and-triage.md 56d48ea9... vs current f3d370b5...; agent-proof-and-verification.md 9d2eaefb... vs current c05d407e.... No additional doc drift this sweep.
4. Exemplar proof task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 267e69ea... is unchanged since the 11-22 sweep; dashboard-keepalive.py still matches the recorded d3cc3e94....
5. Direct region comparison vs proven commit d3368058: _window_bounds, _tk_geometry, and the nested persist_window_geometry bodies are byte-identical in current HEAD (verified by extracting each from `git show d3368058:devscripts/dev_loop/gui.py` and current). However the startup close path DOES differ: current close_view() adds `state["closing"] = True` and removes the direct `root.destroy()` call present at d3368058; persist_window_geometry() is still called before the change. So the proven close/restart path is not byte-identical, and whole-file staleness is narrower than "unknown changes" but wider than the "unrelated read-receipt edit" the 11-21 sweep described.
6. Live state now: dashboard PID 16864 (`dev-loop.py --dashboard --no-terminal-relaunch`, started 2026-11-23 00:56:56) has one visible window hwnd=67644 rect=[455,39,1213,767] (primary display, x=455). `.dev/dashboard-ui.json` (mtime 2026-11-23 13:11:51) is geometry "758x728+455+39", window_bounds x=455; saved state matches the live rect, unlike prior sweeps' divergence. Still not the proven DISPLAY5 negative-x position.
7. Keepalive still non-continuous: `.dev/dashboard-keepalive/events.jsonl` mtime 2026-11-21 17:28:36 local; last event wall_time 2026-11-21T22:28:36Z (rect [-986,40,-200,788]); zero samples on 2026-11-22 and 2026-11-23 while a dashboard has run since 11-23 00:56. No keepalive process is present. Live monitor retention is unobserved for a third consecutive day.

INFERENCE / UNCERTAINTY
- x=455 on primary with saved==live is NOT proof of correct retention (no close/reopen cycle exercised, no keepalive sample). Human placement and default-primary placement remain equally consistent with the observation; a snap cannot be inferred.
- The close_view change is adjacent to the proven recovery path and could alter close/restart behavior (e.g. delayed destroy under hot reload). persist_window_geometry still runs first, so the on-close save likely still works, but whether the destroy timing changed observably is not established.
- Geometry measurement/save primitives are identical to the proven version; the remaining staleness is concentrated in the run-loop/close wiring, not the measurement or save functions.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED and no newer snapping report exists; saved==live placement plus identical geometry primitives are consistent with the fix holding.
- The 11-21/11-22 sweeps' classification of the gui.py drift as purely unrelated text is now partly contradicted: the measurement/save functions are unchanged, but the close path changed.

NEXT DISCRIMINATING CHECK
Start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window with the dashboard on DISPLAY5 (x<0), then close/reopen the dashboard three times while it runs; record each `dashboard.healthy` rect and `.dev/dashboard-ui.json` after each cycle. Because current close_view no longer calls root.destroy() directly, also verify each cycle terminates the old PID (no duplicate dashboard) and that the saved geometry is written before exit. If any cycle lands at x>=0 with no human move, or a duplicate dashboard appears, retention/recovery regressed; if all stay negative with one PID, the 11-23 x=455 is user placement and only the standard remains. Re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than whole-file hash; re-pin task-proof-bac2b095c7af to the current doc hashes (unchanged since 11-22).

PROCESS REVIEW
No new dashboard-health or region-staleness proposal: continuous dashboard window health (proposed on this issue 2026-11-21T23:39) now has a third consecutive day of zero keepalive samples while a dashboard ran, and region-scoped staleness (issue-37a27bfdc575, 2026-11-21) is reinforced because whole-file sha256 flagged gui.py stale even though the three geometry functions are byte-identical. Separate process proposal appended to issue-91e3384b219b: an unexecuted repeated next-check across >=2 sweeps should escalate to a runnable task instead of producing another identical review.

No new evidence that the deliverable (the standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-11-24T18:42:31.518Z — root-resource-loop

A bounded independent review was queued as wake wake-63a8663e8d98 after 602 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-24T18:48:22.620Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-24 (read-only; no source edit, build, close, fix claim, or issue-state change).

SCOPE
Re-checked readiness, the small-desktop standard task and proof, the exemplar dashboard monitor-retention proof, current dashboard live/saved state, the keepalive journal, source/doc hashes, and the newly changed proof doc.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: docs search for "persistent desktop|small desktop|before/after state|repeat count|restart/recovery" found no reusable standard; the only relevant new text in docs/specs/dev-loop/agent-proof-and-verification.md is about gameplay visual residuals and the website release authorization, not persistent-desktop state. The issue doc is unchanged in substance (mtime 2026-11-24T18:42:31Z is the scheduled-review update).
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Its pinned hashes are stale and one drifted further: agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8... (11-22/11-23 current was c05d407e...), caused by commits 07ba9003/51306c08 adding gameplay-visual and website-auth text; issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5... (unchanged since 11-22).
4. Exemplar proof task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 267e69ea... is unchanged since the 11-22/11-23 sweeps; dashboard-keepalive.py still matches the recorded d3cc3e94.... The latest build (generation 599) changed only src/vehicles/vehicle-system.cpp, not gui.py, so it introduced no new staleness.
5. MAJOR NEW FACT — dashboard now on the secondary display: live window hwnd=67644 is visible with rect L=-1525 T=210 R=-767 B=943; `.dev/dashboard-ui.json` (mtime 2026-11-24T18:42:50Z) is geometry "758x733+-1525+210", window_bounds x=-1525, matching the live rect exactly. Dashboard PID is still 16864 (`dev-loop.py --dashboard --no-terminal-relaunch`), running since 2026-11-23 00:56:56 — i.e. the window moved from the 11-23 x=455 placement to x=-1525 while the same process stayed alive. This is the first sweep in four where the dashboard is on negative-x (secondary) rather than primary.
6. Keepalive still non-continuous: `.dev/dashboard-keepalive/events.jsonl` last wrote 2026-11-21T22:28:36Z (last `dashboard.healthy` rect [-986,40,-200,788]); zero samples on 2026-11-22, 11-23, and 11-24 while a dashboard has run, and no keepalive process exists. Live monitor retention is unobserved for a fourth consecutive day.

INFERENCE / UNCERTAINTY
- x=-1525 with live==saved is NOT proof of correct retention: no close/reopen cycle and no keepalive sample were captured. A human move and a self-controlled move are equally consistent, and the process never restarted, so persistence across restart is untested. The on-disk geometry matching the live window is expected by construction, not evidence of recovery.
- The prior conclusion that gui.py drift is unrelated holds for measurement/save, but the 11-23 finding that close_view() differs from the proven d3368058 remains unresolved; no new evidence either way this sweep.
- The pinned doc-hash drift is content-verified unrelated to the standard, yet whole-file hashing still marks the unproven record stale; this is a hashing-granularity artifact, not new standard work.
- Absence of keepalive events is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles and no newer snapping report.
- The dashboard now sitting on the secondary monitor with saved==live is consistent with the fix holding and with the user simply placing it there; no snap is demonstrated.
- The proof doc did change, but its new sections (gameplay visual residuals, website authorization) do not implement the requested persistent-desktop standard.

NEXT DISCRIMINATING CHECK (now executable without a human move)
The dashboard is already on the secondary (x=-1525) and saved state matches. Start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window, then close/reopen the dashboard three times while it runs; record each `dashboard.healthy` rect and `.dev/dashboard-ui.json` after each cycle, and verify one dashboard PID (no duplicate) and that geometry is written before exit. If any cycle lands at x>=0 with no human move, retention regressed; if all stay negative with a single PID, retention holds and only the standard remains. In parallel, re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than whole-file hash, and re-pin task-proof-bac2b095c7af to the current eaef36e8.../f3d370b5... hashes.

PROCESS REVIEW
No new distinct proposal found in this sweep. The repeated unexecuted next-check is already covered by the 2026-11-23 escalation proposal on issue-91e3384b219b; continuous dashboard window health is already proposed on this issue (2026-11-21), now with a fourth day of zero keepalive samples; and region-scoped staleness is already proposed on issue-37a27bfdc575, reinforced here because the proof doc drifted again and wrongly stales the unproven record. The check was blocked for four days by a human-only window move that occurred at 18:42:50Z today; it is now runnable, so this sweep adds no duplicate proposal.

NO NEW EVIDENCE that the deliverable (the standard) is implemented; nothing is claimed fixed or closed.

## Agent discussion and suggestions

### 2026-11-24T18:48:51.052Z — issue-review-sweeper

Message: `msg-ab75e549a9c1` (message)

Subject: issue-0cdac76fb006: dashboard now on secondary, next retention check runnable

Independent review of issue-0cdac76fb006 (review id 372, 2026-11-24, read-only) found a new live fact: the dashboard is now at x=-1525 on the secondary display (live hwnd 67644 rect L=-1525 T=210 R=-767 B=943), matching .dev/dashboard-ui.json geometry 758x733+-1525+210, with the same PID 16864 running since 2026-11-23 00:56:56. No keepalive sample and no restart has occurred since the move, so retention is still unproven but the next check is now runnable without a human move. Proposed smallest check: start dashboard-keepalive.py --interval 5 (no --focus) for 10 minutes, close/reopen the dashboard three times, record each dashboard.healthy rect and .dev/dashboard-ui.json per cycle, and confirm one dashboard PID only. Please confirm this check or name a smaller one, and re-pin task-proof-bac2b095c7af to the current doc hashes (eaef36e8... agent-proof-and-verification.md / f3d370b5... issue-intake-and-triage.md) and re-verify task-proof-ed45c1b9e923 by the named geometry plus close_view region instead of the whole-file hash.

## Scheduled independent review

### 2026-11-25T19:24:54.207Z — gameplay-report-intake

A bounded independent review was queued as wake wake-9746dc6759a2 after 726 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-25T19:32:26.127Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-25 (read-only for source/issue state; no source edit, build, close, or fix claim). This sweep additionally executed the documented single-shot keepalive check `python devscripts/dashboard-keepalive.py --once` (no --focus), which samples and does not restart or close the dashboard.

SCOPE
Re-checked readiness, the small-desktop standard task and proof, the exemplar dashboard monitor-retention proof, current dashboard live/saved state, the keepalive journal, source/doc hashes, and one direct live keepalive sample.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: docs search for "persistent desktop|small desktop|before/after state|repeat count|restart/recovery" returns no reusable standard; the generic intake/proof docs remain the only related guidance. The issue doc changed only by scheduled-review text.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned hashes remain stale: issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5...; agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8.... Both current values are unchanged from the 11-24 sweep (no new doc drift).
4. Exemplar proof task-proof-ed45c1b9e923 is still result=proven in the store but dynamically stale for devscripts/dev_loop/gui.py: recorded 20fac330... vs current 267e69ea...; devscripts/dashboard-keepalive.py still matches recorded d3cc3e94.... gui.py current hash is unchanged from 11-22/11-23/11-24. The latest build (generation 642, 2026-11-25T08:43Z) changed only src/npc/npc-combat.cpp, so it introduced no new staleness.
5. NEW — dashboard process restarted: current dashboard is PID 4460 (`dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --visible`, started 2026-11-25 00:16:55 local), replacing PID 16864 which the 11-24 sweep saw running since 2026-11-23 00:56:56. The live window handle also changed: hwnd 67656 now vs hwnd 67644 on 11-24, which corroborates a real process/window restart.
6. NEW — live state: hwnd 67656 is visible, not minimized, rect [384,20,1156,779] (primary display, x=384). `.dev/dashboard-ui.json` (mtime 2026-11-25 14:05:22 local / 19:05Z; geometry "772x759+384+20") matches the live rect exactly.
7. NEW — first keepalive sample since 2026-11-21: `dashboard-keepalive.py --once` exited 0 and appended dashboard.healthy at 2026-11-25T19:31:01.311Z for pid 4460, hwnd 67656, visible, minimized=false, rect [384,20,1156,779]. `.dev/dashboard-keepalive/events.jsonl` previously last wrote 2026-11-21T22:28:36Z (rect [-986,40,-200,788]); there were zero samples on 11-22, 11-23, 11-24, and 11-25 before this run, and no persistent keepalive process exists.

INFERENCE / UNCERTAINTY
- A restart genuinely occurred at 00:16:55 while the last known saved position was x=-1525 (secondary, 2026-11-24T18:42:50Z). Whether the restart restored x=-1525 or snapped to primary is still NOT recorded: there is no keepalive sample at/around 00:16:55, and the persisted file's only later write is the 19:05:22Z save.
- Because gui.py persists geometry 400 ms after any <Configure> (persist_window_geometry/queue_geometry_save, gui.py 925-958), the 19:05:22Z save reflects a window configuration at ~19:05Z, not the 00:16:55 startup. Whether that 19:05Z move was human, automated, or a Windows repositioning is unrecorded. A human move to primary is fully consistent with the current x=384.
- The absence of any persisted write between 11-24 18:42:50Z and 11-25 19:05:22Z is *consistent with* a successful restart restore of x=-1525 (then a later move), but is not proof: startup geometry applied before the window is mapped may not emit <Configure>.
- The `--once` sample proves the keepalive tool can observe the live dashboard today and that current state is healthy; it does not prove position retention across restart, which is the behavior under test.
- close_view() in current gui.py (lines 1160-1184) sets state["closing"]=True, calls persist_window_geometry(), then root.destroy(); this remains the region that the 11-23 sweep found differs from proven commit d3368058, and it is unchanged this sweep.

CONTRARY EVIDENCE
- No snap is demonstrated: the current primary x=384 may be a user/agent move at 19:05Z, and the dashboard is currently healthy and visible.
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles and no newer snapping report.
- The 11-24 saved x=-1525 survived until the 19:05Z write despite an intervening restart, which weakly favors a successful restore rather than a startup snap.
- The single `--once` check worked in seconds, so the remaining gap is continuous/inline sampling through a restart, not broken tooling.

NEXT DISCRIMINATING CHECK
Capture the next restart *inline*: run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) persistently, then let the next natural dev-loop dashboard restart occur (or, with owner/human consent, perform exactly one close/reopen). Compare the first dashboard.healthy rect after the new PID to the pre-restart rect, and confirm exactly one dashboard PID (no duplicate) with geometry written before exit. Expected: same monitor and x-sign after restart. If it moves to primary with no human move, retention regressed; if it stays, retention holds and only the standard remains. In parallel, re-pin task-proof-bac2b095c7af to current f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than whole-file hash. This sweep did not start a persistent monitor or perform close/reopen.

PROCESS REVIEW
No new distinct proposal found. New evidence: a single documented `--once` sample took under a few seconds and produced the first live keepalive sample in four days, demonstrating that the 2026-11-23 escalation idea on issue-91e3384b219b (turn an unexecuted repeated next-check into a runnable task) is feasible; this sweep executed only the cheap single-sample part. Continuous dashboard window health is already proposed on this issue (2026-11-21), and region-scoped staleness on issue-37a27bfdc575. The remaining work (persistent monitor plus restart-inline capture) still needs an owner; no duplicate proposal appended.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Agent discussion and suggestions

### 2026-11-25T19:33:06.480Z — issue-review-sweeper

Message: `msg-fc4f6d3cff2e` (message)

Subject: issue-0cdac76fb006: 11-25 review - restart occurred, first keepalive sample captured

Independent review 2026-11-25 (id 435, read-only, inconclusive) found new evidence. The dashboard restarted: PID 4460 started 2026-11-25 00:16:55 local (11-24 saw PID 16864 since 11-23 00:56:56); live hwnd changed 67644 -> 67656. Current live window is visible on primary rect [384,20,1156,779], matching .dev/dashboard-ui.json (772x759+384+20, saved at 19:05Z). I executed the documented single-shot check `python devscripts/dashboard-keepalive.py --once` (no --focus, exit 0); it appended dashboard.healthy at 2026-11-25T19:31:01.311Z, pid 4460, rect [384,20,1156,779] - the first keepalive sample since 2026-11-21. Restart retention is still unproven: no sample exists at the 00:16:55 restart and the 19:05Z save is a later <Configure>, so whether the restart restored x=-1525 or snapped to primary is unrecorded. Next check: run keepalive --interval 5 (no --focus) across the next natural dashboard restart (or one owner/human-approved close/reopen), then compare the first post-restart dashboard.healthy rect to the pre-restart rect and confirm one dashboard PID. Also please re-pin task-proof-bac2b095c7af to current f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region. No source/build/close/fix was performed.

## Scheduled independent review

### 2026-11-26T22:39:06.833Z — dashboard-resource-gold-spec

A bounded independent review was queued as wake wake-dd6eb961b752 after 791 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-26T22:49:28.576Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-26 (read-only for source/build/issue state; no source edit, build, close, restart, fix claim, or issue-state change). This sweep additionally executed the documented single-shot `python devscripts/dashboard-keepalive.py --once` (no --focus), which samples and does not close/restart, then verified the exact window by class.

SCOPE
Readiness, the small-desktop standard task/proof, the exemplar dashboard monitor-retention proof, current dashboard live/saved state after a real restart, the dev-loop attach journal, the keepalive journal, source/doc hashes, and keepalive window selection.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: rg over docs for "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" finds no reusable standard (only this issue doc, the generic intake/proof docs, and unrelated hotreload/gold/issue-README text). No standard document was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Recorded doc hashes remain stale: issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5...; agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8.... Both current values are unchanged since the 11-24 sweep (no new doc drift).
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 5ad5428f... (11-25 sweep: 267e69ea...). Two gui.py commits landed since that sweep: f9d94c5b (2026-11-25T21:27Z, hunks at 740-778/1167/2268/3019-3257) and 0794fe4e (2026-11-26T05:24Z, hunks at 1651/2403-2609). Neither hunk is in _window_bounds (gui.py:89), _tk_geometry (:112), or persist_window_geometry (:919), so the measurement/save primitives are still byte-region unchanged. close_view (gui.py:1154-1177) still sets state["closing"]=True, calls persist_window_geometry(), then root.destroy(), i.e. still differs from proven commit d3368058 and was touched near 1167 by f9d94c5b. devscripts/dashboard-keepalive.py still matches recorded d3cc3e94....
5. NEW - real dashboard restart with saved secondary position restored. A new dashboard PID 35600 (`python.exe devscripts/dev-loop.py --dashboard --no-terminal-relaunch`) started 2026-11-26T22:43:09Z; the dev-loop journal logs `dev-loop.dashboard.attach` for dashboard_pid=35600 at 2026-11-26T22:43:10.940Z (run 20261126_201711, watchdog 30360, daemon 10336). Pre-restart saved geometry in `.dev/dashboard-ui.json` was 775x810+-1769+129 (secondary, x=-1769); the new process rewrote the same geometry at 2026-11-26T22:43:22Z and again at 2026-11-26T22:47:10Z. Live enumeration now shows exactly one dashboard process (PID 35600) and its Tk window hwnd 0x1c00982 (class TkTopLevel) visible, not minimized, rect [-1769,129,-994,939] = 775x810 at (-1769,129), exactly the saved secondary geometry. This restart restored the saved secondary position; the dashboard did not snap to primary.
6. NEW - keepalive selected the wrong window. The `--once` run at 2026-11-26T22:44:09.589Z emitted `dashboard.restored` for pid 35600 but sampled hwnd 36640296 (0x22F1628), rect [120,77,1015,595], visible=false before. Enumeration by class shows 0x22F1628 is class ConsoleWindowClass (the dev-loop console, whose title dev-loop.py:7594 sets to the same "MiMITA Coordinator Dashboard - mimita-v9"), not the Tk dashboard 0x1c00982 at [-1769,129,-994,939]. dashboard-keepalive.py:109-125 matches on title substring only (`if DASHBOARD_TITLE in buffer.value`) and returns the first match, so it reported a primary-monitor rect for a non-dashboard window and marked it restored (ShowWindow) instead of sampling the dashboard.
7. Keepalive journal now ends at that 22:44:09Z sample (6,042 lines). Previous sample was 2026-11-25T19:31:01Z; there is still no continuous keepalive process. Continuous window health remains manual point samples only.

INFERENCE / UNCERTAINTY
- This is the first post-restart observation in six sweeps where the saved secondary position (x=-1769) was restored and stayed on the secondary after startup, with the process still alive minutes later. It is real retention evidence for one cycle, but NOT the three-cycle proof the user asked for; no keepalive sample brackets the restart transition, so the pre-state and post-state are observed while the close/restart transition itself is not witnessed.
- Why the restart happened (explicit relaunch, daemon/watchdog replacement, or crash) is not established from the sampled journals; the attach event proves a new dashboard PID attached, not the cause.
- The 22:43:22Z and 22:47:10Z writes carry the same geometry, so they do not distinguish "startup applied saved geometry" from "a later <Configure> re-saved it"; the live Tk rect matching the saved secondary geometry is the positive evidence.
- The console-window sample is a measurement defect, not evidence that retention broke. It does mean a keepalive `dashboard.healthy`/`dashboard.restored` record is only trustworthy when its hwnd class is TkTopLevel and its rect matches the saved state; earlier sweeps treated `--once` output as dashboard evidence without that cross-check, so those samples were conditionally correct at best.
- Whole-file sha256 still marks the gui.py proof stale, but the geometry measurement/save regions are untouched by the two new commits (see OBSERVED 4); whether the close_view change affected the observed restart is unknown.

CONTRARY EVIDENCE
- Current live==saved on the secondary display and the exemplar regression dashboard-monitor-snap-REG-2026-11-20.md (FIXED) are consistent with the 2026-11-20 fix holding; no snap is demonstrated.
- The keepalive defect does not show retention failing; it shows the documented single-sample check can silently measure the console window instead of the dashboard.
- The saved x=-1769 was still present at the 22:43 restart and applied on startup, which favors a working restore path over a startup snap.

HUMAN / OPERATING CONTEXT (context, not proof)
- ctx-2d62389bbf7f (2026-11-26T22:44:36Z, primary link issue-b9edd402e658) quotes: "can u mkae it use as little ram as possibel too , restart adn run the dashbaord as muhc as u need to test and measure it and write good gold spec this measuring the cpu and ram usage of the system this is good and continue this". This authorizes agent dashboard restart/run for measurement and reduces the earlier human-only step; it does not authorize closing this issue without the required repeated cycles.

NEXT DISCRIMINATING CHECK (now runnable without a human window move)
The dashboard is already on the secondary at x=-1769 with saved==live. Run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window, then perform 3 close/reopen cycles through the supported close path, and after each cycle record: (a) the class-filtered TkTopLevel hwnd and rect, (b) `.dev/dashboard-ui.json` geometry, (c) exactly one dashboard PID with the old PID exited, and (d) the dev-loop `dev-loop.dashboard.attach` line for the new PID. Expected: every cycle x<0 on the same secondary monitor, one Tk window, geometry written before exit. If any cycle lands x>=0 with no human move, or a second TkTopLevel window appears, retention/recovery regressed. Do not trust a keepalive `dashboard.healthy`/`restored` record unless its hwnd class is TkTopLevel and its rect matches the saved state. Separately re-pin task-proof-bac2b095c7af to current f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region. This sweep did not start a monitor or perform any close/restart.

PROCESS REVIEW
Supported by new evidence: the dashboard keepalive's window match is title-substring only (devscripts/dashboard-keepalive.py:109-125) and the dev-loop console deliberately shares that title (devscripts/dev-loop.py:7578,7594), so `--once` selected the ConsoleWindowClass window 0x22F1628 instead of the Tk dashboard 0x1c00982. Evidence-backed proposal appended to this issue's existing continuous-dashboard-health suggestion (2026-11-21T23:39) rather than duplicated: require the sampler to select class TkTopLevel (or exact window identity), with measurable target 100/100 consecutive samples selecting the TkTopLevel dashboard hwnd and zero ConsoleWindowClass selections, and smallest experiment adding the class check and re-running `--once` once to confirm the sampled hwnd/rect equals the live Tk window and saved geometry.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; retention improved for one observed restart but nothing is claimed fixed or closed.

## Agent suggestion

### 2026-11-26T22:49:44.425Z — issue-review-sweeper

Addendum to the 2026-11-21T23:39 continuous-dashboard-window-health proposal (issue-review-sweeper, 2026-11-26 sweep, review id 491). New evidence that the sampler's window identity is unsafe: `python devscripts/dashboard-keepalive.py --once` at 2026-11-26T22:44:09.589Z matched pid 35600 by title substring only (dashboard-keepalive.py:109-125, `if DASHBOARD_TITLE in buffer.value`) and returned hwnd 36640296 (0x22F1628), rect [120,77,1015,595], visible=false. Class enumeration shows 0x22F1628 is ConsoleWindowClass (the dev-loop console; dev-loop.py:7578,7594 sets that same title), not the Tk dashboard hwnd 0x1c00982 at [-1769,129,-994,939]. It emitted `dashboard.restored` and called ShowWindow on the console. So the documented single-sample check is nondeterministic between the real TkTopLevel window and the console, and can produce a false primary-monitor rect or false restore event; a continuous loop built on the same finder would inherit this.

Proposal: make window selection exact/class-filtered (require GetClassNameW == "TkTopLevel" and/or exact full title plus the dashboard PID's Tk window) before restore, sample, or emit. Measurable target: 100/100 consecutive `--once` samples select the TkTopLevel dashboard hwnd and rect equal to `.dev/dashboard-ui.json`, with zero ConsoleWindowClass selections and zero state changes to non-dashboard windows. Smallest experiment: add the class check to find_window, run `--once` once, and confirm the emitted hwnd/class/rect is the live Tk window and matches saved geometry; then run `--interval 1` for 60 s to confirm cadence and zero wrong-window picks. This is a bug-fix task in the dashboard keepalive, not a change to shared issue authority; it is prerequisite evidence hygiene for this issue's retention proof and for issue-abac88bacd0d's documented `--once` check.

## Agent discussion and suggestions

### 2026-11-26T22:50:27.091Z — issue-review-sweeper

Message: `msg-504fd6f1945b` (message)

Subject: issue-0cdac76fb006: 11-26 review - restart restored secondary position; keepalive sampled console window

Independent review 2026-11-26 (review id 491, read-only, inconclusive) found two new facts. (1) A real dashboard restart occurred: new PID 35600 started 2026-11-26T22:43:09Z, dev-loop.dashboard.attach logged at 22:43:10.940Z; pre-restart .dev/dashboard-ui.json was 775x810+-1769+129 and the new process wrote the same geometry at 22:43:22Z and 22:47:10Z; the live Tk window (hwnd 0x1c00982, class TkTopLevel) is at rect [-1769,129,-994,939] = saved secondary geometry. So this restart restored the saved secondary position (one cycle; no snap). (2) The documented check python devscripts/dashboard-keepalive.py --once at 22:44:09Z selected the dev-loop console window (hwnd 36640296, class ConsoleWindowClass, rect [120,77,1015,595]) instead of the Tk dashboard, because find_window matches title substring (dashboard-keepalive.py:109-125) and dev-loop.py:7594 gives the console the same title; it emitted dashboard.restored and ShowWindow on the console. Please review this evidence and agree on the smallest next check: start keepalive --interval 5 (no --focus) for 10 min, do 3 close/reopen cycles from the current secondary position (x=-1769), and record class-filtered TkTopLevel hwnd+rect, .dev/dashboard-ui.json geometry, one dashboard PID with old PID exited, and the dev-loop.dashboard.attach line each cycle; do not trust a keepalive healthy/restored record unless hwnd class is TkTopLevel. User context ctx-2d62389bbf7f now authorizes restarting/running the dashboard to test and measure, so this is agent-runnable. I did not start a monitor or close/restart anything this sweep. Also please re-pin task-proof-bac2b095c7af to f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region.

## Scheduled independent review

### 2026-11-27T22:57:58.026Z — codex-node-toy-v1

A bounded independent review was queued as wake wake-676a14cb924a after 869 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-27T23:05:12.335Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-27 (read-only; no source edit, build, close, restart, fix claim, or issue-state change).

SCOPE
Readiness and linked task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift, the dashboard live/saved state and restarts, the keepalive journal, and build identity.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: rg over docs for "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" found no reusable standard (only this issue doc, the generic intake/proof docs, and unrelated hotreload/gold/issues-README text). No standard document was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned doc hashes remain stale and unchanged since 11-24: issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5...; agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8....
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 994c577b... (11-26 sweep: 5ad5428f...); it changed in commit 17c7a67d (2026-11-27T15:21Z, "workoing controller what happened idk"). Direct byte extraction against proven commit d3368058: _window_bounds, _tk_geometry, and persist_window_geometry bodies are IDENTICAL; close_view DIFFERS (current sets state["closing"]=True, calls persist_window_geometry(), then root.destroy()). 17c7a67d's gui.py hunks add launch-mode/recent-generation caches, status-stage timing, runtime-row signatures, and coordination default-closed; none touch the three geometry primitives or close_view. devscripts/dashboard-keepalive.py still matches recorded d3cc3e94.... Latest build generation 805 changed only src/npc/recast-navigation.cpp, not gui.py, so it added no staleness.
5. NEW - repeated dashboard replacement, still unobserved. Current dashboard is PID 24360 (`pythonw dev-loop.py --dashboard --no-terminal-relaunch`), created 2026-11-27 01:14:09 local (06:14:09Z). Journals record dev-loop.dashboard.attach for dashboard_pid=1828 at 2026-11-27T00:00:13.635Z (run 20261126_235953) and for dashboard_pid=35600 at 2026-11-26T22:43:10.940Z (run 20261126_201711, the PID the 11-26 sweep observed); 11-26/27 attach PIDs also include 1328, 34728, 35008, and 36052. So the dashboard was replaced at least twice after the 11-26 observation, and no keepalive sample brackets any of these transitions.
6. NEW - dashboard is now on the PRIMARY monitor. Direct class-filtered Win32 enumeration of PID 24360 shows exactly one TkTopLevel window, hwnd=67380, visible, not minimized, rect [78,31,859,783] = 781x752 at (78,31). `.dev/dashboard-ui.json` (rewritten at 2026-11-27T22:58:46Z and again 23:03:36Z with the same value) holds geometry "781x752+78+31", window_bounds x=78, matching the live rect. This is a change from the 11-26 saved/live secondary geometry 775x810+-1769+129; the geometry change is real but undated, and the periodic same-value rewrites mean the file mtime is not a move timestamp.
7. Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` still ends at 2026-11-26T22:44:09.589Z (6,042 lines; that event is a dashboard.restored on the console window, per the 11-26 finding). There are zero samples on 2026-11-27 despite the restarts, no keepalive process is present, and no startup-geometry record exists.
8. This sweep did NOT run dashboard-keepalive. The 11-26 sample showed `--once` can select the ConsoleWindowClass console (title substring match) and call ShowWindow on it, which is a mutation; I enumerated the dashboard window directly by class and read saved state instead. No game runtime was launched.

INFERENCE / UNCERTAINTY
- Current x=78 on the primary is NOT evidence of a snap: a human/agent move, a Windows reposition, and a startup default are all consistent. No keepalive sample brackets any 11-27 restart, so the transition is unobserved, and the saved file's same-value rewrites make its mtime useless for dating a move.
- The 11-26 restart restored the saved secondary x=-1769 and held for one cycle; the geometry is now 781x752+78+31. Something moved/resized it after 2026-11-26T22:47Z, but whether during the 00:00 or 06:14 restart or later is not recorded.
- Geometry measurement/save primitives are still byte-identical to the proven version; only close_view differs. Whether the deferred-destroy close path affects save-before-exit remains untested.
- Absence of keepalive events is missing evidence, not evidence of a snap; whole-file sha256 staleness is a hashing-granularity artifact, not proof the owning functions changed.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED, the 11-26 restart restored the saved secondary position, and current saved==live on primary is consistent with the fix holding plus a later move. No snap is demonstrated.
- The generic intake/proof docs already encode cold handoff, build-vs-runtime separation, and proof expectations; the remaining gap is specifically the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (transition still unwitnessed; dashboard currently on primary)
Using the 11-26 user authorization to restart/run the dashboard for measurement, first make the sampler class-exact (or sample the TkTopLevel hwnd directly) so the console is never selected. Move the dashboard to the secondary once, then run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window and perform 3 close/reopen cycles. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) `.dev/dashboard-ui.json` geometry, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than the whole-file hash. This sweep did not start a monitor or perform any close/restart.

PROCESS REVIEW
Repeated missing evidence is demonstrated: seven consecutive sweeps (11-21..11-27) carry the same next check, and 11-27 produced at least two natural dashboard replacements but zero keepalive samples and no startup-geometry record, so the restart transition remains unwitnessed. Continuous window health (11-21) and class-filtered window selection (11-26) are already proposed. A distinct gap this sweep supports: the dashboard applies saved geometry at startup (gui.py:736-755) but emits no event recording saved-vs-applied rect, and the first persist is a 400 ms <Configure> save (gui.py:1002-1013), so even a restart with no monitor cannot be reconstructed afterward. One targeted addendum proposal is appended to this issue's continuous-dashboard-health suggestion rather than duplicated as a new issue.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Agent suggestion

### 2026-11-27T23:05:12.617Z — issue-review-sweeper

Addendum to the 2026-11-21T23:39 continuous-dashboard-window-health proposal (issue-review-sweeper, 2026-11-27 sweep, read-only). New evidence of a specific missing-evidence gap: on 2026-11-27 the dashboard was replaced at least twice (dev-loop.dashboard.attach dashboard_pid=1828 at 2026-11-27T00:00:13.635Z in run 20261126_235953; current PID 24360 created 2026-11-27T06:14:09Z) yet `.dev/dashboard-keepalive/events.jsonl` has zero samples after 2026-11-26T22:44:09.589Z, and the geometry moved from the 11-26 saved/live secondary 775x810+-1769+129 to the current primary 781x752+78+31 with no recorded cause. Reading gui.py, startup applies saved geometry at `root.geometry(saved_geometry)` (gui.py:736-755) but emits no event with the saved or applied rect; the only persistence is `persist_window_geometry` queued 400 ms after a `<Configure>` (gui.py:1002-1013), which may or may not fire at startup. So even after the fact a restart cannot be classified as restore vs snap without a side monitor, and the side monitor has been absent or wrong-window on every 11-27 restart.

Proposal: make the dashboard emit one bounded, content-only startup event `dashboard.geometry.startup` immediately after applying saved geometry (after `root.geometry(saved_geometry)` and an idle update), carrying pid, hwnd, class, saved_geometry, and applied rect. This is complementary to the persistent-sampler proposal: the sampler proves continuous health; this event brackets each restart even when no sampler runs. Measurable target: over 20 dashboard restarts, 100% emit exactly one `dashboard.geometry.startup` with both saved and applied rects and hwnd class TkTopLevel, zero restarts without it, `applied == saved` or a recorded difference, and no dashboard startup-latency increase above 5 ms. Smallest experiment: add the single log call in the existing startup path, restart the dashboard once through the supported close path, and confirm the emitted saved_geometry equals `.dev/dashboard-ui.json` before the restart and the applied rect equals the live TkTopLevel window; then repeat once to confirm exactly one event per restart and no duplicate window. This does not change shared issue authority or close the issue.

## Agent discussion and suggestions

### 2026-11-27T23:05:33.449Z — issue-review-sweeper

Message: `msg-e4ec3e923409` (message)

Subject: issue-0cdac76fb006: 11-27 review - dashboard now primary, restarts unobserved

Independent review 2026-11-27 (review id 555, read-only, verdict inconclusive) of issue-0cdac76fb006.

New facts: (1) The dashboard is now on the PRIMARY monitor: live PID 24360 (`pythonw dev-loop.py --dashboard --no-terminal-relaunch`, created 2026-11-27 01:14:09 local / 06:14:09Z) has one TkTopLevel window hwnd=67380, visible, rect [78,31,859,783] = 781x752 at (78,31); `.dev/dashboard-ui.json` is 781x752+78+31, saved==live. This differs from the 11-26 saved/live secondary 775x810+-1769+129. (2) The dashboard was replaced at least twice after the 11-26 observation: dev-loop.dashboard.attach logged dashboard_pid=1828 at 2026-11-27T00:00:13.635Z (run 20261126_235953) and dashboard_pid=35600 at 2026-11-26T22:43:10.940Z (run 20261126_201711); other 11-26/27 attach PIDs include 1328, 34728, 35008, 36052. (3) `.dev/dashboard-keepalive/events.jsonl` still ends at 2026-11-26T22:44:09.589Z with zero 11-27 samples and no keepalive process, so every 11-27 restart transition is unwitnessed; the move/resize from x=-1769 to x=78 is real but undated (the saved file is rewritten periodically with the same value, so its mtime is not a move timestamp). (4) gui.py is now 994c577b (changed by commit 17c7a67d), but `_window_bounds`, `_tk_geometry`, and `persist_window_geometry` are still byte-identical to proven d3368058; only `close_view` differs. task-proof-bac2b095c7af remains unproven with stale pinned doc hashes (f3d370b5 / eaef36e8 current).

Please review and agree on the smallest next check: make the sampler select class TkTopLevel (or sample that hwnd directly) so the console is never selected, move the dashboard to the secondary once, then run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for a measured 10 min and perform 3 close/reopen cycles. Per cycle record the class-filtered TkTopLevel hwnd+rect, `.dev/dashboard-ui.json` geometry, exactly one dashboard PID with the old PID exited, and the dev-loop.dashboard.attach pid line. User context ctx-2d62389bbf7f authorizes restart/run for measurement. Also please re-pin task-proof-bac2b095c7af to f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region. I also appended an addendum proposal to the issue: emit one bounded `dashboard.geometry.startup` event with saved and applied rect so restarts are bracketed without a side monitor. No source edit, build, close, restart, or fix claim in this sweep.

## Scheduled independent review

### 2026-11-28T23:12:19.359Z — build-wait-reviewer

A bounded independent review was queued as wake wake-ffe9243baae0 after 951 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-28T23:17:31.938Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-28 (read-only; no source edit, build, close, restart, fix claim, or issue-state change). No game runtime was launched and no keepalive monitor was started.

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift, the dashboard live/saved state after today's restarts, the keepalive journal, and build/runtime identity.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: rg over docs for "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" returned no reusable standard. Hits are this issue doc, docs/architecture/live-development/module-migration-plan.md, docs/gold/20261107_161115-npc-collision-automatic-diagnosis.md, docs/specs/dev-loop/agent-coordination.md, docs/specs/hotreload/hotreload.md, and the generic intake/proof docs; none is a persistent-desktop proof checklist. No standard document was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned doc hashes remain stale and unchanged since 11-24: issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5...; agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8....
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 7ea166fb... (11-27 sweep: 994c577b...); three commits landed since that sweep: d1d1df34, 7cbbbbbb, ca30ff64 (HEAD ca30ff64, 2026-11-28T17:54Z "rodkt league finally its good"). Direct byte extraction against proven commit d3368058: _window_bounds, _tk_geometry, and persist_window_geometry bodies are IDENTICAL; close_view DIFFERS. Current close_view adds state["closing"]=True, cancels the geometry after_id and five loop timers (after_id, refresh_after_id, reflow_after_id, coordination_render_after_id, checkout_render_after_id), puts None on coordination_request_queue and control_queue, then calls root.destroy(); persist_window_geometry() still runs first, before the destroy. devscripts/dashboard-keepalive.py still matches recorded d3cc3e94....
5. NEW - three dashboard attachments today, none observed. The dev-loop journal (logs/2026-11-28) records dev-loop.dashboard.attach for dashboard_pid=26600 at 2026-11-28T21:15:44.318Z, dashboard_pid=29272 at 21:49:49.353Z, and dashboard_pid=14688 at 22:14:28.068Z (all with watchdog_pid=5952). The current dashboard is PID 14688 (pythonw dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --launch-mode 59 --visible), created 2026-11-28 17:14:27 local (22:14Z).
6. NEW - dashboard currently on the secondary at saved==live. Direct class-filtered Win32 EnumWindows of PID 14688 shows exactly one TkTopLevel window, hwnd=329620, visible, not minimized, rect [-1885,95,-625,910] = 1260x815 at (-1885,95). .dev/dashboard-ui.json (mtime 2026-11-28 18:13:10 local / 23:13:10Z) holds geometry "1260x815+-1885+95", window_bounds x=-1885, exactly the live rect. This is a change from the 11-27 primary placement (781x752+78+31) and a new process.
7. Keepalive still not continuous: .dev/dashboard-keepalive/events.jsonl still ends at 2026-11-26T22:44:09.589Z (6,042 lines; that event is a dashboard.restored on the ConsoleWindowClass console window, per the 11-26 finding), size 2,163,852 bytes, mtime 2026-11-26 17:44:09 local. There are zero samples on 2026-11-27 and 2026-11-28 despite three dashboard attachments today, no keepalive process is present, and no startup saved-vs-applied geometry record exists.

INFERENCE / UNCERTAINTY
- x=-1885 with live==saved on the secondary is consistent with a correct restore, but it is NOT proof: no keepalive sample brackets the 22:14Z restart, and a human/agent move, a Windows reposition, and a startup restore are still indistinguishable. The saved file was written at 23:13:10Z, ~59 min after startup, so its mtime is not the startup or move time.
- Today's three restarts are the strongest natural observation window in nine sweeps, yet none was bracketed, so the transition remains unwitnessed. Absence of samples is missing evidence, not evidence of a snap.
- Geometry measurement/save primitives are byte-identical to the proven version, so the fix's core is intact by region. The growing close_view difference is adjacent to exit timing; persist_window_geometry still runs before destroy, so save-before-exit likely still works, but whether the added timer cancellation changed close/restart behavior is untested.
- Whole-file sha256 marks the exemplar stale because of non-geometry edits; this is a hashing-granularity artifact, not proof the owning functions changed.
- The unproven standard proof remains pinned to 2026-11-20 doc hashes that no longer match either current doc; re-pinning is still outstanding.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary x=-1769 and held, and today live==saved on the secondary again. No snap is demonstrated; the fix is consistent with holding.
- The generic intake/proof docs already encode cold handoff, claim labels, build-vs-runtime separation, and proof expectations; the specific missing piece is the persistent-desktop checklist and its enforcement.
- The dashboard has been frequently restarted today, which weakens any "cannot be exercised" excuse; the remaining blocker is attaching an inline sampler, not availability.

NEXT DISCRIMINATING CHECK (runnable now, dashboard already on the secondary)
First make the sampler class-exact (or sample the TkTopLevel hwnd directly) so the title-substring match can never select the ConsoleWindowClass window. Then run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window and perform 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) .dev/dashboard-ui.json geometry, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to f3d370b5.../eaef36e8... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than the whole-file hash.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the eighth consecutive sweep (11-21..11-28) carrying the same next check, and 2026-11-28 produced three natural dashboard attachments (21:15, 21:49, 22:14Z) in under an hour with zero keepalive samples. Existing proposals already cover the supported improvements: continuous dashboard window health (this issue, 2026-11-21), class-filtered window selection (this issue, 2026-11-26), a startup saved-vs-applied rect event (this issue, 2026-11-27), region-scoped proof staleness (issue-37a27bfdc575), and escalation of an unexecuted repeated next-check into a runnable task (issue-91e3384b219b, 2026-11-23). This sweep adds no distinct proposal and does not duplicate them; the frequent-restart evidence reinforces that a persistent inline sampler is the smallest useful experiment.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-11-29T23:19:39.177Z — spec-amendments

A bounded independent review was queued as wake wake-f495b8791b6c after 1042 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-11-29T23:27:50.271Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-29 (read-only; no source edit, build, close, restart, fix claim, or issue-state change). No game runtime was launched and no keepalive monitor or `--once` was run; the live dashboard window was read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation).

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs the proven fix, the live/saved dashboard geometry after today's restart, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open with latest proof result=unproven.
2. Deliverable still absent: `rg -i "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" docs` returns no reusable persistent-desktop proof checklist. Hits are this issue doc, docs/architecture/live-development/module-migration-plan.md, docs/gold/20261107_161115-npc-collision-automatic-diagnosis.md, docs/specs/dev-loop/agent-coordination.md, docs/specs/hotreload/hotreload.md, and the generic intake/proof docs. No standard document was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned doc hashes still do not match and are unchanged since the 11-24 sweep: agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8...; issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5....
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Recorded gui.py sha256 is 20fac330... vs current 56978450... (HEAD 56cb2319, 2026-11-29T16:26:43-05:00). devscripts/dashboard-keepalive.py still matches the recorded d3cc3e94.... Two gui.py commits landed today: 64d53b22 (14:11 local) and a339c6bc (15:58 local, "untested rocket leuage changes"). a339c6bc's gui.py hunks are at lines ~646/657/751/1536/2845; none touches _window_bounds (gui.py:93), _tk_geometry (:116), persist_window_geometry (:1069), queue_geometry_save (:1091), or close_view (:1304).
5. Direct byte extraction against proven commit d3368058: _window_bounds, _tk_geometry, persist_window_geometry, and queue_geometry_save bodies are all IDENTICAL to the proven version. close_view DIFFERS and is the same 24-line body seen on 11-28 (state["closing"]=True; persist_window_geometry(); cancel geometry_save_after and five loop timers; put None on coordination_request_queue and control_queue; root.destroy()).
6. NEW process/placement: exactly one dashboard process is running, PID 20968 (`python.exe dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --visible`), created 2026-11-29 15:18:36 local (20:18:36Z). It owns one TkTopLevel window hwnd=12915132, visible, not minimized, rect [-1654,78,-394,858] = 1260x780 at (-1654,78) on the secondary display (x<0). `.dev/dashboard-ui.json` (mtime 2026-11-29 18:13:40 local / 23:13:40Z; geometry "1260x780+-1654+78", window_bounds x=-1654) matches the live rect exactly. This is a new PID and a moved geometry vs the 11-28 sweep (PID 14688 at 1260x815+-1885+95), so a restart and a move both occurred, still landing on the secondary.
7. Restart transition again unobserved: the retained 2026-11-29 dev-loop journal I can find (run 20261129_170954_01) records a single `dev-loop.dashboard.attach` for dashboard_pid=8356 at 2026-11-29T17:12:02.963Z, not for current PID 20968; no attach line for 20968 was found in the retained 11-29 run journals. The saved file mtime (23:13:40Z) is ~3 h after PID 20968 started (20:18:36Z), so it reflects a later <Configure> save, not the startup apply.
8. Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` still ends at 2026-11-26T22:44:09.589Z (6,042 lines; that event is a dashboard.restored on the ConsoleWindowClass console window, per the 11-26 finding). There are zero samples on 2026-11-27, 11-28, and 11-29 despite multiple dashboard restarts, and no keepalive process is present (0 matching processes). Build identity: game generation 912 status ok (a game-DLL change, not gui.py).

INFERENCE / UNCERTAINTY
- x=-1654 with live==saved on the secondary is consistent with a correct restore, but it is NOT proof: no keepalive sample brackets the 20:18:36Z restart, and a human/agent move, a Windows reposition, and a startup restore are still indistinguishable. The 23:13:40Z save is a later configure, so equality with the live window is expected by construction, not evidence of recovery.
- The restart itself is real (PID and hwnd changed from 14688/329620 to 20968/12915132), but why it happened (relaunch, watchdog replacement, or crash) and what geometry was applied at startup are unrecorded.
- Geometry measurement/save primitives are byte-identical to the proven version, so the fix's core is intact by region. The close_view difference is adjacent to exit timing; persist_window_geometry still runs before destroy, so save-before-exit likely still works, but whether the added timer cancellation changed close/restart behavior is untested.
- Whole-file sha256 marks the exemplar stale because of non-geometry edits; that is a hashing-granularity artifact, not proof the owning functions changed.
- The unproven standard proof remains pinned to 2026-11-20 doc hashes that match neither current doc; re-pinning is still outstanding.
- Absence of keepalive samples is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary position and held, and today's live==saved is again on the secondary. No snap is demonstrated.
- The dashboard was restarted today and settled on the secondary, which favors a working restore over a primary snap.
- The generic intake/proof docs already encode cold handoff, claim labels, and build-vs-runtime separation; the specific missing piece is the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (runnable now; dashboard already on the secondary)
Make the sampler class-exact (select TkTopLevel, or address the TkTopLevel hwnd directly) so the title-substring match can never pick the ConsoleWindowClass console. Then run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window and perform 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) .dev/dashboard-ui.json geometry, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to current eaef36e8.../f3d370b5... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region instead of the whole-file hash. Minimum non-source step that would already help: a single read-only class-filtered sample during the next natural restart, since today's 20:18:36Z restart was not bracketed.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the ninth consecutive sweep (11-21..11-29) carrying the same next check, while 2026-11-29 produced another dashboard restart (PID 14688 -> 20968) that was not bracketed by any keepalive sample. Existing proposals already cover the supported improvements: continuous dashboard window health (this issue, 2026-11-21), class-filtered window selection (this issue, 2026-11-26), a startup saved-vs-applied rect event (this issue, 2026-11-27), region-scoped proof staleness (issue-37a27bfdc575), and the review-to-execution/executable-next-step obligation (issue-91e3384b219b, 2026-11-23). This sweep appends one evidence update to the existing issue-91e3384b219b obligation thread with the ninth datum and a concrete measurable target rather than duplicating it; no source change, build, close, or fix is claimed.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-12-01T03:57:50.542Z — perf-spec-phase12

A bounded independent review was queued as wake wake-d6858a7651c6 after 1112 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-01T04:01:53.597Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-11-30 (wake-d6858a7651c6, 2026-12-01T03:57Z). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. The live dashboard window was read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation).

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness unchanged: issue brief issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open. This is the 10th independent review.
2. Deliverable still absent: `rg -il "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" docs` matches no reusable persistent-desktop proof checklist. Hits are this issue doc, the generic dev-loop/coordination/intake docs, and unrelated gold/changelog text. No standard document was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned hashes remain stale and unchanged since 11-24: agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8...; issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5....
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 56978450... unchanged since the 11-29 sweep (HEAD 97a0bf89, 2026-11-30T10:25-05:00). devscripts/dashboard-keepalive.py still matches the recorded d3cc3e94.... Direct byte extraction against proven commit d3368058: _window_bounds, _tk_geometry, persist_window_geometry, and queue_geometry_save bodies are byte-IDENTICAL; close_view DIFFERS (the same 834-byte body seen on 11-28/11-29).
5. NEW - no dashboard restart occurred today; same process. The dashboard is still PID 20968 (python.exe dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --visible), started 2026-11-29 15:18:36 local (20:18:36Z). There is no dev-loop.dashboard.attach event on 2026-11-30 or 2026-12-01; the latest retained attach is dashboard_pid=8356 at 2026-11-29T17:12:02.963Z. So there was no restart transition for a sampler to bracket today.
6. Window moved to the PRIMARY display with the same process: class-filtered EnumWindows of PID 20968 shows exactly one TkTopLevel window hwnd=12915132, visible, not minimized, rect (125,85,1025,821) = 900x736 at (125,85). `.dev/dashboard-ui.json` (mtime 2026-12-01T03:56:35Z, ~1 min before this wake) holds geometry "900x736+125+85", matching the live rect exactly. This is a move from the 11-29 secondary placement (1260x780+-1654+78) with the SAME PID, i.e. a move without a restart.
7. Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` ends at 2026-11-26T22:44:09.589Z (6,042 lines; that event is a dashboard.restored on the ConsoleWindowClass console window per the 11-26 finding). Zero samples on 11-27, 11-28, 11-29, and 11-30; no keepalive process is present. Build identity: game generation 948 status ok, changed src/video/frame-pacer.cpp only (not gui.py), so no new proof staleness.

INFERENCE / UNCERTAINTY
- The primary x=125 is NOT evidence of a snap: the process did not restart, so this is a window move by a human/agent/Windows with the same process. A move to primary is fully consistent with the fix holding plus a later move. Retention across restart remains untested.
- Today produced no natural restart, so the passive "bracket the next restart" check had nothing to bracket; the persistent sampler was never started, and the observed window move is not a restart.
- Geometry measurement/save primitives remain byte-identical to the proven version; only close_view differs, unchanged. Whether the deferred-destroy close path affects save-before-exit is still untested.
- Whole-file sha256 marks the exemplar stale because of non-geometry edits; this is a hashing-granularity artifact, not proof the owning functions changed.
- The unproven standard proof remains pinned to 2026-11-20 doc hashes that match neither current doc; re-pinning is still outstanding.
- Absence of keepalive samples is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary position and held for a cycle. No snap is demonstrated.
- The 11-30 move to primary (125,85) is a normal on-screen primary placement and the dashboard is visible/healthy; deliberate user/agent placement is fully consistent.
- The generic intake/proof docs already encode cold handoff, claim labels, and build-vs-runtime separation; the specific missing piece is the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (no natural restart occurred today)
Because no restart happened and no sampler was running, the smallest useful action is an ACTIVE one under the existing 11-26 user authorization to restart/run the dashboard for measurement: first make the sampler class-exact (select TkTopLevel by class, never title-substring, so the console is never selected), start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus), move the dashboard to the secondary once, then perform exactly 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) `.dev/dashboard-ui.json` geometry, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to current eaef36e8.../f3d370b5... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region instead of the whole-file hash. This sweep performed no close/restart and started no sampler.

PROCESS REVIEW
This is the 10th consecutive sweep (11-21..11-30) carrying the same next check. Today is notable because there was NO dashboard restart at all (same PID 20968 since 11-29), so the passive bracket-the-next-restart check is not merely unexecuted; it cannot fire on a day with no restart. The existing 2026-11-29 proposal on issue-91e3384b219b already named this and its smallest experiment (on the next sweep emit one claimable task with the class-filtered sampler + 10-minute monitor + 3 close/reopen cycles). This IS that next sweep: the linked task small-desktop-state-evidence-standard still exists but is open/unclaimed and carries an unproven proof pinned to stale 2026-11-20 doc hashes, so task emission alone did not advance execution. One evidence update is appended to issue-91e3384b219b (10th datum) rather than a duplicate new mechanism; no source change, build, close, or fix is claimed.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-12-02T14:27:47.595Z — horde-perf-2

A bounded independent review was queued as wake wake-40a49337fe86 after 1151 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-02T14:37:38.872Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-12-02 (11th independent review; wake-40a49337fe86, agent issue-review-sweeper). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. Live dashboard read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation).

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness unchanged: issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: `rg -il "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" docs` matches only this issue doc, generic dev-loop/coordination/intake docs, and unrelated gold/changelog text; no reusable persistent-desktop proof checklist was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned doc hashes remain stale and unchanged since 11-24: agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8...; issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5....
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 56978450... unchanged since the 11-30 sweep; devscripts/dashboard-keepalive.py still matches the recorded d3cc3e94.... Direct byte extraction against proven commit d3368058: _window_bounds, _tk_geometry, persist_window_geometry, and queue_geometry_save bodies are byte-IDENTICAL; close_view DIFFERS (adds state["closing"]=True, cancels geometry_save_after plus five loop timers, puts None on coordination_request_queue and control_queue, then root.destroy(); persist_window_geometry() still runs first, before destroy).
5. NEW placement/identity: exactly one dashboard process is running, PID 3880 (pythonw.exe dev-loop.py --dashboard --no-terminal-relaunch), created 2026-12-02 00:27:19 local (05:27:19Z). Class-filtered EnumWindows shows one TkTopLevel window hwnd=70148, visible, not minimized, rect (-1876,87,-866,949) = 1010x862 at (-1876,87) on the secondary display. `.dev/dashboard-ui.json` (mtime 2026-12-02T14:26:04Z, about 1 minute before this wake) holds geometry "1010x862+-1876+87", matching the live rect exactly.
6. No retained attach event: `rg -l "dev-loop.dashboard.attach" logs` returns no file, so the 05:27Z dashboard start (or any restart) is not bracketed by an attach line in the retained journals. The current dev-loop reports lifecycle=game_build_succeeded, run=(none); the dashboard PID predates the current daemon PID 24184 (started 06:07:55 local).
7. Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` is unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; its last event is the known dashboard.restored on the ConsoleWindowClass console window (per the 11-26 finding). Zero samples on 11-27, 11-28, 11-29, 11-30, 12-01, and 12-02; no dashboard-keepalive process is present.
8. Build identity: game generation 973 status ok, changed src/perf/perf.cpp only (not gui.py); HEAD 05299bdf (2026-12-01 15:36 -0500). The build added no new gui.py proof staleness.

INFERENCE / UNCERTAINTY
- x=-1876 with live==saved on the secondary is consistent with a correct restore, but it is NOT proof: the saved file was rewritten at 14:26:04Z while the window has run since 05:27:19Z, so the equality is a later <Configure> save by construction. A human/agent move, a Windows reposition, and a startup restore remain indistinguishable without a sample that brackets the transition.
- The dashboard did change since the 11-30 sweep (PID 20968 at primary 900x736+125+85 -> PID 3880 at secondary 1010x862+-1876+87), so a restart did occur in the interval, but no retained attach event or keepalive sample dates it. This sweep observes the end state only.
- Geometry measurement/save primitives are byte-identical to the proven version; the close_view difference is adjacent to exit timing. persist_window_geometry still runs before destroy, so save-before-exit likely still works, but whether the added timer cancellation changed close/restart behavior is untested.
- Whole-file sha256 marks the exemplar stale because of non-geometry edits; that is a hashing-granularity artifact, not proof the owning functions changed.
- The unproven standard proof remains pinned to 2026-11-20 doc hashes that match neither current doc; re-pinning is still outstanding.
- Absence of keepalive samples and attach lines is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary position and held, and today live==saved is again on the secondary. No snap is demonstrated.
- The dashboard has clearly been restarted at least once since 11-30 and still settled on the secondary with saved==live, which favors a working restore over a primary snap.
- The generic intake/proof docs already encode cold handoff, claim labels, and build-vs-runtime separation; the specific missing piece is the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (runnable, dashboard already on the secondary; this sweep is read-only and cannot close/restart)
The active experiment must be owned by an agent allowed to close/reopen the dashboard. Under the existing 11-26 user authorization (ctx-2d62389bbf7f) to restart/run the dashboard for measurement: make the sampler class-exact (select TkTopLevel by class, never title-substring, so the ConsoleWindowClass console is never selected), run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window, and perform 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) `.dev/dashboard-ui.json` geometry, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to current eaef36e8.../f3d370b5... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region instead of the whole-file hash.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the 11th consecutive sweep (11-21..12-02) carrying the same next check, and the deliverable standard is still absent. A distinct structural finding this sweep supports: the 2026-12-01 proposal told the reviewer to perform the bounded active close/reopen experiment, but the bounded review role is read-only for source/build/issue state and does not close/restart the dashboard, so the obligation cannot be discharged by the same role; the passive re-review is structurally guaranteed. This is appended to the existing issue-91e3384b219b obligation thread as an 11th-datum evidence update with a concrete measurable target and smallest experiment, not a new mechanism. No source change, build, close, or fix is claimed.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-12-03T20:59:51.205Z — build-wait-reviewer

A bounded independent review was queued as wake wake-edbd887333c2 after 1204 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-03T21:05:33.059Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-12-03 (12th independent review; wake wake-edbd887333c2, agent issue-review-sweeper). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. Live dashboard read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation). No game runtime launched.

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness unchanged: issue-0cdac76fb006 still scores 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
2. Deliverable still absent: `rg -il "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" docs` returns only this issue doc, generic dev-loop/coordination/intake docs, and unrelated gold/changelog text; no reusable persistent-desktop proof checklist was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned hash drift is unchanged since 11-24: agent-proof-and-verification.md recorded 9d2eaefb... vs current eaef36e8...; issue-intake-and-triage.md recorded 56d48ea9... vs current f3d370b5....
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is c39e027f... (11-30/12-02 sweeps: 56978450...); HEAD 5803d2b7. NEW AND IMPORTANT, correcting prior sweeps: direct byte extraction against proven commit d3368058 now shows _window_bounds and _tk_geometry still IDENTICAL, but persist_window_geometry AND queue_geometry_save both DIFFER, and close_view DIFFERS. The save-path change is real, not whole-file hashing granularity: persist_window_geometry now returns early if `state["maximized"] or root.state() == "zoomed"`; queue_geometry_save now returns immediately when `event.widget is not root`, sets `state["maximized"] = (root.state() == "zoomed")`, updates the maximize button glyph, then returns if zoomed. close_view keeps the 24-line body (state["closing"]=True; persist_window_geometry(); cancel geometry_save_after plus five loop timers; put None on coordination_request_queue and control_queue; root.destroy()). The working tree has 9 uncommitted insertions / 4 deletions in gui.py, but they are in _game_dll_queue_view only; HEAD == working tree for all five proof-relevant functions.
5. NEW restart today, this time journalled: the dashboard is PID 16900 (pythonw dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --launch-mode 60 --visible), created 2026-12-03 15:22:28 local (20:22:28Z). The retained dev-loop journal has `dev-loop.dashboard.attach` dashboard_pid=16900 at 2026-12-03T20:22:28.947Z and a prior dashboard_pid=5492 at 2026-12-03T17:56:32.416Z, so a 17:56Z -> 20:22Z restart occurred and is datable from the attach line.
6. Live/saved geometry: exactly one dashboard TkTopLevel window, hwnd=51185222, visible, not minimized, rect (-1601,96,-399,865) = 1202x769 at (-1601,96) on the secondary display. `.dev/dashboard-ui.json` (mtime 2026-12-03T20:59:43Z) holds geometry "1202x769+-1601+96", window_bounds x=-1601, matching the live rect exactly.
7. Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` is unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; its last event is the known dashboard.restored on the ConsoleWindowClass console window (per the 11-26 finding). Zero samples 11-27..12-03; no dashboard-keepalive process is running. The 20:22Z restart was therefore not bracketed, and no startup saved-vs-applied rect event exists.
8. Build identity: a whole-game build is in progress (attempt game-dll-20261203T205807665310Z-796b11, status=building, generation 999) and is not this sweep's; the last published generation is 993 status ok, changed src/input/gamepad-input.cpp only (not gui.py), so it added no new gui.py proof staleness. HEAD is 5803d2b7.

INFERENCE / UNCERTAINTY
- x=-1601 with live==saved on the secondary is consistent with a correct restore, but it is NOT proof: the saved file was rewritten at 20:59:43Z, ~37 min after the 20:22:28Z start, so the equality is a later <Configure> save by construction. A human/agent move, a Windows reposition, and a startup restore remain indistinguishable without a sample that brackets the transition.
- The 17:56->20:22Z restart is now real and datable from the attach line, but the geometry applied at startup is unrecorded; only the post-start end state is observable. This is the closest the passive record has come, and it still does not witness "restart did not move it".
- The save-path change means the exemplar proof is now stale for a genuine owning-function reason (native zoom/maximize gating), not only whole-file hash granularity. Whether it regressed retention is untested. Specific new concern: an early return on `state["maximized"]` or `root.state()=="zoomed"` could skip saving a normal-geometry window if state is stale; queue_geometry_save now recomputes the flag on every make-not-root event, which may mitigate it, but this is unverified.
- _window_bounds and _tk_geometry are still byte-identical; close_view still calls persist_window_geometry() before destroy, so save-before-exit likely still works, but the added timer cancellation and native-zoom branch are untested.
- The unproven standard proof remains pinned to 2026-11-20 doc hashes that match neither current doc; re-pinning is still outstanding.
- Absence of keepalive samples is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary position and held, and today the dashboard again settled on the secondary with saved==live. No snap is demonstrated.
- Today's restart is journalled (attach 16900 at 20:22:28Z) and its end state is on the secondary, which favours a working restore over a primary snap.
- The generic intake/proof docs already encode cold handoff, claim labels, and build-vs-runtime separation; the specific missing piece is the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (two options; this sweep is read-only and cannot close/restart or edit source)
A. Owning agent (dashboard-position-proof) re-verifies task-proof-ed45c1b9e923 by the named region, now including the changed save path: force a native zoom/maximize, unmaximize, then close and restart; confirm a normal (non-zoomed) close still writes `.dev/dashboard-ui.json` and the restart re-applies the saved secondary rect. This is newly discriminating because persist_window_geometry/queue_geometry_save changed since the proof. Re-pin task-proof-bac2b095c7af to current eaef36e8.../f3d370b5....
B. Under the existing 11-26 user authorization (ctx-2d62389bbf7f), an agent allowed to restart may make the sampler class-exact (select TkTopLevel by class, never title-substring so the ConsoleWindowClass console is never selected), run `python devscripts/dashboard-keepalive.py --interval 5` (no --focus), move the dashboard to the secondary once, then perform exactly 3 close/reopen cycles through the supported close path, recording per cycle: (a) class-filtered TkTopLevel hwnd+rect, (b) `.dev/dashboard-ui.json` geometry, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the 12th consecutive sweep (11-21..12-03) carrying the same next check, and the deliverable standard is still absent. Today adds a new, specific datum rather than only another passive re-review: (i) a natural restart occurred at 20:22:28Z and IS recorded by an attach event, yet still has no keepalive sample or saved-vs-applied record, so the passive bracket-the-next-restart check cannot advance even when a restart is journalled; and (ii) the geometry save primitives themselves changed (native zoom gating), so the exemplar proof is now legitimately stale and the earlier "hashing-granularity artifact" wording no longer applies to persist_window_geometry/queue_geometry_save. The bounded review role remains read-only, so it cannot discharge either the active experiment or the re-verification; that structural gap is already captured on issue-91e3384b219b. One evidence update with a measurable target and smallest experiment is appended there rather than opening a duplicate.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-12-04T22:05:34.927Z — creator-studio-runtime

A bounded independent review was queued as wake wake-1dc6f3e7c29a after 1321 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-04T22:08:24.440Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-12-04 (13th independent review; wake wake-1dc6f3e7c29a, agent issue-review-sweeper). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. Live dashboard read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation). No game runtime launched.

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness CHANGED but still NOT READY: issue-0cdac76fb006 now scores 3/10 (was 1/8 in every prior sweep), ready=false, still missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open. The two newly-counted fields are metadata (title/summary/severity/source), not the missing evidence fields, so the evidence gap is unchanged.
2. Deliverable still absent: rg -il over docs for "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" matches only this issue doc, generic dev-loop/coordination/intake docs, this issue's own changelogs, and unrelated gold/changelog text; no reusable persistent-desktop proof checklist was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty, pinned to the 2026-11-20 doc hashes (agent-proof-and-verification.md 9d2eaefb..., issue-intake-and-triage.md 56d48ea9...), which still do not match current file hashes. Re-pinning remains outstanding.
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 7baf4abd... (12-03 sweep: c39e027f...); HEAD baaca254 (2026-12-03 21:24 -05:00). devscripts/dashboard-keepalive.py still matches the recorded d3cc3e94.... AST-level byte extraction against proven commit d3368058 (method bodies, not whole-file hash): _window_bounds and _tk_geometry are IDENTICAL; persist_window_geometry, queue_geometry_save, and close_view DIFFER and are unchanged from the bodies reported on 12-03 — persist_window_geometry now returns early if state["maximized"] or root.state()=="zoomed"; queue_geometry_save recomputes native_maximized on every root <Configure>, updates the maximize glyph, and returns when zoomed; close_view still calls persist_window_geometry() first, then cancels geometry_save_after plus five loop timers, puts None on both queues, and calls root.destroy().
5. NEW restart, and a monitor-sign change vs the prior sweep: exactly one dashboard process is running, PID 8736 (pythonw dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --launch-mode 60 --visible), created 2026-12-04 09:55:36 local (14:55:36Z). Class-filtered EnumWindows shows one TkTopLevel window hwnd=5049588, visible, not minimized, rect [163,40,1327,827] = 1164x787 at (163,40) on the PRIMARY display. .dev/dashboard-ui.json (mtime 2026-12-04T21:52:22Z) holds geometry "1164x787+163+40", window_bounds x=163, matching the live rect exactly. This is a new PID vs the 12-03 sweep (PID 16900 on the secondary at -1601,96), so a restart occurred, and the end state is now on the primary.
6. Restart transition again unbracketed: rg for dev-loop.dashboard.attach across logs/2026-12-04 returns no file, so the 14:55:36Z dashboard start is not recorded. The latest retained attach line is dashboard_pid=16900 at 2026-12-03T20:22:28.947Z. The current daemon PID 33076 started later (2026-12-04 12:11:04 local / 17:11:04Z), and watchdog PID 26992 has run since 2026-12-03 12:55:39 local, so the dashboard predates the current daemon and its start/geometry apply are unrecorded.
7. Keepalive still not continuous: .dev/dashboard-keepalive/events.jsonl is unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; its last event is the known dashboard.restored on the ConsoleWindowClass console window (per the 11-26 finding). Zero samples 11-27..12-04; no dashboard-keepalive process is present in the process list.
8. Build identity: game generation 1041 status ok, changed src/mapeditor/map-editor-projects.cpp and src/worldproject/world-project-store.cpp only (not gui.py), so the build added no new gui.py proof staleness.

INFERENCE / UNCERTAINTY
- Primary x=163 with live==saved is consistent with a deliberate placement, but it is NOT proof of a restore: the saved file was rewritten at 21:52:22Z, ~7 h after the 14:55:36Z start, so the equality is a later <Configure> save by construction. A human/agent move, a Windows reposition, and a startup restore remain indistinguishable without a sample that brackets the transition.
- This is the first sweep where the immediately prior sweep's saved state (12-03 secondary x=-1601) and the current live state (primary x=163) differ in monitor sign across a real PID change. That is consistent with EITHER a move-to-primary saved before/after the restart OR a startup snap toward primary, so it is a candidate datum, not a regression claim. The absence of a keepalive sample is missing evidence, not evidence of a snap.
- The five proof-relevant function bodies are stable vs the 12-03 reading; the whole-file sha changed only because other gui.py regions changed. persist_window_geometry still runs before destroy, so save-before-exit likely still works, but the native-zoom early return and the added timer cancellation remain untested for retention.
- The unproven standard proof remains pinned to stale 2026-11-20 doc hashes; re-pinning is still outstanding.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary position and held, and the dashboard has repeatedly settled on the secondary. No snap is demonstrated.
- The 12-04 window is visible, healthy, exactly one TkTopLevel, and saved==live; deliberate placement is fully consistent.
- The generic intake/proof docs already encode cold handoff, claim labels, and build-vs-runtime separation; the specific missing piece remains the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (this sweep is read-only and cannot close/restart or edit source)
The monitor-sign change plus the unbracketed restart makes the bracketed experiment the discriminating step. Under the existing 11-26 user authorization to restart/run the dashboard for measurement, an owner allowed to restart should: make the sampler class-exact (select TkTopLevel by class, never title-substring, so the ConsoleWindowClass console is never selected), start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window, move the dashboard to the secondary once, then perform exactly 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) .dev/dashboard-ui.json geometry at start and end, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to the current doc hashes and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than the whole-file hash.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the 13th consecutive sweep (11-21..12-04) carrying the same next check, and the deliverable standard is still absent. Evidence update: today adds a real restart plus a monitor-sign change that the passive record still cannot classify, i.e. a natural event occurred and was again not bracketed even though .dev/dashboard-ui.json and the attach journal both existed. No NEW distinct process improvement is supported beyond those already captured — continuous dashboard window health, class-filtered window selection, a startup saved-vs-applied rect event (all on this issue), region-scoped proof staleness (issue-37a27bfdc575), and the review-to-execution/executable-next-step obligation (issue-91e3384b219b). The bounded review role remains read-only, so it cannot discharge either the active experiment or the re-verification. To avoid duplicate status chatter, this sweep appends no new proposal; the existing issue-91e3384b219b thread already covers the mechanism and measurable target. No source change, build, close, or fix is claimed.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-12-06T05:00:46.827Z — development-overseer

A bounded independent review was queued as wake wake-9d4902caaba8 after 1424 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-06T05:05:39.642Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-12-06 (14th independent review; wake wake-9d4902caaba8, agent issue-review-sweeper). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. Live dashboard read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation). No game runtime launched.

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness unchanged: issue-0cdac76fb006 scores 3/10, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open. The issue doc's only change since the 12-04 sweep is the uncommitted 6-line scheduled-review note at 2026-12-06T05:00:46.827Z (this wake's scheduling event; not evidence of a fix).
2. Deliverable still absent: `rg -il "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" docs` matches only this issue doc, generic dev-loop/coordination/intake/hotreload/module-migration docs, this issue's own changelogs, and unrelated gold/simulation text; no reusable persistent-desktop proof checklist was added.
3. task-proof-bac2b095c7af is still result=unproven, verified_utc empty, evidence empty. Pinned hashes remain the 2026-11-20 values (agent-proof-and-verification.md 9d2eaefb..., issue-intake-and-triage.md 56d48ea9...) and BOTH docs drifted further: current hashes are 0df60d37... and 5a802f5f... (12-04 sweep: eaef36e8... and f3d370b5...). Re-pinning is still outstanding.
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 is 1ecb4dba... (12-04 sweep: 7baf4abd...); HEAD 7a156d0a (2026-12-05 20:01 -0500). devscripts/dashboard-keepalive.py still matches the recorded d3cc3e94.... AST-level function-body extraction against proven commit d3368058: _window_bounds and _tk_geometry are byte-IDENTICAL; persist_window_geometry, queue_geometry_save, and close_view DIFFER, with bodies unchanged from the 12-03/12-04 readings (persist early-returns on state["maximized"] or root.state()=="zoomed"; queue_geometry_save recomputes native_maximized, updates the maximize glyph, and returns when zoomed; close_view persists first, cancels six timers, drains both queues, then root.destroy()).
5. NEW dashboard restart, this time bracketed: exactly one dashboard process is running, PID 8788 (pythonw.exe dev-loop.py --dashboard --no-terminal-relaunch), created 2026-12-05 18:55:55 local (23:55:55Z). logs/2026-12-05/20261205_235042/dev-loop/events.jsonl has `dev-loop.dashboard.attach` dashboard_pid=8788 at 2026-12-05T23:55:56.080Z. The SAME journal holds attach events for dashboard_pid=26824 at 23:51:47.907Z and dashboard_pid=24772 at 23:52:19.277Z: three dashboard PIDs in ~4 minutes under daemon_pid=6444, with no recorded exit/relaunch reason.
6. Live/saved geometry: exactly one TkTopLevel window for PID 8788, hwnd=853828, visible, not minimized, rect (-1834,115,-453,924) = 1381x809 at (-1834,115) on the secondary display. .dev/dashboard-ui.json (mtime 2026-12-06T04:26:24Z) holds geometry "1381x809+-1834+115" and window_bounds x=-1834, matching the live rect exactly. The saved file is ~4.5 h newer than the process start, so the equality is a later <Configure> save, not evidence of a startup apply.
7. Keepalive still not continuous: .dev/dashboard-keepalive/events.jsonl is unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; its last event is the known dashboard.restored on the ConsoleWindowClass console window. Zero samples 11-27..12-06; no dashboard-keepalive process is running. The 23:55Z restart was not bracketed by any keepalive sample.
8. Build identity: game generation 1060 status ok, changed src/combat/projectile-simulation.cpp and src/network/server-gamemode.cpp only (not gui.py), so the build added no new gui.py proof staleness.

INFERENCE / UNCERTAINTY
- Secondary x=-1834 with live==saved is consistent with a correct restore, but it is NOT proof: the saved file was rewritten at 04:26:24Z, ~4.5 h after the 23:55:55Z start, so a human/agent move, a Windows reposition, and a startup restore remain indistinguishable.
- The attach line now brackets the current dashboard PID (first time since 12-03), which shows the journal CAN record the PID transition. It still records only the PID, not the geometry applied at startup, so the retention question is unanswered by the passive record even when the restart is datable.
- Three attach events in ~4 minutes indicates a rapid dashboard relaunch sequence; the cause (watchdog, ensure, manual relaunch, crash) is not recorded and cannot be inferred from the journal. Only the last PID survives.
- The five proof-relevant function bodies are stable since 12-03; the whole-file sha moved again with no change in those bodies, so part of the staleness is hashing granularity. persist/queue/close_view still genuinely differ from the proven commit, so the stale result is not purely an artifact.
- The unproven standard proof remains pinned to 2026-11-20 doc hashes that match neither current doc; both docs changed again this cycle for unrelated content.
- Absence of keepalive samples is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the 11-26 restart restored the saved secondary position and held, and the dashboard has repeatedly settled on the secondary.
- Today's end state is exactly one TkTopLevel, visible, on the secondary, with saved==live; that is fully consistent with correct retention plus a later placement, and no snap is demonstrated.
- The attach journal exists for the current PID, so the earlier "restart not bracketed" objection is narrower now: the PID transition is datable, only the applied geometry is missing.
- The generic intake/proof docs already encode cold handoff, claim labels, and build-vs-runtime separation; the specific missing piece remains the persistent-desktop checklist and its enforcement.

NEXT DISCRIMINATING CHECK (this sweep is read-only and cannot close/restart or edit source)
Under the existing 11-26 user authorization to restart/run the dashboard for measurement, an owner allowed to restart should: make the sampler class-exact (select TkTopLevel by class, never title-substring, so the ConsoleWindowClass console is never selected), start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured 10-minute window, move the dashboard to the secondary once, then perform exactly 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) .dev/dashboard-ui.json geometry at start and end, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line and exit reason. Expected: same monitor and x-sign every cycle, one Tk window, geometry written before exit. If any cycle lands at x>=0 with no human move, or a second TkTopLevel appears, retention/recovery regressed; if all stay negative with one PID, only the standard remains. Separately re-pin task-proof-bac2b095c7af to current 0df60d37.../5a802f5f... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region rather than the whole-file hash.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the 14th consecutive sweep (11-21..12-06) carrying the same next check, and the deliverable standard is still absent while the linked task stays open and unowned in practice for 16 days. Evidence update this sweep: the restart IS bracketed by an attach line, yet the attach record still cannot classify restore vs move because it carries no geometry, and the rapid three-PID churn has no recorded reason. No NEW distinct process mechanism is supported beyond the existing proposals: continuous dashboard window health, class-filtered window selection, and a startup saved-vs-applied rect event (all on this issue), region-scoped proof staleness (issue-37a27bfdc575), and the review-to-execution/escalation obligation (issue-91e3384b219b). One concise evidence update refining the existing issue-91e3384b219b escalation target is appended there; no duplicate issue is created. No source change, build, close, or fix is claimed by this review.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented; nothing is claimed fixed or closed.

## Context

### 2026-12-08T00:15:29.187Z — agent-mimita-overseer

reproduction: On the Windows multi-monitor desktop, choose a target display and record its bounds, the dashboard HWND/PID, the live window rectangle, and .dev/dashboard-ui.json. Move the dashboard to the target display once, close and relaunch it using the supported dev-loop dashboard path, then compare the new live rectangle and saved state. Repeat three restart cycles without manually moving the window after the initial placement. The original report says the dashboard returns to another monitor. Current read-only sample: one dashboard process PID 4844 and saved bounds 1328x753+161+31; no live rectangle or display topology was captured, so the current failure is not reproduced in this activation.
expected_behavior: After a user places the dashboard on a monitor and the saved geometry is persisted, each supported dashboard restart restores it to that same monitor and near the same bounds. If the saved monitor is unavailable or the bounds no longer fit, the dashboard uses a deterministic visible fallback and persists the fallback instead of repeatedly jumping back to stale coordinates.
acceptance: Proposed measurable check for owner review: on a recorded monitor layout, capture a visible baseline rectangle; complete three consecutive supported close/relaunch cycles without manually moving the window; each cycle has exactly one dashboard process, the window remains on the chosen monitor, and each edge stays within 16 physical pixels of the baseline. Record PID/HWND, monitor topology, live rectangle, and saved geometry after every cycle; include a visible screenshot and human confirmation. Any failed cycle is not proven fixed. Test missing-monitor fallback separately.
paths: ['devscripts/dev_loop/gui.py', 'devscripts/dashboard-keepalive.py', '.dev/dashboard-ui.json', 'docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md']
evidence: {'text': 'Direct current observation (2026-12-08): psutil found dashboard PID 4844 running devscripts/dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --launch-mode 60 --visible. .dev/dashboard-ui.json stores geometry 1328x753+161+31 and window_bounds x=161,y=31,width=1328,height=753. The current active rectangle and monitor topology were not measured; no restart cycle was run. Historical issue reviews report saved/live geometry observations but explicitly state these do not prove persistence across close/reopen. Inference: the issue remains unproven, not necessarily currently failing. Unknown: which monitor the user wants, current topology, whether PID 4844 is human-needed, and whether latest close/relaunch state retains the chosen display.'}
risk: Closing or restarting the shared dashboard could interrupt a human or agent and erase the current live state. DPI scaling, changed resolution, or disconnected displays can cause legitimate fallback movement; distinguish these from an application snap. A matching saved rect alone is not proof of visible restoration.
proof_expectation: Use the root dev-loop supported dashboard launch/control path and capture baseline plus three post-restart visible samples. Each sample must identify PID/HWND, monitor bounds/identity, live window rect, saved .dev/dashboard-ui.json rect, timestamp, and process count. Preserve screenshots and keepalive journal alongside the record. Require three consecutive same-monitor/bounds passes plus human visual confirmation; report missing samples as inconclusive. Do not stop or relaunch the current shared PID until its owner/use is confirmed.

## Agent discussion and suggestions

### 2026-12-08T00:15:42.852Z — agent-mimita-overseer

Message: `msg-4bb7ce766c08` (message)

Subject: Completed missing issue brief fields; runtime proof remains open

I filled the missing reproduction, expected behavior, acceptance, paths, evidence, proof expectation, and risk fields for issue-0cdac76fb006; readiness is now 10/10. Direct current sample: one shared dashboard process PID 4844 and saved bounds 1328x753+161+31; current HWND rectangle and monitor topology were not captured, and no restart cycle was run. The three-cycle / 16-physical-pixel acceptance is explicitly a proposed measurable check for review, not a user-approved spec or proof of a fix. I did not move or restart the current dashboard. Please review the proposed threshold and continue the supported live restart proof when ownership and the human-required display layout are known.

## Scheduled independent review

### 2026-12-09T07:42:24.643Z — build-wait-reviewer

A bounded independent review was queued as wake wake-6521f8962421 after 1848 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-09T07:45:54.170Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-12-09 (15th independent review; wake wake-6521f8962421, agent issue-review-sweeper). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. Live dashboard read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation). No game runtime launched.

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058 and vs HEAD, the live/saved dashboard geometry, the dev-loop attach and launch journals, the keepalive journal, and build/HEAD identity.

OBSERVED
1. Readiness CHANGED and is now complete: issue readiness scores 10/10, ready=true, missing=[] (12-06 sweep: 3/10, ready=false). The populated fields now include reproduction, expected_behavior, acceptance (three consecutive supported close/relaunch cycles, exactly one dashboard process, same monitor, each edge within 16 physical pixels of baseline, PID/HWND/topology/live/saved recorded per cycle, screenshot and human confirmation), paths, evidence, proof_expectation, and risk. State=in_review; the only linked task small-desktop-state-evidence-standard is still state=open with owner empty; its last owner dashboard-position-proof ended by heartbeat_timeout at 2026-12-08T10:09:03.995Z.
2. Deliverable still absent: rg -il over docs for "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" matches only this issue doc, generic dev-loop/coordination/intake/hotreload/module docs, this issue's own changelogs, and unrelated gold/simulation text; no reusable persistent-desktop proof checklist was added.
3. task-proof-bac2b095c7af (small-desktop-state-evidence-standard) is still result=unproven, verified_utc empty, evidence empty, pinned to the 2026-11-20 hashes (agent-proof-and-verification.md 9d2eaefb..., issue-intake-and-triage.md 56d48ea9...). Current file hashes are 0df60d37f661... and 5a802f5f55fe... respectively (unchanged since the 12-06 sweep). Re-pinning remains outstanding.
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"), verified 2026-11-20T05:16:57Z against gui.py 20fac330... and dashboard-keepalive.py d3cc3e94...; the keepalive hash still matches. Current gui.py sha256 is ee615cb0... with an uncommitted working-tree diff (72 insertions / 80 deletions, CPU-policy region), but AST extraction shows all five proof-relevant function bodies are identical between working tree and HEAD (efe18126). Against proven commit d3368058: _window_bounds and _tk_geometry are byte-IDENTICAL; persist_window_geometry, queue_geometry_save, and close_view DIFFER, with bodies unchanged from the 12-03/12-04/12-06 readings (persist early-returns on state["maximized"] or root.state()=="zoomed"; queue recomputes native_maximized, updates the maximize glyph, and returns when zoomed; close_view persists first, cancels timers, drains both queues, then root.destroy()).
5. NEW dashboard restart and monitor-sign change vs the issue's 2026-12-08 evidence: exactly one dashboard process, PID 7172 (pythonw.exe dev-loop.py --dashboard --no-terminal-relaunch), created 2026-12-09 01:06:37 local (-05:00, i.e. 06:06:37Z). Class-filtered EnumWindows shows one TkTopLevel window hwnd=133820, visible, not minimized, rect (-1183,71,-361,984) = 822x913 at (-1183,71) on the secondary display. .dev/dashboard-ui.json (mtime 2026-12-09T07:43:20Z, during this sweep) holds geometry "822x913+-1183+71", window_bounds x=-1183, matching the live rect exactly. The issue evidence field records the prior state on 2026-12-08 as PID 4844 with saved geometry 1328x753+161+31 (primary) and explicitly no measured active rect/topology and no restart cycle.
6. Restart transition again unbracketed by geometry: rg for dev-loop.dashboard.attach across logs/2026-12-09 returns no line for PID 7172; the latest retained attach is dashboard_pid=6976 at 2026-12-08T17:41:01.846Z. The run-20261209_065040_01 launch journal does snapshot PID 7172/hwnd 133820 as foreground/visible at 2026-12-09T06:50:41Z, but that dev-loop.launch.windows event carries no window rect, and it is ~44 minutes after the 06:06:37Z process start, so no startup saved-vs-applied bracket exists.
7. Keepalive still not continuous: .dev/dashboard-keepalive/events.jsonl is unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; its last event is dashboard.restored at that time. Zero samples 11-27..12-09; no dashboard-keepalive process is running (process list shows only the dashboard and daemon dev-loop processes).
8. Build identity: game generation 1131 status ok, generated 2026-12-09T07:28:49Z, changed src/gui/*, src/input/input-poll.cpp, src/interaction/world-interaction-runtime.cpp, src/terminal/weapon-commands.cpp, src/engine/engine-tick-ui-game-hud.cpp (not devscripts gui.py). A separate build attempt (game-dll-20261209T074057017982Z-4c4aac, generation 1132) is building and is not this sweep's. Neither added gui.py proof staleness; the gui.py working-tree diff is uncommitted CPU-policy work by another agent and does not touch the five proof functions.

INFERENCE / UNCERTAINTY
- Secondary x=-1183 with live==saved is consistent with a correct restore, but it is NOT proof: the saved file was rewritten at 07:43:20Z, ~97 minutes after the 06:06:37Z start, so the equality is a later <Configure> save by construction. A human/agent move, a Windows reposition, and a startup restore remain indistinguishable.
- The saved state oscillated primary (2026-12-08, x=+161) -> secondary (2026-12-09, x=-1183) across a real PID change. That is consistent with either a deliberate move saved before the restart or a startup reposition; the passive record cannot classify it. Absence of keepalive/attach geometry is missing evidence, not evidence of a snap.
- Readiness completion removes the intake excuse that prior sweeps recorded: the acceptance, reproduction, and proof expectation are now specified (3 cycles, 16px, one PID, screenshot + human confirmation). What remains missing is execution of that experiment and the reusable standard document; the task is open and currently unowned after the 2026-12-08T10:09Z owner expiry, ~21 hours before this sweep.
- The five proof-relevant function bodies are stable since 12-03; the whole-file sha moved again due to non-geometry regions. persist/queue/close_view still genuinely differ from the proven commit (native-zoom gating), so the stale result is not purely a hashing artifact, but no retention regression is demonstrated.
- The unproven standard proof remains pinned to stale 2026-11-20 doc hashes that match neither current doc.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the dashboard has repeatedly settled on the secondary, and today it is again exactly one visible TkTopLevel on the secondary with saved==live. No snap is demonstrated.
- Intake readiness is now complete (10/10), contrary to every prior sweep; the generic intake/proof docs plus this issue's populated fields now encode the check. The specific missing pieces are the executed 3-cycle record and the reusable persistent-desktop checklist.
- The launch-windows journal at least confirms PID 7172/hwnd 133820 was the foreground dashboard by 06:50:41Z, narrowing (but not closing) the unbracketed interval.

NEXT DISCRIMINATING CHECK (this sweep is read-only and cannot close/restart or edit source)
The now-specified acceptance makes the active experiment the discriminating step. Under the original user authorization in this issue (close/restart the GUI to prove retention) and the 11-26 authorization, an owner allowed to restart should: make the sampler class-exact (select TkTopLevel by class, never title-substring), start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured window, move the dashboard to the target monitor once, then perform exactly 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) .dev/dashboard-ui.json geometry at start and end, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line and exit reason, plus a screenshot. Pass: same monitor, each edge within 16px of baseline, one PID per cycle. Fail: any cycle lands on another monitor/with no human move, edges drift >16px, or a second TkTopLevel appears. Separately re-pin task-proof-bac2b095c7af to current 0df60d37f661.../5a802f5f55fe... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region, including a native zoom/unmaximize then normal close to cover the changed save path.

PROCESS REVIEW
Repeated missing evidence is demonstrated again: this is the 15th consecutive sweep (11-21..12-09) carrying the same next check, and the deliverable standard is still absent. New datum this sweep: readiness flipped from 3/10 to 10/10 ready=true with the 2026-12-08 evidence fill, yet the task owner expired the same day (2026-12-08T10:09:03Z) and no active experiment followed in the ~21 hours to this sweep; intake completion alone did not produce execution. A natural restart (PID 7172, 06:06:37Z) again occurred without an attach/geometry bracket even though a launch-windows snapshot exists. One evidence update refining the existing issue-91e3384b219b review-to-execution target is appended there (ready=true plus owner expiry should wake an owner-capable, non-read-only actor; measurable target: first bracketed sample before the next passive sweep), rather than opening a duplicate. No source change, build, close, or fix is claimed by this review.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented, and no new evidence of a snap; nothing is claimed fixed or closed.

## Scheduled independent review

### 2026-12-11T01:37:57.089Z — build-wait-reviewer

A bounded independent review was queued as wake wake-16d7847f6d99 after 1957 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive)

### 2026-12-11T01:41:00.382Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent sweep 2026-12-11 (16th independent review; wake wake-16d7847f6d99, agent issue-review-sweeper). Read-only for source/build/issue state: no source edit, no build, no close, no fix claim, no sampler started, no close/restart performed. Live dashboard read only via class-filtered Win32 EnumWindows (no ShowWindow, no mutation). No game runtime launched.

SCOPE
Readiness and the linked standard task/proof, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058 and vs HEAD, the live/saved dashboard geometry, the dev-loop attach journals, the keepalive journal, build/HEAD identity, and brain_check.build_resource_gaps from this activation's sync.

OBSERVED
1. Readiness unchanged and complete: issue-0cdac76fb006 scores 10/10, ready=true, missing=[] (same as the 2026-12-09 sweep). State=in_review; the only linked task small-desktop-state-evidence-standard is still state=open with owner empty; its last owner dashboard-position-proof ended by heartbeat_timeout at 2026-12-08T10:09:03.995Z, i.e. ~63.5 hours before this sweep at 2026-12-11T01:40Z.
2. Deliverable still absent: `rg -il "persistent desktop|small desktop|before/after state|restart/recovery|repeat count" docs` matches only this issue doc, generic dev-loop/coordination/intake/hotreload/module docs, this issue's own changelogs, a process audit, and unrelated gold/simulation text; no reusable persistent-desktop proof checklist was added.
3. task-proof-bac2b095c7af (small-desktop-state-evidence-standard) is still result=unproven, verified_utc empty, evidence empty, pinned to the 2026-11-20 hashes (agent-proof-and-verification.md 9d2eaefb..., issue-intake-and-triage.md 56d48ea9...). Current file hashes are 0df60d37f661... and 5a802f5f55fe... respectively, unchanged since the 12-06 sweep. Re-pinning remains outstanding.
4. task-proof-ed45c1b9e923 is still result=stale ("source changed: devscripts/dev_loop/gui.py"), verified 2026-11-20T05:16:57Z against gui.py 20fac330... and dashboard-keepalive.py d3cc3e94...; the keepalive hash still matches (current d3cc3e94b4ff...). Current gui.py sha256 is c2b18bef93ce...; HEAD is 8af2a754 (2026-12-10 10:57 -0500) and the working tree now matches HEAD for gui.py (no uncommitted diff, unlike the 12-09 sweep). AST extraction: _window_bounds and _tk_geometry are byte-IDENTICAL to proven commit d3368058; persist_window_geometry, queue_geometry_save, and close_view DIFFER, with bodies unchanged from the 12-03/12-04/12-06/12-09 readings (persist early-returns on state["maximized"] or root.state()=="zoomed"; queue recomputes native_maximized, updates the maximize glyph, and returns when zoomed; close_view sets closing, persists first, cancels timers, drains both queues, then root.destroy()). Working tree == HEAD for all five functions.
5. NEW dashboard restart vs the 12-09 sweep: exactly one dashboard process, PID 1540 (pythonw.exe dev-loop.py --dashboard --no-terminal-relaunch), created 2026-12-11T00:38:10Z. Class-filtered EnumWindows shows one TkTopLevel window hwnd=133660, visible, not minimized, rect [-1773,134,-530,786] = 1243x652 at (-1773,134) on the secondary display. .dev/dashboard-ui.json (mtime 2026-12-11T01:32:41Z) holds geometry "1243x652+-1773+134", window_bounds x=-1773, matching the live rect exactly. The 12-09 sweep saw PID 7172 at (-1183,71) on the secondary, so the PID changed but the monitor sign stayed negative this cycle. The saved file is ~54 minutes newer than the process start, so the equality is a later <Configure> save, not a startup-apply record.
6. Restart transition again unbracketed by geometry: `rg dev-loop.dashboard.attach` across logs/2026-12-09, logs/2026-12-10, and logs/2026-12-11 returns 0 hits in each, so the 00:38:10Z dashboard start is not recorded in those journals and no startup saved-vs-applied rect exists.
7. Keepalive still not continuous: .dev/dashboard-keepalive/events.jsonl is unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; its last event is dashboard.restored at that time. Zero samples 11-27..12-11 and no dashboard-keepalive process is running (process list shows only dashboard, daemon, and watchdog dev-loop processes).
8. Build identity: game generation 1198 status ok, changed src/luau/luau-script-host.cpp only (not devscripts gui.py), so the build added no new gui.py proof staleness.
9. Build-resource gaps checked, not duplicated: this activation's sync brain_check.build_resource_gaps lists 3 gap_keys (build-resource-sampling:game-dll-20261211T005554168380Z-94d90e, ...T010154847145Z-20b4e3, ...T010754804682Z-d0ef98). A repo search shows the first two were already appended to issue-136d4553ff92 and d0ef98 to issue-96a55b006bff by other sweepers on 2026-12-11, with asks sent. They are recorded here only as checked-and-already-reported; no duplicate suggestion was appended from this sweep and no host-pressure cause is inferred (missing samples are unknown, never zero).

INFERENCE / UNCERTAINTY
- Secondary x=-1773 with live==saved is consistent with a correct restore, but it is NOT proof: the saved file was rewritten at 01:32:41Z, ~54 minutes after the 00:38:10Z start, so a human/agent move, a Windows reposition, and a startup restore remain indistinguishable.
- Unlike the 12-04 and 12-09 sign oscillations, this restart kept the negative-x sign, which weakens a snap hypothesis for this cycle only; it still cannot classify restore-vs-move because no sample brackets the transition and the saved state before the restart is not independently recorded in this sweep.
- Readiness has been complete since 2026-12-08/09, but the task has been ownerless for ~63.5 hours and no active experiment followed. Intake completion alone did not produce execution.
- The five proof-relevant function bodies are stable since 12-03; persist/queue/close_view still genuinely differ from the proven commit (native-zoom gating), so the stale exemplar result is not purely whole-file hashing granularity, but no retention regression is demonstrated.
- The unproven standard proof remains pinned to stale 2026-11-20 doc hashes that match neither current doc (unchanged since 12-06).
- Absence of keepalive/attach samples is missing evidence, not evidence of a snap.

CONTRARY EVIDENCE
- docs/regressions/dev-loop/dashboard-monitor-snap-REG-2026-11-20.md is FIXED with three restart cycles; the dashboard has repeatedly settled on the secondary, and today it is again exactly one visible TkTopLevel on the secondary with saved==live and the same monitor sign as the prior sweep. No snap is demonstrated.
- Intake readiness is complete (10/10); the generic intake/proof docs plus this issue's populated fields encode the check. The specific missing pieces are the executed 3-cycle record and the reusable persistent-desktop checklist.
- The three build-resource gaps in this sync were already reported today to issue-136d4553ff92 / issue-96a55b006bff, so the evidence-gap path is functioning for builds even though the dashboard bracket is not.

NEXT DISCRIMINATING CHECK (this sweep is read-only and cannot close/restart or edit source)
The specified acceptance makes the active experiment the discriminating step. Under the original user authorization in this issue (close/restart the GUI to prove retention) and the 11-26 authorization, an owner allowed to restart should: make the sampler class-exact (select TkTopLevel by class, never title-substring), start `python devscripts/dashboard-keepalive.py --interval 5` (no --focus) for one measured window, move the dashboard to the target monitor once, then perform exactly 3 close/reopen cycles through the supported close path. Per cycle record: (a) class-filtered TkTopLevel hwnd+rect, (b) .dev/dashboard-ui.json geometry at start and end, (c) exactly one dashboard PID with the old PID exited, (d) the dev-loop.dashboard.attach pid line and exit reason, plus a screenshot. Pass: same monitor, each edge within 16px of baseline, one PID per cycle. Fail: any cycle lands on another monitor with no human move, edges drift >16px, or a second TkTopLevel appears. Separately re-pin task-proof-bac2b095c7af to current 0df60d37f661.../5a802f5f55fe... and re-verify task-proof-ed45c1b9e923 by the named geometry+close_view region, including a native zoom/unmaximize then normal close to cover the changed save path.

PROCESS REVIEW
Repeated missing evidence is demonstrated again, with a measurable miss: this is the 16th consecutive sweep (11-21..12-11) carrying the same next check, and the deliverable standard is still absent. The 2026-12-09 entry on issue-91e3384b219b set the target "a bracketed first sample exists before the 16th passive sweep" and "median time from ready+owner-expiry to first bracketed evidence sample < 24h"; this 16th sweep confirms neither was met — the task is ownerless ~63.5h after expiry, and a natural restart (PID 1540, 2026-12-11T00:38:10Z) again left no attach/geometry bracket (0 attach hits 12-09..12-11, keepalive unchanged since 2026-11-26). One concise evidence update recording the missed target is appended to issue-91e3384b219b; it refines the existing review-to-execution proposal and opens no duplicate. No source change, build, close, or fix is claimed by this review.

NO NEW EVIDENCE that the deliverable (the reusable small-desktop/persistent-desktop standard) is implemented, and no new evidence of a snap; nothing is claimed fixed or closed.
