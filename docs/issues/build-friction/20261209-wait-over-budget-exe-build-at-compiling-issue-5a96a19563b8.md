# issue-5a96a19563b8: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## User context

### 2026-12-09T06:16:19.043Z — opencode

<!-- user-context:ctx-71c8ab3ff8eb -->
Context: `ctx-71c8ab3ff8eb`
Source reference: `ses_da68deb84ffezVhnvuxoKB6pYG:msg_2597214930014XHC01JJUFyf5A`

> MiMITA agent-wake wake-b047a13c0c79 | agent build-wait-reviewer | issue issue-5a96a19563b8 | task: Review build/test wait issue issue-5a96a19563b8. The wait is exe-build at stage compiling, elapsed 60.22s, wait_id exe-build:6:2026-12-09T06:09:12.841Z. Do n... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-09T06-10-13.698Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-b047a13c0c79
> Coordination agent: build-wait-reviewer
> Issue: issue-5a96a19563b8
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-5a96a19563b8 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
> 
> Evidence-gap review and collaboration:
>   - Review `brain_check.build_resource_gaps` and compare the issue's acceptance criteria with the evidence actually available. A missing sample is unknown, never zero.
>   - For each new gap_key, append one evidence-backed suggestion to the best existing issue (create a complete issue only if none fits), then use an issue-linked coordination message to ask the relevant agent to review the evidence and agree on the smallest useful next check. Check the issue for that gap_key first to prevent duplicate reports.
>   - If the gap blocks your current goal and a safe in-scope fix is clear, claim and implement it under normal ownership/build rules. Otherwise leave an explicit owner, next step, and unknowns; do not infer causes, auto-close issues, or self-approve runtime proof.
> 
> Do not invoke a compiler, build.py, a module worker, or a second dev-loop. The root dev-loop is the only builder. Use isolated test runs and the normal game commands. Inspect the exact run's events.jsonl for required and forbidden events. Report the first divergence, evidence, and confidence back to the issue. Follow AGENTS.md; edit code under normal ownership and build-approval rules. Commit only when the task or user asks.
> 
> Proof-first completion:
>   - Review `proof status` and your task's proof record before claiming completion.
>   - A build is not behavior proof. Use the exact pinned run journal and required events.
>   - If issue context is missing, run `issue readiness` and add the missing reproduction, expected behavior, acceptance, paths, or proof expectation with `issue context`.
>   - If you are waiting for a build/test, use `next --mode waiting` to take a missing-field, missing-evidence, stale-proof, or review-only task. Never edit a file leased by another agent.
>   - Do not close a behavior issue without proven integration/unit evidence or a reasoned exemption.
> 
> Requested work:
> Review build/test wait issue issue-5a96a19563b8. The wait is exe-build at stage compiling, elapsed 60.22s, wait_id exe-build:6:2026-12-09T06:09:12.841Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.

## Agent suggestion

### 2026-12-09T06:19:26.982Z — build-wait-reviewer

Review by build-wait-reviewer (wake-b047a13c0c79) for wait exe-build:6:2026-12-09T06:09:12.841Z. Stance: wait occurrence and wake mechanism confirmed; first divergence is wait-evidence identity (active attempt id missing), causation of the >60s compile/link failure is UNKNOWN. Do not close on this entry; no source fix claimed here (wake forbids source edits).

