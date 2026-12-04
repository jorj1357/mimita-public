# Planning ultra mode: issue time, age, timeline, and plan_ready

Date: 2026-12-04.
Issues: `issue-3de4754c2f43`, `issue-15e7e3e87186`, `issue-5da123244c75`,
`issue-b0416c4ebae0` (closed); `issue-7e3fc63e695f` (plan_ready),
`issue-0daf36def66a`, `issue-01174c9e9a9b`, `issue-8d9629b69ce6` (open).
Lane: `planning-ultra-mode`.

## Change

The coordination brain now measures what an issue cost and what was already
tried, and a plan activation can hand a cold agent a claimable packet.

- `devscripts/agent_coord.py`:
  - `begin --issue <id>` attaches the activation to its issue.
  - `issue time <id>` reports active, wait, total, estimate, actual, variance,
    activations, builds, evidence, proofs, runs, and per-agent split.
  - `issue age <id>` reports age, `<1h`/`<1d`/`<1w`/`<1m`/`<1y`/`>1y` bucket,
    human age text (`4d 3h`), state age, idle time, and the seven-day stale flag.
  - `issue timeline <id>` merges created, quotes, reviews, evidence, build
    requests, work start/end, plan-ready, and task proofs in UTC order.
  - `issue report --aged` lists open issues oldest first with stale flags.
  - `time report --by-issue --by-agent` shows where activation time went.
  - `issue brief <id> --cold` adds timeline, reviews, and evidence rows.
  - `issue plan-ready <id> --packet <path> --estimate-hours <n>
    --next-check "<check>"` refuses an unready issue, a missing packet, or a
    missing next check, then sets `plan_ready`, `plan_path`, and the estimate.
- `docs/specs/dev-loop/planning-ultra-mode.md`: new spec (purpose, evidence
  contract, template, ordering, failure modes, budgets, acceptance, migration,
  decision log).
- `docs/specs/dev-loop/agent-coordination.md`: `begin --issue`, time/age/
  timeline commands, `plan_ready` state, acceptance.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: cold brief and
  planning clocks; `plan_ready` is not completion.
- `docs/specs/dev-loop/agent-self-improvement.md`: agent-time metrics and
  evidence-before-implementation.
- `docs/workflows/issue-intake-and-triage.md`: planning ultra mode and aging
  review sections.
- `docs/ROUTER.md`: planning route.
- `AGENTS.md`: plan-mode coordination now allows an isolated test run on an
  already published artifact and forbids source/config edits, builds, build
  approval, and a second dev-loop; `begin --issue` attributes activation time.
  This records the human decision behind the workflow.
- `docs/planning/2026-12-04-time-to-first-evidence.md`: example packet for
  `issue-7e3fc63e695f`.
- `devscripts/quality/test_agent_coord.py`: tests for the time/age/timeline/
  report split and the plan-ready refusal paths.

## Evidence

- Unit: `python -m unittest devscripts.quality.test_agent_coord...` — the two
  new tests pass (`test_issue_time_age_timeline_and_report`,
  `test_plan_ready_requires_ready_issue_packet_and_next_check`).
- Observed before: `issue time issue-397c6c6d0e90` returned
  `activation_count=0`, `active_ms=0`, `total_ms=0` with `build_count=4` and
  `evidence_count=1`.
- Observed after: synthetic session split `active_ms>0` / `wait_ms>0`, and
  `issue timeline issue-397c6c6d0e90` lists created, four build requests, and
  one evidence row in order.
- Plan gate: `issue plan-ready issue-7e3fc63e695f` set `plan_ready` with
  `docs/planning/2026-12-04-time-to-first-evidence.md` and estimate `3.0`;
  `issue show` and `issue list --state plan_ready` agree.
- Full suite still has one pre-existing failure:
  `test_build_auto_approves_under_idle_host_pressure` expects
  `resource_pressure_idle`, which no HEAD code produces. This is unrelated to
  the planning change and is recorded as follow-up; the other 54 tests pass.

## Not proven

- No game runtime event exists for coordination tooling; completion used unit
  evidence or a documentation exemption.
- Time-to-first-evidence and time-to-proof are not computed yet
  (`issue-7e3fc63e695f`, plan_ready, estimate 3 h).
- Historical sessions before `begin --issue` remain unattributed; they cannot
  be reconstructed from the brain.
