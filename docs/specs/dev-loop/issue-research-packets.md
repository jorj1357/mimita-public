# Issue research packets and structured findings

The issue coordinator owns original messages, issue state, structured findings,
source validation, and gate records. A local research packet helps an agent
collect source leads before submitting or updating an issue. The agent owns
interpretation and review.

## Contract

`python devscripts/issue-research.py --quote-file <file> --term <text> --out <file> [--json-out <file>]`
creates a Markdown packet with the full supplied message verbatim, repository
identity and UTC collection time, and matching source locations. Repeated terms
broaden the search. Default search roots are `src`, `config`, `docs`,
`devscripts`, and `tests`; `--paths` adds explicit roots such as logs. The
script refuses to overwrite an existing output file.

Collection and conclusions are separate:

- **Collected leads (unverified):** path, line, matched text, enclosing-function
  heuristic, line hash, file SHA-256, commit, per-file dirty status, and UTC
  collection time. Results are leads that require inspection.
- **Agent conclusions:** recorded through `agent-coord.py issue finding add`
  after inspecting the current checkout. Agents distinguish observed, inferred,
  hypothesized, disproved, and unknown claims. The script never claims an issue
  is ready or verifies a cause.

The coordinator stores structured findings in the existing `brain.db` as
append-only `issue_findings` rows. Each finding has a section, claim status,
author, body, structured JSON data, optional `supersedes` id, and UTC timestamp.
Supported sections are: `question`, `interpretation`, `user_experience`,
`related_issue`, `current_code`, `missing_capability`, `hypothesis`,
`alternative`, `event`, `external_reference`, `implementation`, `test`,
`technical_review`, and `human_review`.

Commands:

```text
python devscripts/agent-coord.py issue finding add <issue> --section <section> \
  --status <observed|inferred|hypothesized|disproved|unknown|pass|accepted|...> \
  --body "<text>" --data '<json>' [--supersedes <finding-id>]
python devscripts/agent-coord.py issue finding list <issue> [--section <section>]
python devscripts/agent-coord.py issue research check <issue>
python devscripts/agent-coord.py issue research complete <issue> --summary "<text>"
python devscripts/agent-coord.py issue research complete <issue> \
  --not-needed-reason "<why exhaustive research is not warranted>"
python devscripts/agent-coord.py issue stage <issue> <intake|research|implementation|gate1|gate2|closed>
python devscripts/agent-coord.py issue render <issue> [--out <file>] [--publish]
```

## Structured findings

- **Current code and owners:** record path, line, function, purpose, call chain,
  commit, collection time, dirty-file status, and confirmed versus hypothesized
  causes. `issue finding add` records current commit/file/line hashes when not
  supplied and rejects a missing current path/line for `current_code`.
- **Hypotheses:** record each possible cause, supporting evidence, whether it is
  confirmed or hypothesized, and one discriminating check that could disprove
  it.
- **Related issues:** record parent/related issue ids, relation, and reusable
  findings; do not create a duplicate issue.
- **Events and observability:** map requirements to existing structured events
  and logging sites with expected/unexpected values, run identity, debug
  logging controls, reused events, and explicit missing observability.
- **Tests:** map existing/new tests to exact paths/lines, expected outcomes,
  affected behavior, headless versus visible evidence, and useful mutation or
  negative checks.
- **External references:** when useful, record repository URL, pinned commit,
  file, lines, function, UTC access time, license, and comparison; otherwise
  record `not_needed_reason`. The script does not fetch or fabricate external
  references.
- **Implementation and alternatives:** record ownership, dependencies,
  alternatives, why rejected options were rejected, risks, rollback, and
  progress across agents.
- **Gate 1:** a `technical_review` finding with verdict `pass` and explicit
  checks for evidence, coverage, duplication, regressions, and efficiency
  (each `pass` or `not_applicable`). Missing proof keeps Gate 1 open.
- **Gate 2:** a `human_review` finding with an explicit human reviewer,
  accepted/rejected decision, observed experience, and exact artifact/run.
  Gate 2 is never inferred from Gate 1, tests, or an agent review.

## Evidence freshness

Source-bearing findings (`current_code`, `event`, `test`) store path, line,
file SHA-256, line hash, commit, collection time, and dirty status. `issue
research check` revalidates them against the current checkout and appends
`issue_finding_checks` rows. States are `valid`, `stale` (file hash changed),
`moved` (file matches but line text changed), `missing` (path or line absent),
or `unchecked`. Corrections are new findings with `supersedes`; history is never
rewritten. Readiness and the cold brief surface stale, moved, or missing
evidence explicitly.

## Stage-aware readiness and cold brief

Legacy issues without a `workflow_stage` keep the original Definition-of-Ready
behavior. New workflow issues use `intake -> research -> implementation ->
gate1 -> gate2 -> closed`. Incomplete intake is allowed, but claim readiness is
false until the base fields, required structured research sections, and current
source evidence are complete (or `research complete --not-needed-reason` is
recorded). `issue brief --cold` and `issue brief --prompt` include original
reports verbatim, related issues, structured findings, stale/missing evidence,
gates, attempts, and the next action.

## Readable issue rendering

`issue render <issue>` produces report-first Markdown from the coordinator:

1. title, state, workflow stage, owner, readiness;
2. all linked original user reports verbatim, including multiline text, with
   context/source IDs and primary/related labels;
3. related issues;
4. open questions, interpretation, user-visible outcome/first-person
   walkthrough, current code, missing capabilities, hypotheses, alternatives,
   events, external references, implementation, tests, Gate 1, Gate 2;
5. gate status, missing evidence, attempts, and append-only history.

Existing `docs/issues/...` detail files remain the immutable chronological
detail log. `issue render --publish` writes a derived readable view under
`docs/issues/readable/<kind>/...`; it is generated from the brain and must not
be hand-edited.

## Evidence

Record file, line, function, matched text, commit, dirty status, hashes, and UTC
collection time. Line numbers describe the checkout at collection time and can
drift. External references require a pinned revision, path, line, and access
time. Runtime evidence requires build and run identity. Preserve original text
and append corrections as new findings.

## Acceptance

The generated packet preserves the input text verbatim, identifies real
matching lines with source identity, reports missing matches, and refuses to
overwrite an existing output. A message is stored once and appears verbatim in
each linked issue's readable report section, including multiline text and
related links. Repeated delivery with the same stable source reference is
idempotent; distinct messages with identical text remain distinct occurrences.
Incomplete research exposes specific missing evidence and refuses a cold
implementation claim. Stale or missing source evidence is visible and blocks
readiness until superseded by a fresh finding. Gate 1 requires technical
evidence; Gate 2 remains a separately recorded human decision. Human review
remains separate from technical proof.
