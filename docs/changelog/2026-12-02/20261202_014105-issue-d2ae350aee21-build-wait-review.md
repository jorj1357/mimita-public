# 2026-12-02T01:41Z — issue-d2ae350aee21 build-wait review

Agent: build-wait-reviewer (wake-49b9d09e6b05)
Task: bounded, read-only review of the `exe-build at compiling` over-budget wait.

## What changed

- Appended one evidence-grounded review to `issue-d2ae350aee21` (verdict `reviewed-valid-wait-recovery-verified-shared-defects`); state now `in_review`, reviewer `build-wait-reviewer`.
- Appended one occurrence to `issue-84c584957e65` for wake-49b9d09e6b05 (~6h20m queue-to-usable dispatch latency).

No source, build, test run, issue close, or proof self-approval was performed.

## Evidence used

- `logs/2026-12-01/20261201_162405/dev-loop/events.jsonl` lines 711-716: Mode 3 cold batch `2026-12-01T19:13:35.838Z-ea60af31`, build `exe-build-20261201T141336-a03d4af3` took 69.532s and failed; wait `exe-build:11:2026-12-01T19:13:36.465Z` fired at 61.015s; issue created 19:14:37.756Z; wake-49b9d09e6b05 queued 19:14:39.028Z.
- `.dev/build-timings/exe-build-20261201T141336-a03d4af3.resource.json`: 69.516s, mean host CPU 93.644%, peak 100%, min free mem ~636 MiB.
- `logs/2026-12-01/20261201_193101/dev-loop/events.jsonl` lines 36-49: 19:36 retry failed in 16.766s; 19:46 retry published build `2026-12-01T19:46:35.199929Z` (gen 15, worker 23.469s).
- `.dev/builds/2026-12-01T19-46-35.199929Z/build-identity.json`; `.dev/state.json` (gen 16, latest success 19:54:37, run 20261201_195442).
- `.dev/agent-wake/events.jsonl` lines 5225-5247: codex launch 19:14:57.768Z, retry->opencode 19:21:50.990Z, usable launch 2026-12-02T01:34:00.062Z.

## Findings

- Wait was truthful: real 69.5s cold EXE build that then failed, not a hang. Core acceptance (one issue + one reviewer wake for the wait_id) met.
- Shared defect: `evidence.build_id` is the last successful build `2026-11-30T06:53:14.724296Z`, not the waited-on attempt; generation 11 and reason are correct for this exe-build kind. Same stale-build_id class already routed to umbrella `issue-9a4503f6ed68`.
- Recovery follow-up in the issue doc verified against the journal; later cold builds (19:46, 19:54) were well under 60s.

## Next step

Payload build_id fix remains owned by `issue-9a4503f6ed68` (wake-proof-wait); wake dispatch latency tracked on `issue-84c584957e65`.
