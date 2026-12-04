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

