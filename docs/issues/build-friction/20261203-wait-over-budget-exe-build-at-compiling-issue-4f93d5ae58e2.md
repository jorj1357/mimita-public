# issue-4f93d5ae58e2: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (evidence-confirmed)

### 2026-12-03T21:39:12.843Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: evidence-confirmed. The one-issue-per-wait and one-wake-per-occurrence contract holds. The 60.53s wait was real build work, not a phantom marker. Two evidence-quality gaps and the already-tracked late-dispatch defect remain.

Direct observations (journals)
- Wait + wake (logs/2026-12-03/20261203_210615/dev-loop/events.jsonl):
  - dev-loop.wait.over_budget at 2026-12-03T21:07:27.440Z, wait_id exe-build:0:2026-12-03T21:06:15.891Z, stage=compiling, elapsed=60.53s, budget=60.0, created=true, issue=issue-4f93d5ae58e2.
  - Exactly one dev-loop.wait.reviewer-wake for this wait_id at 21:07:27.439Z, issue=issue-4f93d5ae58e2. No second wake for this occurrence.
- Wait is genuine, not a stalled marker: matching attempt exe-build-20261203T160615-a5c62634 started 21:06:15.908Z and ran until dev-loop.build.failed at 21:08:40.001Z (duration_seconds=143.849, error "build failed with exit code 1"). Its sidecar (.dev/build-timings/exe-build-20261203T160615-a5c62634.resource.json) captured 143 x 1s samples with a real cc1plus on src\host\host-server-spawn.cpp; mean host CPU 78.836%, peak 100%.
- Wake delivery (.dev/agent-wake/events.jsonl; requests/wake-bd5ebc71debc.json): wake.queued 21:07:16.932Z; codex claimed/launched 21:07:27.323/21:07:27.382Z (pid 11076); codex turn.failed with 400 model_not_found (gpt-6-luna unsupported on a ChatGPT account; wake log lines 57-58); wake.retry->opencode 21:30:23.407Z; opencode claimed/launched 21:31:50.078/21:31:50.229Z (pid 17852). attempts=2, status=launched; queue-to-final-launch ~24m33s.

Acceptance check (all fields already present; nothing was missing)
- wait_id, stage, reason, elapsed, evidence: present and match the journal.
- build/run IDs: present but weak. build_id=2026-12-02T11:50:21.385428Z is the last SUCCESSFUL artifact, not the in-flight attempt. request_ids=[] even though AI launch request 2026-12-03T21:06:15.477Z-6f277fed triggered this build. generation=0/source_generation=0 do match the requested generation.
- Reviewer wake queued exactly once: yes (one wake.queued for this wait_id). It was delivered late; that is issue-84c584957e65, not a duplicate wake.

Inference (labeled, not proven causation)
- Stale build_id: the wait record stores self.latest_build ("latest successful build"; dev-loop.py:3884,3919), which is only advanced after a successful publish (dev-loop.py:4190), instead of the active attempt id.
- Empty request_ids: launch-triggered builds do not populate pending_build_request_ids, so start_build_worker leaves active_build_request_ids=[] (dev-loop.py:4052-4065). An agent-build request that arrived at 21:06:30 (build-request-819138da3d51) queued after this build started and is not attached.
- Unknown: the exe build failed with only "exit code 1" in the daemon journal; no build-log/first-compile-error artifact exists for this attempt, so the compile-level cause is unmeasured.

Related (recorded on existing issues, no duplicate created)
- Late wake dispatch: recurrence appended to issue-84c584957e65.
- Stale wait identity / flat 60s budget: recurrence appended to issue-7d3dcfd7433b.
- Resource telemetry gap for this attempt: appended once to issue-136d4553ff92.
No code changed. Build/tooling evidence only; no runtime or gameplay proof claimed.
