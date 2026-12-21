# Issue intake and triage

Use this workflow when a user reports a problem, an agent finds friction, or a
document contains a TODO that needs clarification.

## Rules

- Preserve the human report verbatim. Do not paraphrase it in place of the
  original.
- The shared brain is the live state. `docs/issues/` is the append-only durable
  record. Every new issue must include all required fields; incomplete creation
  is rejected. User messages are also recorded once by the automatic
  user-context relay and linked to the primary issue.
- Do not edit a spec or TODO to resolve an issue until the user has clarified
  the intended behavior.
- Every issue has a state, owner, and next action, or it is explicitly
  deferred with a reason.
- A task is complete only with its class-appropriate evidence.
- Any nontrivial finding, uncertainty, hypothesis, recommendation, proposed
  test, or counterexample communicated to the user must also be appended to
  the relevant shared issue before or alongside the reply. If no suitable
  issue exists, create one with the full required fields. Do not leave useful
  discoveries only in chat.
- Clearly label each statement as observed, inferred, hypothesized, disproved,
  or still unknown. Attach the exact build/run/journal/path and timestamp where
  available, plus the next check that could confirm or reject it.
- Keep issue records useful to an agent taking over cold: include enough
  current state, evidence, attempts, constraints, risks, and next steps that
  the agent does not need private conversation history.
- A cold handoff includes exact reproduction/configuration, expected versus
  observed behavior, code owner/function/path, claim labels and counterevidence,
  build/run/process identity, matching journal and artifact paths, failed
  attempts, acceptance/proof criteria, risk/rollback, blockers, and the next
  discriminating check. Missing evidence stays explicitly missing; never infer
  it from a prior agent's private memory. See
  `docs/specs/dev-loop/agent-context-contract.md` for the complete field set.
- The cold-handoff payload is `agent-coord issue brief <id> --prompt`. It
  renders the Definition of Ready, good/bad events, evidence, tasks, leases,
  and the last attempts. The contract and the append-only `issue_attempts`
  ledger are in `docs/specs/dev-loop/agent-issue-contract.md`. Claim only when
  `issue readiness` is true; otherwise fill the brief or mark
  `needs_clarification` with a question. `issue metrics` reports first-attempt
  success, attempts per issue, reopen rate, and time-to-green from the ledger.
- Continue improving an open issue over time. Append new evidence, failed and
  successful reproductions, test plans/results, alternative explanations,
  proposed fixes, metric comparisons, and dissent. Preserve earlier claims and
  quotes; mark claims superseded or disproven with new evidence instead of
  rewriting history.

## Structured issue workflow commands

Use these existing coordinator commands when a report needs investigation
before implementation. The full contract is in
`docs/specs/dev-loop/issue-research-packets.md` and
`docs/specs/dev-loop/agent-issue-contract.md`.

```text
# Capture an incomplete report now; the message is stored once by source_ref.
python devscripts/agent-coord.py issue intake "<title>" --quote "<verbatim report>" \
  --source-ref "<stable message id>" --summary "<scope>" --kind bug

# Collect unverified source leads (never overwrites an existing packet).
python devscripts/issue-research.py --quote-file <file> --term <text> \
  --out <packet.md> [--json-out <packet.json>]

# Record agent-verified structured findings; use --supersedes for corrections.
python devscripts/agent-coord.py issue finding add <issue> --section current_code \
  --status observed --body "<what was inspected>" \
  --data '{"path":"src/example.cpp","line":42,"function":"owner","purpose":"...","call_chain":"..."}'
python devscripts/agent-coord.py issue finding add <issue> --section hypothesis \
  --status hypothesized --body "<claim>" \
  --data '{"discriminating_check":"<one check that could disprove it>"}'
python devscripts/agent-coord.py issue research check <issue>
python devscripts/agent-coord.py issue research complete <issue> --summary "<coverage>"
python devscripts/agent-coord.py issue research complete <issue> \
  --not-needed-reason "<why exhaustive research is not warranted>"

# Read the same structured fields cold or render report-first Markdown.
python devscripts/agent-coord.py issue brief <issue> --cold
python devscripts/agent-coord.py issue brief <issue> --prompt
python devscripts/agent-coord.py issue render <issue> --out <issue-readable.md>
```

Required structured sections before `issue research complete` (unless a
`not-needed-reason` is recorded): `interpretation`, `user_experience`,
`related_issue`, `current_code`, `missing_capability`, `hypothesis`,
`alternative`, `event`, `external_reference`, `implementation`, and `test`.
`event` and `test` findings must map exact paths/lines and expected/unexpected
values or explicitly record missing observability. `external_reference` may
record `not_needed_reason` instead of an external URL. `current_code`, `event`,
and `test` findings are revalidated against the current checkout; stale,
moved, or missing evidence is visible in readiness and the cold brief.

Gate 1 requires verified Level 1 runtime/regression evidence plus a passing
`technical_review` finding covering evidence, coverage, duplication,
regressions, and efficiency. Gate 2 is a separate `human_review` decision by a
named human reviewer observing the exact Gate 1 artifact/run; an agent cannot
self-approve it.