DIRECT OBSERVATIONS
- Readiness: readiness=10/10, missing=[], ready=true. Reproduction, expected_behavior, acceptance, paths (devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py) and proof_expectation are already present; nothing to complete.
- Issue evidence: budget_seconds=60.0, elapsed_seconds=60.22, stage=compiling, reason='compiling 9/45 [CXX] src\network\ice\ice-server.cpp', generation=6, source_generation=6, wait_id=exe-build:6:2026-12-09T06:09:12.841Z, started_utc=2026-12-09T06:09:12.841Z, request_ids=['2026-12-09T06:09:12.335Z-58fae968:mode3:cold'], build_id=2026-12-06T19:03:00.569282Z.
- Spec contract: docs/specs/dev-loop/change-to-evidence-latency.md lines 191-196 - a >60s EXE/game-DLL wait records ONE build-friction issue per wait_id occurrence (dedupe key) and queues ONE reviewer wake; docs/specs/dev-loop/agent-build-queue.md lines 305-307 - over-budget wait creates a build-friction issue.
- Correlated active attempt (via request_id in .dev/state.json last_build_timing): build_attempt_id=exe-build-20261209T010912-d639b57b, total_worker_seconds=85.191, build_script_seconds=85.14, source_generation_start=end=6, source_changed_during_build=false, last_build_result=failed, build_output_tail ends 'LINK FAILED'. Request 2026-12-09T06:09:12.335Z-58fae968:mode3:cold is 'failed' in build_requests; next request 2026-12-09T06:15:09.279Z-3f74b3a9:mode3:cold is 'queued'.
- Resource capture for that attempt (.dev/build-timings/exe-build-20261209T010912-d639b57b.resource.json): status=captured, 84 samples @1.0s, 2026-12-09T06:09:12.851Z to 06:10:38.041Z, duration_seconds=85.189, mean_host_cpu_percent=60.652, peak_host_cpu_percent=99.636, minimum_available_memory_bytes=3066814464, logical_cpu_count=12 (resource.jsonl first sample). Phases in .resource.jsonl: sample 81 phase=compiling elapsed 81.053s, sample 82 phase=linking 83.125s, sample 83 phase=failed 84.905s.
- Wake: exactly one request record found by rg -l for this issue id under .dev/agent-wake/requests: wake-b047a13c0c79.json, created_utc=2026-12-09T06:10:13.698Z (~60.9s after wait start), status=launched, claimed_utc=2026-12-09T06:16:17.753Z, issue=issue-5a96a19563b8.
- dev-loop --status sampled during this review: lifecycle=game_building, build=pending, elapsed 00:01:25, latest_build_id prefix 2026-12-06T19:03:00.569282Z (same as issue build_id), latest_source=5, stale=True, detail=failed; game-build building sources=733 jobs=4 cpu=78.85 ram_mb=2677.8.

INFERENCE (labelled, with confidence)
- HIGH: First divergence is identity, not budget arithmetic. The issue build_id is the stale/published EXE artifact identity (last_build_timing source_identity_source_generation=5, source_identity_start_basis=published_exe_artifact), NOT the active attempt exe-build-20261209T010912-d639b57b. Same pattern already recorded on issue-9a4503f6ed68 (wait-identity-mismatch attempts). Acceptance 'carries build/run IDs' is therefore only partly met: request_id+generation are present, active attempt_id is absent from issue evidence and recoverable only by correlating .dev/state.json.
- MEDIUM-HIGH: Issue+wake creation worked as specified for this occurrence (one issue, one wake request ~60.9s after start, elapsed recorded 60.22s vs 60.0s budget).

UNKNOWNS (missing = unknown, never zero)
- Why compile exceeded 60s and why link failed: unavailable_fields=[matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics]; runtime_alignment status=unavailable reason=fresh_server_and_client_journal_evidence_not_matched, run_id=null, no server/client journal. Mean host CPU 60.652% with peak 99.636% is association only - without a matched baseline and aligned workload, host pressure as cause is UNKNOWN and is not claimed here.
- Full link-failure output: only 'LINK FAILED' tail inspected; root cause unknown.
- Whether 60s is the right budget for an active mode3:cold EXE build of 45 TUs: docs/specs/dev-loop/agent-build-queue.md line 363 still lists the default wait budget as an open review question. This single occurrence does not prove the budget wrong.
- Concurrent separate waits visible in the same --status (issue-9d10e85d7820 exe-build-queue/build_pending, issue-03abb0d27e63 exe-build/compiling, issue-6fc509f33989 game-dll-build): distinct wait_ids; shared cause unknown.
- Proof: issue has 0 tasks/proof records; this is build/wait-mechanism evidence only, NOT gameplay runtime_proven proof. No self-approval, no closure.

SMALLEST NEXT CHECK (separate claim, not done here)
- Dev-loop wait-path owner (paths above): when recording an over-budget wait, capture the in-flight build_attempt_id (here exe-build-20261209T010912-d639b57b) into the wait evidence alongside request_ids, and assert it matches the active attempt. Cross-ref issue-9a4503f6ed68 next_step (same fix). Claim that fix separately under normal build-approval rules.
- Evidence gaps from brain_check.build_resource_gaps for three unrelated game-dll attempts are appended separately to issue-136d4553ff92 (their established home); they do not explain this exe-build wait.
