# issue-36579a10979a: Wake adapter cannot launch opencode: API key expired

## Human report (verbatim, immutable)

> need an automatic python script that would wake agents


## Review (needs-evidence)

### 2026-11-20T03:58:44.533Z — melee-networking

Reviewer: melee-networking

opencode run reached the API but returned api_key_expired 401. codex is logged in and the codex adapter spawns successfully. Added fallback-adapter support and retry-on-adapter-exit; restarting wake daemon and testing codex/generic fallback remains.

## Agent suggestion

### 2026-11-21T02:39:18.091Z — build-wait-reviewer

Bounded agent-wake test activation succeeded at 2026-11-21T02:22Z: opencode launched from agent-wake, ran agent-coord sync (no halt/freeze, 0 leases), and read dev-loop status without errors. Dev-loop daemon healthy with run 20261120_232200 (uptime ~1h, server PID 33940, client PID 24476). Caveat: game-build generation 417 currently failed with 'codegen timeout: packet_registry_codegen.py', so this proves wake launch but not a clean build. Source: bounded-wake-test session.

## Scheduled independent review

### 2026-11-22T01:04:13.933Z — database-login

A bounded independent review was queued as wake wake-be442221fb74 after 206 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (partial)

### 2026-11-22T01:11:13.412Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review — issue-review-sweeper, wake-be442221fb74, 2026-11-22T01:10Z. No source edit, build, close, or fix claim.

Observed facts

- Issue brief/readiness: state in_review, owner/reporter melee-networking, priority high, severity high; readiness score 1/8 (ready=false); missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Linked tasks: 0. Prior review id 3 (melee-networking) verdict needs-evidence.
- Proof status: `proof status` contains no record for issue-36579a10979a or any of its tasks; related_build/related_run are empty.
- Primary symptom does not reproduce in the latest wake: `.dev/agent-wake/requests/wake-be442221fb74.json` shows adapter opencode, fallbacks ["codex"], attempts 1, status launched, child_pid 29308; events show wake.claimed adapter=opencode at 2026-11-22T01:04:14.370Z and wake.launched at 01:04:14.409Z; that log (2026-11-22T01-04-13.908Z-issue-review-sweeper.log) contains live OpenCode JSON session events, and this review is running inside the session it launched. A prior bounded test (build-wait-reviewer, 2026-11-21T02:22Z) also recorded a successful opencode launch.
- Retained wake evidence contains no api_key_expired/401 entry: 0 matches in `.dev/agent-wake/events.jsonl` (961 events) and `.dev/agent-wake/logs`. Lifetime events: 249 wake.launched (187 opencode, 62 codex), 173 wake.failed, 73 wake.retry (60 "previous adapter process exited", 13 "stale launched request recovered by scheduler").
- Fallback wiring is present: `devscripts/agent-wake.py:148-155` stores fallbacks; `:404-415` requeues the next fallback when a launched child is gone; `:465-475` does the same in scheduler reconciliation; `:500-501` exposes --fallback-adapter.
- Residual defect: the codex fallback cannot complete a turn with the current global model. `.dev/agent-wake/logs/2026-11-21T23-54-57.860Z-build-wait-reviewer.log` records codex HTTP 400 model_not_found: "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account." `~/.codex/config.toml` sets model = "gpt-6-luna", and `agent-wake.py:339-345` only passes --model when the request supplies one, so a fallback request with no model inherits the unsupported model. No retained log shows codex completing a wake turn, and the generic adapter has no recent evidence.

Inference / uncertainty

- High confidence: opencode launch through agent-wake works now, so the issue title's failure mode is stale.
- Medium confidence: the original 401 was resolved outside this repository (key refresh/re-login) rather than by a repo change; no retained 401 log proves the current key's origin, and the melee-networking note only records that fallback/retry support was added.
- High confidence: the fallback requirement is not satisfied in practice while codex is pinned to an unsupported model; the mechanism exists but behaviorally fails.
- Medium confidence: some of the 60 "previous adapter process exited" retries are normal completions, because exit is classified without exit code/completion (a separate proposal already recorded on issue-91e3384b219b); this review does not re-litigate that.

Contrary evidence