## Staleness labels and sweep

An open issue is not automatically a current issue. Every audit note must carry
the current generation, run ID, journal path, and date, plus one label:

| Label | Meaning |
|---|---|
| `REPRODUCED` | Current generation and a fresh run show the same bad event. |
| `HARNESS-ONLY` | The scripted test path fails but a human/manual path works. |
| `LIKELY-FIXED` | The code changed and the current generation lacks the bad event; one confirm run remains. |
| `STALE` | The last evidence is from an older generation and the path changed. |
| `DEFERRED` | Real, but explicitly later scope with a spec or decision link. |
| `DONE` | Closed with a resolution and evidence. |

Bounded sweep:

1. List open issues touched in the last 7 days.
2. For each, find the newest matching run journal and its generation.
3. Search for the exact bad event or its expected replacement.
4. Mark `NEEDS-RETEST` if no current-generation evidence exists.
5. Close only with a resolution plus evidence; otherwise re-scope or defer.
6. Append the label and evidence to the issue; never rewrite the original quote.

Use one canonical vocabulary from
`docs/architecture/naming/canonical-names.md` in issue titles and audit notes.

## Planning ultra mode

A new or reopened issue may be worked as a plan activation before any code
edit. The shape is `recon` → `evidence` → `plan`; the full contract is
`docs/specs/dev-loop/planning-ultra-mode.md`.

- A plan activation may read specs, code, prior issues, live processes, and run
  isolated tests on an already published generation or EXE through the root
  dev-loop. It records the run ID and journal path.
- It may not edit source or config, start a build, approve a build, or start a
  second dev-loop. If the next check needs a new build, the activation writes a
  build-friction note and hands off.
- The output is one planning packet appended to the issue, then:

  ```text
  python devscripts/agent-coord.py issue plan-ready <issue-id> \
    --packet docs/handoffs/<packet>.md --estimate-hours <n> \
    --next-check "<one discriminating check>"
  ```

  The command refuses an issue that is not readiness-true, a packet path that
  does not exist, or a missing next check. It does not assign an owner.
- A builder claims a `plan_ready` issue, re-reads `issue brief <id> --cold`, and
  begins at the packet's smallest next check. Do not redo the packet's observed
  work; extend it with dated evidence if reality changed.

## Two gates and issue postmortem

For behavior work, keep intent/proof design, implementation proof, human
acceptance, and the retrospective as separate recorded stages. This is a work
process over the existing issue and proof records; it does not create another
issue database or replace the existing issue state machine.

1. **Intent** — write what the user wants in observable terms. The assistant
   may draft from the request and existing project direction; ask the user only
   when a decision would materially change scope or behavior.
2. **Behavior sketch** — translate the intent into game/code concepts. For
   script-authored behavior, record which rules belong in Luau and which
   primitives remain native-engine responsibilities.
3. **Capability inventory** — inspect the current repository HEAD, routed specs,
   source, configuration, events, tests, and existing run evidence. Label each
   capability present, partial, absent, or unverified. This is investigation,
   not an agent implementation assignment.
4. **Proof design (hold point)** — before code changes, define each requirement's
   good and bad runtime events, exact expected/actual fields and units, causal
   ordering and identity links, setup exclusion, independent observation,
   positive/negative controls, mutation, linked regressions, and performance
   measurements. Reuse existing scenario runners and event owners. Record
   missing observability as a prerequisite instead of pretending the oracle is
   strong. ChatGPT may propose this matrix; the implementation agent must
   inspect the repository and challenge unsupported assumptions before coding.
5. **Change plan** — list each source/config/spec path and owner, the relevant
   functions, current behavior, intended behavior, deletions/additions, and
   rollback. The plan belongs in the issue or its linked spec, not only chat.
6. **Implementation** — an agent reads and writes code against the accepted
   contract. Preserve unrelated working-tree edits.
7. **Gate 1: automated and runtime proof** — the implementation agent records
   build and pinned-run identities separately; demonstrates expected and actual
   values, event presence/absence/order, linked regression results, and a
   deliberate mutation that makes the relevant assertion fail before restoring
   the implementation and showing it pass. Performance is measured throughout
   the work and checked against the relevant budgets. A green build or synthetic
   fixture alone is not runtime proof. Missing proof keeps the gate open.
8. **Gate 2: human acceptance** — after Gate 1, the human observes the exact
   pinned behavior and records accepted/rejected plus any missed detail. A
   Gate 1 miss is an oracle/coverage gap: improve the proof and repeat Gate 1.
   A Gate 2 miss is a product/feel gap: record the observation, update the
   contract or expose supported JSON/Luau tuning, and repeat the affected gates.
   These diagnoses are hypotheses until the issue evidence supports them.
9. **Done and retrospective** — only after required gates pass, append the UTC
   ISO 8601 completion time and a postmortem to the issue: friction, difficult
   steps, failed approaches, lessons, what to change next time, and measured
   idea-to-Gate-1/Gate-2 elapsed time. Use the existing issue timeline/time
   ledger and append-only discussion. Keep the earlier attempts intact.

