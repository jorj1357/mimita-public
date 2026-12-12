# Issue-0cdac76fb006 Independent Review (2026-12-11)

# Task

- Task ID: issue review sweep wake-16d7847f6d99
- Session ID: wake-16d7847f6d99
- Owner: issue-review-sweeper
- Focus: bounded independent review of issue-0cdac76fb006 (improvement: make small desktop behavior fixes discoverable and proof-gated)
- Summary: Reviewed readiness, linked task/proof state, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058 and vs HEAD, the live/saved dashboard geometry, the dev-loop attach journals, the keepalive journal, and build/HEAD identity, and checked this activation's brain_check.build_resource_gaps against existing reports. Appended one evidence review (verdict `inconclusive`, review id 1065) and one evidence update on the existing review-to-execution proposal on issue-91e3384b219b recording that its "bracketed sample before the 16th sweep" target was missed. No source, build, run, close, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-11T01:43Z

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source and reverted nothing.
- Files created by this session: this changelog and temporary body/probe files outside the repository (plus small read-only evidence extracts under .dev/). The append-only issue review and suggestion were written through `agent-coord.py issue review` / `issue suggest`.

# Requested behavior

Complete one bounded independent review of issue-0cdac76fb006 without editing source, building, closing, or claiming a fix; record observed facts, inference/uncertainty, contrary evidence, and the next discriminating check, plus one measured process proposal only when supported.

# Findings

- Readiness unchanged and complete: 10/10, ready=true, missing=[] (same as the 12-09 sweep). State=in_review; the only linked task small-desktop-state-evidence-standard is still state=open with owner empty; last owner dashboard-position-proof expired by heartbeat_timeout at 2026-12-08T10:09:03.995Z, ~63.5 hours before this sweep.
- Deliverable still absent: no reusable persistent-desktop proof checklist in docs (rg matches only the issue doc, generic dev-loop/coordination/intake docs, changelogs, a process audit, and unrelated text).
- task-proof-bac2b095c7af is still unproven with empty evidence; pinned doc hashes (9d2eaefb..., 56d48ea9...) no longer match either doc, now 0df60d37f661... and 5a802f5f55fe... (unchanged since 12-06). Re-pinning outstanding.
- task-proof-ed45c1b9e923 is still stale. Current gui.py sha256 c2b18bef93ce...; HEAD 8af2a754 (2026-12-10); working tree matches HEAD for gui.py; dashboard-keepalive.py still matches d3cc3e94.... AST method-body extraction vs proven d3368058: `_window_bounds` and `_tk_geometry` identical; `persist_window_geometry`, `queue_geometry_save`, and `close_view` differ with bodies unchanged since 12-03 (native zoom/maximize gating; close_view persists before destroy).
- Live dashboard: one process PID 1540 (created 2026-12-11T00:38:10Z), one TkTopLevel hwnd 133660 rect (-1773,134,-530,786) = 1243x652 at (-1773,134) on the SECONDARY; `.dev/dashboard-ui.json` (mtime 2026-12-11T01:32:41Z) matches exactly with geometry "1243x652+-1773+134". Saved file is ~54 min newer than the process start, so equality is a later save, not a startup apply. Monitor sign stayed negative vs the 12-09 sweep (PID 7172 at -1183,71).
- No attach bracket: rg for dev-loop.dashboard.attach across logs/2026-12-09, logs/2026-12-10, and logs/2026-12-11 returns 0 hits in each; the 00:38:10Z start is not recorded.
- Keepalive journal unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; zero samples 11-27..12-11; no keepalive process.
- Build identity: game generation 1198 status ok, changed src/luau/luau-script-host.cpp only (not devscripts gui.py), so no new gui.py proof staleness.
- Build-resource gaps checked, not duplicated: this sync's 3 gap_keys (...94d90e, ...20b4e3, ...d0ef98) were already appended today to issue-136d4553ff92 / issue-96a55b006bff by other sweepers; missing samples remain unknown, never zero, and no host-pressure cause was inferred.

# Specification alignment

- Followed the router's issue-intake, agent-proof-and-verification, dev-loop dashboard, and agent-coordination paths.
- Kept build, runtime, proof, and human acceptance as separate claims; no behavior fix was claimed.

# Decision record