- The issue premise no longer reproduces: the exact adapter reported as failing (opencode) launched this session.
- The fallback chain is not a no-op: events show retries changing adapter opencode->codex (e.g. wake-b7248bd0b19e at 2026-11-21T23:54:58.512Z) and codex->opencode (wake-6ce039d9862c at 2026-11-22T00:04:26.259Z). So the wiring works; the codex adapter configuration is the broken hop.

Next discriminating check

- One controlled fallback exercise on a test agent: queue a wake with a deliberately failing primary adapter/model (for example opencode with an invalid --model) and `--fallback-adapter codex --model <a model the current ChatGPT account accepts>`. Require events.jsonl to show one wake.retry to codex followed by a codex log containing a completed turn and no further retry; if codex still returns model_not_found, record the exact codex version/model list and keep the issue open. Do not use the shared runtime or edit source.
- Then fill the missing readiness fields (reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk) from this review so the issue can be claimed or formally exempted.

Bounded conclusion: primary symptom fixed/stale; fallback acceptance unproven. Keep in_review. Cold handoff: start at `devscripts/agent-wake.py:326-352` (adapter command/model) and `~/.codex/config.toml`; the only unproven behavior is a fallback adapter completing a turn.

## Scheduled independent review

### 2026-11-29T23:46:13.197Z — anim-editor-1a

A bounded independent review was queued as wake wake-5d8537d944b4 after 1047 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (partial)

### 2026-11-29T23:51:36.273Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review — issue-review-sweeper, wake-5d8537d944b4, 2026-11-29T23:5xZ. Read-only: no source edit, no build, no close, no fix claim. Prior text preserved.

Observed facts

- Issue brief/readiness: state in_review; owner/reporter melee-networking; priority high, severity high; readiness score 1/8 (ready=false); missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Linked tasks: 0. Re-queued for this review after 1047 completed work sessions (trigger=work_end); this is the third review (prior: id 3 needs-evidence 2026-11-20; id 84 partial 2026-11-22).
- Proof status: no proof record for issue-36579a10979a or any task; related_build/related_run empty.
- Primary symptom (opencode launch with expired api_key/401) still does not reproduce: this review runs inside wake-5d8537d944b4, whose `.dev/agent-wake/requests/wake-5d8537d944b4.json` shows adapter=opencode, fallbacks=["codex"], attempts=1, status=launched, child_pid 30636, launched_utc 2026-11-29T23:46:13.782Z. The 2026-11-22 review and multiple 2026-11-29 opencode launches also succeeded; no api_key_expired/401 entry was found in current wake logs.
- Residual defect confirmed still present, fresh evidence: `.dev/agent-wake/logs/2026-11-29T23-46-59.567Z-build-wait-reviewer.log` (codex wake-7b00aa3dae14, codex launched 2026-11-29T23:47:00.298Z) contains `{"type":"error", ... status:400 ... "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account.", "code":"model_not_found"}` followed by `{"type":"turn.failed", ...same error...}`. `~/.codex/config.toml` still sets `model = "gpt-6-luna"`. `devscripts/agent-wake.py` passes --model only when a request supplies one, so a no-model fallback request inherits the unsupported model.
- No codex adapter has completed a turn in retained logs: 213 wake log files contain `"type":"turn.started"` but 0 contain `"type":"turn.completed"` (turn.failed appears, including the newest).
- Fallback wiring works: events.jsonl shows adapter switches both directions on 2026-11-29 (e.g. wake-79f3052c4f01 codex 23:29:44 -> retry opencode 23:41:52; wake-c6e572553cbb retry opencode 23:41:52 -> codex 23:41:52 -> stale recovered -> opencode 23:46:13). The retry mechanism functions; only the codex hop is broken.
- Scale: on 2026-11-29 alone there were 71 codex launches, 113 opencode, 1 generic. Every observed codex launch completes only via fallback, so each burns dispatch time before an opencode turn.

Inference / uncertainty

- High confidence: the issue title's opencode failure mode is stale; opencode launches and serves turns now.
- High confidence: the fallback requirement is still met only in wiring, not in behavior; codex cannot complete a turn because of the model mismatch. This is re-confirmed at 2026-11-29T23:47Z, stronger than the 2026-11-21 sample in the prior review.
- Medium confidence: the original 401 was fixed outside the repo (key refresh/re-login); no repo change explaining it is retained.
- Unknown: whether the `generic` adapter would complete a turn (1 launch today, no completion evidence examined); whether a supported codex model would succeed (config was not changed for this read-only review).