The desired “99.99999% implemented” standard means unusually strong evidence,
not a statistical confidence claim. Report exactly which requirements were
proven, which were human-accepted, and what remains unknown; do not convert a
passing test suite into a numerical probability without a calibrated model.

## Aging and time review

`issue report --aged` lists open issues oldest first and marks an issue `stale`
after seven days without recorded activity. `issue time` shows active, wait,
estimate, and actual hours; `time report` groups them by issue and agent. Use
these in triage to choose between continuing, re-scoping, or deferring with a
reason. Never close an issue to improve a time number; close on proof.

## Steps

1. Register and synchronize:

   ```text
   python devscripts/agent-coord.py begin --agent <name> --task "<task>"
   python devscripts/agent-coord.py sync --agent <name>
   ```

2. Record the issue with the exact quote:

   ```text
   python devscripts/agent-issue.py --agent <name> --title "<title>" \
     --quote "<verbatim user report>" --source user --via <name> \
     --kind bug --severity high --summary "<scope>" \
     --reproduction "<steps>" --expected-behavior "<observable result>" \
     --acceptance "<measurable pass>" --paths <paths> \
     --evidence '{"source":"user"}' --risk "<risk>" \
     --proof-expectation "<runtime event/journal>"
   ```

   For a TODO scan, use `--source docs` and put the path, line, and exact text
   in the quote. Do not edit the document.

3. Triage it into tasks and steps:

   ```text
   python devscripts/agent-coord.py issue triage <issue-id> \
     --summary "<scope>" --owner <agent> --priority high
   python devscripts/agent-coord.py task add <step-1> --title "<step>" \
     --owner <agent> --issue <issue-id> --acceptance "<evidence>"
   python devscripts/agent-coord.py task add <step-2> ...
   python devscripts/agent-coord.py task dep <step-2> <step-1>
   python devscripts/agent-coord.py issue link-task <issue-id> <step-1>
   ```

4. Assign or hand off. Use `issue assign`, `task owner`, and
   `send --kind handoff.request`. A receiving agent accepts at its next
   activation with `reply` or `handoff.accepted`.

5. Defer explicitly:

   ```text
   python devscripts/agent-coord.py issue defer <issue-id> \
     --reason "<why>" --until "<UTC date/time>"
   ```

6. Ask the user when a document or report is ambiguous:

   ```text
   python devscripts/agent-coord.py issue clarify <issue-id> \
     --question "<exact question>"
   ```

   Keep the issue in `needs_clarification` until the user answers. Append the
   answer as a new quoted entry; never rewrite the original.

7. Record activity and evidence:

   ```text
   python devscripts/agent-coord.py activity set --phase working \
     --issue <issue-id> --paths <paths> --next-step "<next>"
   python devscripts/agent-coord.py issue review <issue-id> \
     --verdict pass --body "<evidence and limitations>"
   ```

   On each completed activation, do one bounded development-process check. Add
   a specific, evidence-backed improvement proposal and metric to the best
   existing issue when the work supports it; otherwise do not create generic
   process chatter. The general review scheduler also rotates one independent
   issue review after five completed work sessions or 30 minutes when another
   agent activation occurs. Its behavior and limits are defined in
   `docs/specs/dev-loop/agent-coordination.md`.

8. Record proof before completion. A behavior task or issue needs a verified
   `runtime_proven` proof or a reasoned exemption:

   ```text
   python devscripts/agent-coord.py proof task-add <task> \
     --paths <paths> --build-id <id> --generation <n> \
     --run-id <id> --journal <events.jsonl> \
     --event <event> --field "<key>=<value>"
   python devscripts/agent-coord.py proof task-verify <proof-id>
   ```

   Docs/tooling-only work uses:

   ```text
   python devscripts/agent-coord.py proof exempt <task> \
     --paths <paths> --reason "<why runtime proof is not applicable>"
   ```

   Issue-level live evidence is recorded separately. `unit` is only for
   genuinely isolated logic; `integration` requires a pinned generation and
   events:

   ```text
   python devscripts/agent-coord.py proof record <issue-id> \
     --kind integration --generation <n> --run-id <run-id> \
     --server-journal <events.jsonl> --client-journal <events.jsonl> \
     --event <event>
   python devscripts/agent-coord.py proof verify <evidence-id>
   ```

   A documentation-only issue may use an explicit issue exemption:

   ```text
   python devscripts/agent-coord.py issue exempt <issue-id> \
     --reason "<why runtime proof is not applicable>" --paths <paths>
   ```

9. Close only with proof or exemption:

   ```text
   python devscripts/agent-coord.py issue close <issue-id> \
     --resolution "<what changed>" \
     --evidence "<changelog/build/run/journal/evidence-id>"
   ```

## Board

Run `python devscripts/agent-coord.py board` to see every agent's current
phase, task, issue, paths, build, game generation, run, blocker, and next step.
Use `--json` for tooling. `board` shows live work; `issue report --aged` and
`time report` show the accumulated time and age per issue.