- Problem and observed evidence: 16th consecutive sweep (11-21..12-11) finds the reusable persistent-desktop standard still absent, both linked proofs still unproven/stale, and a natural dashboard restart (PID 1540) again unbracketed, despite readiness having been complete since 12-08 and the task ownerless for ~63.5 hours. The 12-09 process target ("bracketed first sample before the 16th passive sweep") was missed.
- Options considered: (a) append another passive review only — rejected as the sole step because 15 prior passive sweeps produced no execution and the missed measurable target is itself new evidence that passive routing is insufficient; (b) perform the active close/reopen experiment in this sweep — rejected because this bounded review role is read-only for source/build/issue state and does not close/restart the shared dashboard; (c) append the review plus one evidence update on the existing issue-91e3384b219b proposal recording the missed target — chosen; (d) duplicate-report the sync's 3 build-resource gaps — rejected because repo search shows they were already reported today to issue-136d4553ff92 / issue-96a55b006bff.
- Chosen option and why: (c) records the new datum (16th sweep, ~63.5h ownerless after ready=true, restart PID 1540 unbracketed, 0 attach hits 12-09..12-11) on the existing process issue with the restated measurable target (3/3 bracketed samples within 24h of owner expiry over the next 3 such events; 0 further passive sweeps with no owner decision) and smallest experiment (one owner-capable bounded wake on the next ready+empty-owner event), without duplicating a mechanism, a gap report, or claiming any fix.
- Falsifiable check: if the next ready+empty-owner event for this task produces a bracketed sample within 24h under current routing, the proposal's necessity is falsified; if the 17th sweep again carries the identical next check with no owner decision, it is supported.

# Exact implementation changes

- None to source. Append-only issue review, one append-only process suggestion, and this changelog only.

# Validation

- Build status: no build requested; no compiler, worker, or second dev-loop was invoked.
- Runtime evidence: read-only process query, class-filtered Win32 window enumeration, saved-geometry read, keepalive journal read, attach-journal search, build/HEAD identity read.
- Review artifact: issue-0cdac76fb006 review id 1065, verdict `inconclusive`, created 2026-12-11T01:41:00.379Z.
- Process proposal: appended to issue-91e3384b219b (evidence update recording the missed 12-09 target), not a new mechanism.
- Changelog validation: `python devscripts/changelog.py --validate <this file>` must pass before completion.

# Measured evidence

- Dashboard PID 1540 created 2026-12-11T00:38:10Z; TkTopLevel hwnd 133660, visible, not minimized, rect (-1773,134,-530,786) = 1243x652 at (-1773,134); saved geometry "1243x652+-1773+134" (mtime 2026-12-11T01:32:41Z).
- dev-loop.dashboard.attach hits: 0 in each of logs/2026-12-09, logs/2026-12-10, logs/2026-12-11.
- Keepalive last event 2026-11-26T22:44:09.589Z (dashboard.restored); 0 samples after that; 6,042 lines / 2,163,852 bytes unchanged.
- gui.py sha256 c2b18bef93ce...; dashboard-keepalive.py sha256 d3cc3e94b4ff...; docs hashes 0df60d37f661... / 5a802f5f55fe...; game generation 1198 ok; HEAD 8af2a754.

# Regression review

- Regression entry appended: no.
- Why: no snap was demonstrated. The end state is one TkTopLevel on the secondary with saved==live and the same monitor sign as the prior sweep; restore and later placement remain indistinguishable without a startup saved-vs-applied sample.

# Human acceptance

- Visual review: not performed (read-only API window probe only).
- Gameplay review: not applicable.
- Still unverified: the executed three-cycle retention/recovery record and the reusable persistent-desktop proof standard itself.

# Agent handoff context

- Owner: none currently (last owner dashboard-position-proof expired 2026-12-08T10:09:03.995Z); issue state in_review, readiness 10/10 ready=true.
- Next exact step: an owner-authorized, owner-capable agent (not the read-only sweeper) makes the sampler class-exact (TkTopLevel by class), runs `dashboard-keepalive.py --interval 5` (no --focus), moves the dashboard once, then performs exactly 3 close/reopen cycles per the issue acceptance, recording per cycle hwnd/rect, saved geometry before/after, one-PID check, attach pid + exit reason, and a screenshot. Separately re-pin task-proof-bac2b095c7af to 0df60d37f661.../5a802f5f55fe... and re-verify task-proof-ed45c1b9e923 by the geometry+close_view region including a native zoom/unmaximize then normal close.
- Do not redo: this readiness/probe/journal review, or the already-reported build-resource gap_keys ...94d90e / ...20b4e3 / ...d0ef98.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue records.