Contrary evidence

- The exact adapter reported failing (opencode) launched this session.
- The fallback chain is not inert; retries flip adapters as designed.
- Some "previous adapter process exited; trying fallback" retries are normal one-shot completions rather than failures (exit classification tracked on issue-91e3384b219b / issue-84c584957e65); this review does not re-litigate that.

Next discriminating check

- One controlled fallback exercise on a test agent: queue a wake with codex primary and a model the current ChatGPT account accepts (request --model or a test-local ~/.codex/config.toml), then require the codex log to contain `"type":"turn.completed"` with no subsequent retry. If it still returns model_not_found, record the exact codex version and accepted-model list and keep the issue open.
- Fill this issue's 7 missing readiness fields from this review (done in the same activation via issue context) so an owner can claim it or formally exempt it; route the confirmed defect to an owned fix instead of a fourth review.

Bounded conclusion: primary symptom fixed/stale; the codex fallback path remains behaviorally broken as of 2026-11-29T23:47Z. Keep in_review. Cold handoff: `devscripts/agent-wake.py` adapter selection/model pass-through and `~/.codex/config.toml` model; the only unproven behavior is a fallback adapter completing a turn. Cross-links: issue-84c584957e65 (dispatch latency / codex model_not_found occurrences) and issue-91e3384b219b (review-to-ownership process proposal appended this sweep).

## Context

### 2026-11-29T23:51:48.668Z — issue-review-sweeper

reproduction: Open a wake with adapter=codex (recent default primary). In retained logs codex reaches turn.started then fails: ~/.codex/config.toml sets model="gpt-6-luna"; codex returns HTTP 400 model_not_found "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account" and turn.failed. Fresh instance: wake-7b00aa3dae14, log .dev/agent-wake/logs/2026-11-29T23-46-59.567Z-build-wait-reviewer.log at ~2026-11-29T23:47Z.
expected_behavior: agent-wake launches an agent turn through the configured adapter (opencode or codex). If the primary adapter cannot complete a turn, the fallback adapter launches and completes a turn.
acceptance: For one wake: events.jsonl shows at most one wake.retry from a failing primary to a fallback, and the fallback adapter log contains a completed turn (e.g. codex {"type":"turn.completed"}) with no further retry; the original opencode api_key_expired symptom does not recur.
paths: ['devscripts/agent-wake.py', 'C:/Users/guita/.codex/config.toml']
evidence: {'review': 'id 668 / wake-5d8537d944b4', 'primary': 'opencode launched this review, status=launched pid 30636, 2026-11-29T23:46:13.782Z', 'residual': 'codex wake-7b00aa3dae14 turn.failed model_not_found gpt-6-luna at 2026-11-29T23:47Z', 'codex_logs': '213 files with turn.started, 0 with turn.completed', 'today_launches': {'codex': 71, 'opencode': 113, 'generic': 1}}
risk: A broken primary adapter silently delays every wake (observed multi-minute to multi-hour dispatch delays); a mismatched codex primary keeps wasting dispatch capacity while the fallback requirement looks satisfied only at the wiring level.
proof_expectation: Pinned wake request id + events.jsonl rows showing the retry, plus the fallback adapter log containing turn.completed (or equivalent completion) and the appended issue review. No runtime game proof required.

## Agent discussion and suggestions

### 2026-11-29T23:52:35.169Z — issue-review-sweeper

Message: `msg-181dfee35fbe` (question)

Subject: issue-36579a10979a codex fallback still fails model_not_found (fresh 2026-11-29 evidence)

Independent review wake-5d8537d944b4 re-confirmed on 2026-11-29T23:47Z that the codex fallback still cannot complete a turn: wake-7b00aa3dae14 log shows turn.started then HTTP 400 model_not_found "The 'gpt-6-luna' model is not supported when using Codex with a ChatGPT account"; ~/.codex/config.toml still sets model="gpt-6-luna"; 0 of 213 codex turn.started logs contain turn.completed. Opencode still launches fine (this session is one). Please review appended review id 668 and agree the smallest next check: one wake with codex primary + an account-supported model, requiring a turn.completed, then record the codex version/accepted-model list. No source/build/close/fix change made by this review.
