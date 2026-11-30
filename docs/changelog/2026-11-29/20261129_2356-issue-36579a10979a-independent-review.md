# Independent bounded review of issue-36579a10979a

- Task ID: wake-5d8537d944b4
- Agent: issue-review-sweeper
- Focus: one read-only review of the "wake adapter cannot launch opencode: API key expired" issue — brief/readiness, proof status, retained wake events/logs, current adapter behavior, the `~/.codex/config.toml` model pin, and the newest codex fallback run
- Summary: Appended one independent review (review id 668, verdict `partial`) to `issue-36579a10979a`, filled its 7 missing readiness fields (now 8/8 ready), sent one issue-linked question to owner `melee-networking`, and appended one process proposal to `issue-91e3384b219b`. No source edit, build request, test run, close, proof exemption, owner change, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-29T23:56Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source, reverted nothing, and touched only issue records through `agent-coord.py`, coordination state, and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

# Requested behavior

Run one bounded independent review of `issue-36579a10979a`: inspect issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and a next discriminating check; then a short development-process review with one specific proposal to the best existing improvement issue (or none if unsupported). Do not edit source, build, close, or claim a fix.

# Specification alignment

- AGENTS.md gates 0b/0c, 2, 3, 4: coordination begin/sync/observe; observations separated from inference; no compiler/build/second dev-loop in a review wake; runtime evidence separated from build evidence.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: no behavior completion claim without a pinned proof; this review is source/log-tier only and claims no proof.
- `docs/specs/dev-loop/agent-self-improvement.md` / `issue-91e3384b219b` mandate: convert repeated reviews into measurable progress rather than re-detection.

# Exact implementation changes

None. No source, specification, or configuration change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/bug/20261120-wake-adapter-cannot-launch-opencode-api-key-expi-issue-36579a10979a.md` | 2 reviews (ids 3, 84), readiness 1/8 | + review id 668, + 7 readiness fields | required independent review record | remove only the appended review/context text |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` | prior process proposals | + one process proposal (review-to-ownership) | process review for repeated re-review without an owned fix | remove only the appended entry |
| `.dev/agent-coord/brain.db` | no review id 668 | review id 668 + one message | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-29/20261129_2356-issue-36579a10979a-independent-review.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- `issue review` added review id 668 to `issue-36579a10979a` (verdict `partial`; state stays `in_review`, owner unchanged).
- `issue context` filled reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk; readiness went 1/8 -> 8/8.
- `send --issue` added message `msg-181dfee35fbe` (kind `question`) to the issue discussion, addressed to `melee-networking`.
- `issue suggest` added one advisory process entry to `issue-91e3384b219b`; no mechanism or authority change.

# Diagnostics

- Proof: no record for `issue-36579a10979a` or any task; `related_build`/`related_run` empty; 0 linked tasks.
- Primary symptom (opencode `api_key_expired` 401) does not reproduce: this review ran inside `wake-5d8537d944b4` (adapter=opencode, fallbacks=["codex"], attempts=1, status=launched, child_pid 30636, launched 2026-11-29T23:46:13.782Z). No api_key_expired/401 entry found in current wake logs.
- Residual defect confirmed fresh: `.dev/agent-wake/logs/2026-11-29T23-46-59.567Z-build-wait-reviewer.log` (codex wake-7b00aa3dae14, launched 2026-11-29T23:47:00.298Z) shows `turn.started` then HTTP 400 `model_not_found` "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account." then `turn.failed`. `~/.codex/config.toml` still pins `model = "gpt-6-luna"`; `devscripts/agent-wake.py` passes `--model` only when a request supplies one.
- No codex completion in retained logs: 213 wake logs contain `"type":"turn.started"`, 0 contain `"type":"turn.completed"`.
- Fallback wiring works: events show adapter flips both directions on 2026-11-29 (e.g. wake-79f3052c4f01 codex 23:29:44 -> opencode 23:41:52; wake-c6e572553cbb opencode->codex 23:41:52 -> opencode 23:46:13).
- Scale today: 71 codex launches, 113 opencode, 1 generic (events.jsonl), so each broken codex primary burns dispatch time before an opencode turn.

# Validation

- `agent-coord.py begin/sync/observe`, `issue readiness`, `issue context`, `issue review`, `issue suggest`, `send --issue`, `activity set`.
- `rg --no-ignore` over `.dev/agent-wake/logs` and `.dev/agent-wake/events.jsonl`; request/log reads; `~/.codex/config.toml` read.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked.

# Findings

1. The issue title's failure mode is stale: opencode launches and serves turns now (this session is one).
2. The codex fallback is still behaviorally broken as of 2026-11-29T23:47Z (model mismatch), re-confirmed with fresh evidence rather than the prior 2026-11-21 sample; fallback works only at the wiring level.
3. This is the third independent review reaching the same split conclusion while the issue kept 0 tasks and no proof, motivating a process proposal about converting confirmed defects into owned fixes.

# Confidence

High on the opencode-launch fact, the codex `turn.failed` model_not_found in the newest log, the `config.toml` model pin, and the 213/0 turn.started/turn.completed counts. Moderate on the original 401 being fixed outside the repo. Unknown: whether the `generic` adapter completes a turn; whether a supported codex model would succeed (config not changed).

# Proof

No proof claim. Read-only review; evidence is log-tier and config-tier. No behavior change introduced.

# Regression review

- Regression entry appended: no
- Why: no code change or fix; observations recorded on the issue.

# Human acceptance

- Visual, gameplay, multiplayer review: none (not applicable)
- Still unverified: one controlled fallback wake where codex runs with an account-supported model and its log shows `turn.completed`.

# Agent handoff context

- Owner: `melee-networking` (asked via `msg-181dfee35fbe`).
- Next exact step: queue one wake with codex primary and an account-supported model (request `--model` or a test-local `~/.codex/config.toml`), require the codex log to contain `"type":"turn.completed"` with no further retry, and record the exact codex version/accepted-model list if it still returns `model_not_found`.
- What another agent should not redo: do not re-review this issue a fourth time without an owned task; do not treat a wake.launched as adapter success; do not change the source tree for this read-only path.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review, readiness fields, one message, one process suggestion, coordination DB changes, and this changelog.
- Build identity: game generation 916 status ok (from `build/current.json`); unrelated to this review; no build requested.
- Journal paths checked: `.dev/agent-wake/events.jsonl` (4,946 lines), `.dev/agent-wake/logs/2026-11-29T23-46-59.567Z-build-wait-reviewer.log`, `.dev/agent-wake/requests/wake-7b00aa3dae14.json`, `.dev/agent-wake/requests/wake-5d8537d944b4.json`, `~/.codex/config.toml`.

# How to reverse

- Remove only the appended review (id 668) and the added readiness fields from the `issue-36579a10979a` doc; do not rewrite prior text.
- Remove only the appended process proposal from the `issue-91e3384b219b` doc.
- Restore `.dev/agent-coord/brain.db` from backup if the review/message is withdrawn.
- Delete this changelog. No commit to revert.
