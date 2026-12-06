# Issue-0cdac76fb006 Independent Review (2026-12-06)

# Task

- Task ID: issue review sweep wake-9d4902caaba8
- Session ID: work-fdb1894592be
- Owner: issue-review-sweeper
- Focus: bounded independent review of issue-0cdac76fb006 (improvement: make small desktop behavior fixes discoverable and proof-gated)
- Summary: Reviewed readiness, linked task/proof state, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity. Appended one evidence review (verdict `inconclusive`, review id 895) and one refinement of the existing escalation proposal on issue-91e3384b219b (agent suggestion, 2026-12-06T05:05:56.948Z). No source, build, run, close, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-06T05:05Z

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source and reverted nothing.
- Files created by this session: this changelog and temporary body files outside the repository. The append-only issue review and suggestion were written through `agent-coord.py issue review` / `issue suggest`.

# Requested behavior

Complete one bounded independent review of issue-0cdac76fb006 without editing source, building, closing, or claiming a fix; record observed facts, inference/uncertainty, contrary evidence, and the next discriminating check, plus one measured process proposal only when supported.

# Findings

- Readiness unchanged: 3/10, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open. The issue doc's only change since 12-04 is the uncommitted scheduled-review note at 2026-12-06T05:00:46.827Z.
- Deliverable still absent: no reusable persistent-desktop proof checklist in docs (rg matches only the issue doc, generic dev-loop/coordination/intake docs, changelogs, and unrelated text).
- task-proof-bac2b095c7af is still unproven with empty evidence; pinned doc hashes (9d2eaefb..., 56d48ea9...) no longer match either doc, now 0df60d37... and 5a802f5f.... Re-pinning outstanding.
- task-proof-ed45c1b9e923 is still stale. Current gui.py sha256 1ecb4dba... (12-04: 7baf4abd...); dashboard-keepalive.py still matches d3cc3e94.... AST method-body extraction vs proven d3368058: `_window_bounds` and `_tk_geometry` identical; `persist_window_geometry`, `queue_geometry_save`, and `close_view` differ with bodies unchanged since 12-03 (native zoom/maximize gating; close_view persists before destroy).
- Live dashboard: one process PID 8788 (created 2026-12-05 18:55:55 local / 23:55:55Z), one TkTopLevel window hwnd 853828 at rect (-1834,115,-453,924) = 1381x809 at (-1834,115) on the SECONDARY; `.dev/dashboard-ui.json` (mtime 2026-12-06T04:26:24Z) matches exactly with geometry "1381x809+-1834+115". Saved file is ~4.5 h newer than the process start, so equality is a later save, not a startup apply.
- NEW: the restart IS bracketed this time: `dev-loop.dashboard.attach` dashboard_pid=8788 at 2026-12-05T23:55:56.080Z in logs/2026-12-05/20261205_235042/dev-loop/events.jsonl. The same journal holds attach events for PIDs 26824 (23:51:47.907Z) and 24772 (23:52:19.277Z): three dashboard PIDs in ~4 minutes, no recorded exit/relaunch reason.
- Keepalive journal unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; zero samples 11-27..12-06; no keepalive process.
- Build identity: game generation 1060 status ok, changed src/combat/projectile-simulation.cpp and src/network/server-gamemode.cpp only (not gui.py); HEAD 7a156d0a.

# Specification alignment

- Followed the router's issue-intake, agent-proof-and-verification, dev-loop dashboard, and agent-coordination paths.
- Kept build, runtime, proof, and human acceptance as separate claims; no behavior fix was claimed.

# Exact implementation changes

- None to source. Append-only issue review and one append-only process suggestion only.

# Validation

- Build status: no build requested; no compiler, worker, or second dev-loop was invoked.
- Runtime evidence: read-only process query, class-filtered Win32 window enumeration, saved-geometry read, keepalive journal read, build/HEAD identity read.
- Review artifact: issue-0cdac76fb006 review id 895, verdict `inconclusive`.
- Process proposal: appended to issue-91e3384b219b as a refinement of the existing escalation proposal (measurable target + smallest experiment), not a new mechanism.

# Measured evidence

- Dashboard PID 8788 created 2026-12-05 18:55:55 local (23:55:55Z); TkTopLevel hwnd 853828, visible, not minimized, rect (-1834,115,-453,924) = 1381x809 at (-1834,115); saved geometry "1381x809+-1834+115" (mtime 2026-12-06T04:26:24Z).
- Attach events: dashboard_pid=8788 at 2026-12-05T23:55:56.080Z; dashboard_pid=24772 at 23:52:19.277Z; dashboard_pid=26824 at 23:51:47.907Z (all daemon_pid=6444).
- Keepalive last event 2026-11-26T22:44:09.589Z (dashboard.restored on ConsoleWindowClass); 0 samples after that.
- gui.py sha256 1ecb4dba...; dashboard-keepalive.py sha256 d3cc3e94...; game generation 1060; HEAD 7a156d0a.

# Regression review

- Regression entry appended: no.
- Why: no snap was demonstrated. The end state is one TkTopLevel on the secondary with saved==live; restore and later placement remain indistinguishable without a startup saved-vs-applied sample.

# Human acceptance

- Visual review: not performed (read-only API window probe only).
- Gameplay review: not applicable.
- Still unverified: three-cycle retention/recovery across a bracketed restart, and the reusable persistent-desktop proof standard itself.

# Agent handoff context

- Owner: dashboard-position-proof (unchanged).
- Next exact step: an owner-authorized agent (not the read-only sweeper) makes the sampler class-exact, runs `dashboard-keepalive.py --interval 5` plus close/reopen cycles under ctx-2d62389bbf7f, and records per-cycle TkTopLevel hwnd/rect, saved geometry before/after, one-PID check, and attach pid plus exit reason; expand to 3 cycles if one retains. Re-pin task-proof-bac2b095c7af to 0df60d37.../5a802f5f... and re-verify task-proof-ed45c1b9e923 by the geometry+close_view region.
- Do not redo: this readiness/probe/journal review.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue records.
