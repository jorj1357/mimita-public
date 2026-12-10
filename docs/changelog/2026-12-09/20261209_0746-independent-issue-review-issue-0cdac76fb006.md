# Issue-0cdac76fb006 Independent Review (2026-12-09)

# Task

- Task ID: issue review sweep wake-6521f8962421
- Session ID: wake-6521f8962421
- Owner: issue-review-sweeper
- Focus: bounded independent review of issue-0cdac76fb006 (improvement: make small desktop behavior fixes discoverable and proof-gated)
- Summary: Reviewed readiness, linked task/proof state, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058 and vs HEAD, the live/saved dashboard geometry, the dev-loop attach/launch journals, the keepalive journal, and build/HEAD identity. Appended one evidence review (verdict `inconclusive`, review id 1031) and one refinement of the existing review-to-execution proposal on issue-91e3384b219b. No source, build, run, close, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-09T07:46Z

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents (including an uncommitted gui.py CPU-policy diff). This session edited no source and reverted nothing.
- Files created by this session: this changelog and temporary body/probe files outside the repository. The append-only issue review and suggestion were written through `agent-coord.py issue review` / `issue suggest`.

# Requested behavior

Complete one bounded independent review of issue-0cdac76fb006 without editing source, building, closing, or claiming a fix; record observed facts, inference/uncertainty, contrary evidence, and the next discriminating check, plus one measured process proposal only when supported.

# Findings

