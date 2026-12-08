# Automatic owner expiry and versioned reassignment

# Task

- Task ID: `task-owner-expiry-versioning` / `issue-91e3384b219b`
- Session ID: `session-06de32fda192`
- Owner: `codex-task-owner-expiry`
- Focus: expire inactive issue/task ownership and let any contributor resume with the next version
- Summary: Added persisted 30-minute coordinator owner claims, expiry history/events, model/session metadata, version labels, claim/transfer/release paths, and issue/task read visibility.
- Status: implemented; runtime expiry observed in the shared coordinator; induced v2/concurrency proof remains open
- Date, time, timezone: 2026-12-08T10:16:32Z
- Branch: `codex/creative-studio`
- Base commit: `b10ab757e193525c8c6cd9db005939e8d58847dc`
- Final commit: not committed

# Pre-existing changes

- Exact status output: shared checkout contains concurrent unrelated changes; this session edited only the three listed files and added this changelog.
- Files not created or modified by this session: all other pre-existing checkout changes and the other agent's `devscripts/quality/test_agent_coord.py` edit.

# Requested behavior

When an issue/task owner stops heartbeating for 30 minutes, the next coordinator command expires the claim, records who expired and when, and leaves the work open. The next contributor claims a higher ownership version (`v2`, `v3`, ...). Model and reasoning effort are recorded when supplied.

# Decision record

## Change: Use renewable, versioned claims in the existing coordinator

- Problem and observed evidence (run/issue link): issue `issue-91e3384b219b` tracked stale issue ownership. The coordinator stored plain owner strings and had no claim history/expiry deadline.
- Options considered:
  1. Keep owner strings and manually reassign stale work — rejected because `loses-attribution` and no consistent version history.
  2. Add a renewable claim history to the existing SQLite coordinator — chosen because issue/task assignment already lives there and can be swept on coordinator commands without another service.
- Why this option: it keeps stable item IDs and existing coordinator routes while making ownership temporary, auditable, and claimable by any agent.
- Falsifiable check (event or metric that proves it worked): a claim past deadline must produce `coord.issue.owner_expired` or `coord.task.owner_expired` with the prior owner/version; the next claim must have prior max version + 1 and label `<agent> vN`.
- Rollback: revert `devscripts/agent_coord.py`, the ownership rule in `agent-coordination.md`, and the canonical names row; the additive SQLite history/columns can remain unused.

# Specification alignment

- Current specification paths: [agent-coordination.md](../../specs/dev-loop/agent-coordination.md); [canonical-names.md](../../architecture/naming/canonical-names.md)
- Exact requirements: rule `R-COORD-TASK-OWNER-01`, 30-minute renewable claim, sweep on coordinator commands, expired owner/version preserved, initial base label then `v2+`, work/proof state remains open, UTC and optional model/effort metadata.
- Why the change follows the specification: the coordinator now persists claims per item ID, performs atomic expiry/claim decisions, emits lifecycle events, and exposes `owner_label` and `last_expired_owner` in reads.
- Conflicts or decisions: the spec is active; the issue retains follow-up for induced version-increment and concurrency proof.

# Exact implementation changes

## File: `devscripts/agent_coord.py`

- Lines/functions/headings: `CoordStore._ensure_owner_claim_columns`, `_migrate_owner_claims`, `_sweep_owner_claims`, `_claim_owner`, `_release_owner`, `begin`, `end`, `task_add`, `task_claim`, `task_status`, `issue_assign`, `issue_show`, `issue_list`, coordinator snapshot, CLI parser and dispatcher.
- Old content or behavior: plain owner text had no deadline or owner history; no `task claim` command; coordinator reads did not expire owners.
- New content or behavior: added 30-minute claim renewal/expiry, append-only versioned claim history, observed expiry events, explicit session-end release, model/effort/session timestamps, `task claim`, versioned assignments and owner-history fields in issue/task views.
- Reason: prevent abandoned issue/task ownership from blocking continuation and preserve attribution.
- Why unrelated behavior is preserved: expiry clears only ownership fields; issue/task state and proof gates remain unchanged.

## File: `docs/specs/dev-loop/agent-coordination.md`

- Lines/functions/headings: `R-COORD-TASK-OWNER-01`.
- Old content or behavior: no durable rule described expiring issue/task owners or versioned handoff.
- New content or behavior: records the desired 30-minute claim lifecycle, version labels, audit fields, good/bad events, and falsifier.
- Reason: make owner liveness and reassignment behavior explicit and reviewable.
- Why unrelated behavior is preserved: the rule explicitly leaves edit leases, build ownership, and live game process ownership under their existing authorities.

## File: `docs/architecture/naming/canonical-names.md`

- Lines/functions/headings: canonical agent issue workflow table.
- Old content or behavior: owner claim history, task claim command, and ownership lifecycle event names were not registered.
- New content or behavior: registers `owner_claim_history`, `task claim`, and six issue/task claim, expiry, and release events.
- Reason: preserve canonical IDs for the new coordinator interface.
- Why unrelated behavior is preserved: only ownership names were added.

# Validation

- `python -m py_compile devscripts/agent_coord.py` — passed.
- `python devscripts/agent-coord.py --help` and `task claim --help` — passed.
- `python devscripts/agent-coord.py --json status` — coordinator schema migration completed; 565 agent records returned.
- `agent-coord begin`, followed by `agent-coord end` — passed; session creation and cleanup succeeded.
- `issue show issue-91e3384b219b` — surfaced expired owner `juggernaut-npc-stuck-shooting`, version 1, expiry observer `agent-mimita-overseer`, expiry time `2026-12-08T10:09:03.995Z`.
- `task claim task-owner-expiry-versioning` — returned owner `codex-task-owner-expiry`, version 1, session `session-06de32fda192`, and a 30-minute expiry.
- `python devscripts/spec-lint.py --changed --json` — this rule parsed with its fields; the only error in changed specs was the existing `R-COORD-BUILD-WINDOW-01` missing-falsifier finding. Existing unrelated checkout changes account for the other lint output.
- `git diff --check` — passed.
- Not proven: induced deadline expiry followed by a version-2 claim; simultaneous claim race; human acceptance. No game build was needed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/agent_coord.py` | owner string only | expiring versioned claim lifecycle | support automatic handoff | revert this file's R-COORD-TASK-OWNER-01 changes |
| `docs/specs/dev-loop/agent-coordination.md` | no owner-expiry rule | normative R-COORD-TASK-OWNER-01 | durable behavior contract | remove that rule |
| `docs/architecture/naming/canonical-names.md` | no owner lifecycle names | canonical history/CLI/events | stable public names | remove the three rows |
| this changelog | absent | implementation and evidence record | preserve work decision/evidence | remove this file |

# Contract / ABI changes

- Contract: additive coordinator CLI command `task claim <task_id>` and optional `begin --model/--effort`; owner views include version and expiry history.
- Version bump: none; existing SQLite databases migrate additively.
- Compatibility: existing owner columns remain readable; legacy assigned owners migrate to version 1 and are swept if their agent is inactive.
- Reverse: revert the Python changes; additive database columns/history are ignored.

# State / schema changes

- Added `owner_claim_history` and owner claim metadata columns to `issues` and `tasks`; existing rows migrate to initial version 1.
