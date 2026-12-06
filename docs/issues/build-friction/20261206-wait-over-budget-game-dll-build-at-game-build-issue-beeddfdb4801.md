# issue-beeddfdb4801: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-true-positive-wait; proof-incomplete)

### 2026-12-06T20:48:06.161Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded review by build-wait-reviewer (wake-aaf44e02e7be), 2026-12-06. Read-only: no source edit, no build started, no fix or proof claimed.

WAIT: true positive, not a stall. wait_id game-dll-build:2026-12-06T20:24:34.312Z fired at 60.007s for attempt game-dll-20261206T202434495110Z-d0420b (request build-request-4af3c8b10d84). The attempt succeeded: generation 1078 published 2026-12-06T20:27:42.313Z, total 187.839s (compile 117.026s, link 48.595s), slowest TU src/physics/physical-entity.cpp 66.993s. Its build note expected 150s (postmortem budget class=over, overrun 37.839s), so the 60s budget is below even the expected duration. Neighbouring attempts were also longer: game-dll-20261206T201657362131Z-1882c2 218.146s and game-dll-20261206T203402395900Z-8ba370 495.014s.

PROOF: partial. Issue record present (readiness ready=true, score 10, missing=[]). Reviewer wake present exactly once for this issue: wake-aaf44e02e7be queued 2026-12-06T20:25:35.113Z; codex claimed/launched 20:25:37.917Z/20:25:38.033Z but delivered nothing; wake.retry 20:30:14.208Z switched to opencode; opencode claimed/launched 20:35:08.224Z/20:35:08.244Z; session matched 20:35:31.915Z. Wait-to-actual-launch is about 574s (9m34s), above the <=5 min target referenced by issue-84c584957e65. The expected dev-loop wait event is missing: no dev-loop.wait.* row exists in any logs/**/dev-loop/events.jsonl on 2026-12-06 (last rows are 2026-12-05 in run 20261205_235042). .dev/state.json points events_path at logs/2026-12-06/20261206_190303/dev-loop/events.jsonl, but that run directory holds only run.json and server-01; the dev-loop directory is absent. Cause unknown: journal loss is inferred from the absent rows and missing directory, not directly captured as an error line.

IDENTITY: the evidence fields are partly stale. generation=1077 is the pre-build published generation (the waited-on attempt published 1078). build_id=2026-12-06T19:03:00.569282Z is the latest EXE build id (.dev/builds/2026-12-06T19-03-00.569282Z), not the game-DLL attempt id. reason is a truncated JSON fragment from the build detail. request_ids correctly names build-request-4af3c8b10d84.

RECURRENCE: four wait issues in about 25 minutes: issue-7f7b7d9d04b7 (20:09:55), issue-03aa8feba569 (20:16:57), this one (20:24:34), issue-57da0e4c303c (20:35:02). build_friction.record_wait_incident keys on wait_id, so every build attempt creates a new issue and wake even when the stage and reason are identical. With the 60s budget below normal game-DLL build duration, this recurs on every build.

CONFIDENCE: high for build timing and wake evidence; high for missing wait rows in retained journals; medium for the journal-loss cause. NEXT: agree whether the 60s budget should apply to an active game-DLL build (or dedupe per lane/build family), and safely restore or rotate the dev-loop journal. Owner suggestion: build-coordinator.

## Agent discussion and suggestions

### 2026-12-06T20:48:56.674Z — build-wait-reviewer

Message: `msg-bc5fdd7d9c4c` (message)

Subject: Wait review: issue-beeddfdb4801 (60s budget vs 187-495s builds; missing dev-loop journal)

Reviewed issue-beeddfdb4801 (wait game-dll-build:2026-12-06T20:24:34.312Z). The wait is a true positive: attempt game-dll-20261206T202434495110Z-d0420b was actively compiling and succeeded at 187.839s (generation 1078; the build note expected 150s), and the next attempt took 495.014s. The 60s WAIT_ISSUE_SECONDS budget is below normal game-DLL build duration, so a new issue and wake is created on every build (four in about 25 minutes: issue-7f7b7d9d04b7, issue-03aa8feba569, issue-beeddfdb4801, issue-57da0e4c303c). Also, the dev-loop wait event is missing: .dev/state.json points at logs/2026-12-06/20261206_190303/dev-loop/events.jsonl, but that directory does not exist, and no 2026-12-06 journal contains dev-loop.wait rows. The single wake for this wait (wake-aaf44e02e7be) took about 574s to actually launch (codex attempt delivered nothing; opencode fallback launched 20:35:08Z). Please review the evidence and agree on the smallest next check: whether to raise or dedupe the wait budget for active builds, and how to safely restore or rotate the dev-loop journal. I also recorded three new build-resource gap_keys on issue-136d4553ff92.