- Readiness CHANGED: 10/10, ready=true, missing=[] (12-06 sweep: 3/10). Reproduction, expected behavior, acceptance (3 cycles, one PID, same monitor, edges within 16px, screenshot + human confirmation), paths, evidence, proof expectation, and risk are now populated. State=in_review; the only linked task small-desktop-state-evidence-standard is still state=open with owner empty; last owner dashboard-position-proof expired by heartbeat_timeout at 2026-12-08T10:09:03.995Z.
- Deliverable still absent: no reusable persistent-desktop proof checklist in docs (rg matches only the issue doc, generic dev-loop/coordination/intake docs, changelogs, and unrelated text).
- task-proof-bac2b095c7af is still unproven with empty evidence; pinned doc hashes (9d2eaefb..., 56d48ea9...) no longer match either doc, now 0df60d37f661... and 5a802f5f55fe.... Re-pinning outstanding.
- task-proof-ed45c1b9e923 is still stale. Current gui.py sha256 ee615cb0...; dashboard-keepalive.py still matches d3cc3e94.... AST method-body extraction vs proven d3368058: `_window_bounds` and `_tk_geometry` identical; `persist_window_geometry`, `queue_geometry_save`, and `close_view` differ with bodies unchanged since 12-03 (native zoom/maximize gating; close_view persists before destroy). All five bodies are identical between working tree and HEAD efe18126 despite the uncommitted CPU-policy diff elsewhere in gui.py.
- Live dashboard: one process PID 7172 (created 2026-12-09 01:06:37 local -05:00 / 06:06:37Z), one TkTopLevel hwnd 133820 rect (-1183,71,-361,984) = 822x913 at (-1183,71) on the SECONDARY; `.dev/dashboard-ui.json` (mtime 2026-12-09T07:43:20Z) matches exactly with geometry "822x913+-1183+71". Saved file is ~97 min newer than the process start, so equality is a later save, not a startup apply. Prior issue evidence (2026-12-08) recorded PID 4844 saved at primary 1328x753+161+31 with no measured active rect and no restart cycle.
- No attach bracket: rg for dev-loop.dashboard.attach across logs/2026-12-09 returns no line for PID 7172 (latest retained attach is dashboard_pid=6976 at 2026-12-08T17:41:01.846Z). The run-20261209_065040_01 launch-windows snapshot confirms PID 7172/hwnd 133820 foreground/visible at 2026-12-09T06:50:41Z but carries no rect and is ~44 min after process start.
- Keepalive journal unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; zero samples 11-27..12-09; no keepalive process.
- Build identity: game generation 1131 status ok (2026-12-09T07:28:49Z), changed src/gui/*, src/input/input-poll.cpp, src/interaction/world-interaction-runtime.cpp, src/terminal/weapon-commands.cpp, src/engine/engine-tick-ui-game-hud.cpp only (not devscripts gui.py); a separate generation-1132 DLL build is in progress and is not this sweep's. HEAD efe18126.

# Specification alignment

- Followed the router's issue-intake, agent-proof-and-verification, dev-loop dashboard, and agent-coordination paths.
- Kept build, runtime, proof, and human acceptance as separate claims; no behavior fix was claimed.

# Decision record

- Problem and observed evidence: 15th consecutive sweep (11-21..12-09) finds the reusable persistent-desktop standard still absent, both linked proofs still unproven/stale, and a natural dashboard restart (PID 7172) again unbracketed by any startup geometry sample, despite readiness becoming complete (10/10) on 2026-12-08.
- Options considered: (a) append another passive review only — rejected as the sole step because 14 prior passive sweeps produced no execution and readiness completion plus owner expiry on 2026-12-08 shows intake completion alone does not trigger the active check; (b) perform the active close/reopen experiment in this sweep — rejected because this bounded review role is read-only for source/build/issue state and does not close/restart the shared dashboard; (c) append the review plus one evidence update refining the existing issue-91e3384b219b review-to-execution proposal — chosen.
- Chosen option and why: (c) records the new datum (ready=true + owner expiry 2026-12-08T10:09Z + no bracketed sample in ~21h) on the existing process issue with a measurable target (bracketed first sample before the 16th passive sweep; median ready+expiry-to-first-sample < 24h) and the smallest experiment (one owner-capable bounded wake on the next expiry/empty-owner event for this task), without duplicating a mechanism or claiming any fix.
- Falsifiable check: if a timestamped bracketed sample (class-filtered TkTopLevel rect + saved geometry + PID/HWND + attach line) for issue-0cdac76fb006 appears before the 16th passive sweep without the routing change, the proposal's necessity is falsified; if the next expiry again produces only a passive review, it is supported.

# Exact implementation changes

- None to source. Append-only issue review and one append-only process suggestion only.

# Validation

- Build status: no build requested; no compiler, worker, or second dev-loop was invoked.
- Runtime evidence: read-only process query, class-filtered Win32 window enumeration, saved-geometry read, keepalive journal read, build/HEAD identity read.
- Review artifact: issue-0cdac76fb006 review id 1031, verdict `inconclusive`, created 2026-12-09T07:45:54.170Z.
- Process proposal: appended to issue-91e3384b219b as an evidence update refining the existing review-to-execution target (measurable target + smallest experiment), not a new mechanism.

# Measured evidence

- Dashboard PID 7172 created 2026-12-09 01:06:37 local (-05:00) / 06:06:37Z; TkTopLevel hwnd 133820, visible, not minimized, rect (-1183,71,-361,984) = 822x913 at (-1183,71); saved geometry "822x913+-1183+71" (mtime 2026-12-09T07:43:20Z).
- Launch-windows snapshot: PID 7172/hwnd 133820 foreground visible at 2026-12-09T06:50:41Z (run 20261209_065040_01), no rect field. No dev-loop.dashboard.attach line for PID 7172 in logs/2026-12-09.
- Keepalive last event 2026-11-26T22:44:09.589Z (dashboard.restored); 0 samples after that; 6,042 lines / 2,163,852 bytes unchanged.
- gui.py sha256 ee615cb0ab3d...; dashboard-keepalive.py sha256 d3cc3e94b4ff...; docs hashes 0df60d37f661... / 5a802f5f55fe...; game generation 1131 ok; HEAD efe18126.

# Regression review

- Regression entry appended: no.
- Why: no snap was demonstrated. The end state is one TkTopLevel on the secondary with saved==live; restore and later placement remain indistinguishable without a startup saved-vs-applied sample.

# Human acceptance

- Visual review: not performed (read-only API window probe only).
- Gameplay review: not applicable.
- Still unverified: the executed three-cycle retention/recovery record and the reusable persistent-desktop proof standard itself.

# Agent handoff context

- Owner: none currently (last owner dashboard-position-proof expired 2026-12-08T10:09:03.995Z); issue state in_review, readiness 10/10 ready=true.
- Next exact step: an owner-authorized, owner-capable agent (not the read-only sweeper) makes the sampler class-exact (TkTopLevel by class), runs `dashboard-keepalive.py --interval 5` (no --focus), moves the dashboard once, then performs exactly 3 close/reopen cycles per the issue acceptance, recording per cycle hwnd/rect, saved geometry before/after, one-PID check, attach pid + exit reason, and a screenshot. Separately re-pin task-proof-bac2b095c7af to 0df60d37f661.../5a802f5f55fe... and re-verify task-proof-ed45c1b9e923 by the geometry+close_view region including a native zoom/unmaximize then normal close.
- Do not redo: this readiness/probe/journal review.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue records.
