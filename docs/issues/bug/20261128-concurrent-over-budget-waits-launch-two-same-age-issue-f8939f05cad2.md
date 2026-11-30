# issue-f8939f05cad2: Concurrent over-budget waits launch two same-agent wakes that collide at begin/end

## Human report (verbatim, immutable)

> Two build-wait-reviewer wake requests launched in the same second (2026-11-28T08:20:38Z): wake-63b15223f7f1 (issue-30a5dbfd79be) and wake-5406ee6c4908 (issue-04ffbd3f90ed). One session's 'agent-coord.py end --agent build-wait-reviewer' closed work session work-df54984fab3f (notes 'agent end', 08:29:47Z) although it belonged to the issue-04ffbd3f90ed reviewer, while the issue-30a5dbfd79be reviewer remained active.


## Occurrence

### 2026-11-30T05:56:58.512Z — build-wait-reviewer

Observed on 2026-11-30: two over-budget game-dll-build waits had overlapping build-wait-reviewer wakes — issue-e6f6fd819ff3 (wait 05:30:42, wake-e26b4ce23bf2) and issue-c8cf1f07407f (wait 05:39:50, wake-0a0810b21031). Both used agent name build-wait-reviewer and resolved to the same work_session work-2453b75806d2. The e6f6 review wrote at 05:52:03-05:52:27, then coord.work.ended for work-2453b75806d2 fired at 05:52:45 (agents.db events seq 29168), ending the shared work session while the c8cf review was still in progress; the c8cf review then landed at 05:54:26 after the session had been ended. Two same-agent activations collided at begin/end exactly as this issue describes.

Evidence: {"evidence": "brain.db events seq 29168 (coord.work.ended) and seq 29179 (coord.issue.updated review)", "issues": ["issue-e6f6fd819ff3", "issue-c8cf1f07407f"], "second_review_landed_utc": "2026-11-30T05:54:26.861Z", "wait_ids": ["game-dll-build:2026-11-30T05:30:42.245Z", "game-dll-build:2026-11-30T05:39:50.792Z"], "wakes": ["wake-e26b4ce23bf2", "wake-0a0810b21031"], "work_ended_utc": "2026-11-30T05:52:45.186Z", "work_session": "work-2453b75806d2"}
