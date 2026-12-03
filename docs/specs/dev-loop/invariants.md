# Runtime invariants: the must-always-work list

Status: proposed 2026-12-03. Owner: verification/invariants. Every agent is a
consumer.

## Problem

Specs, proof tasks, and issues are scattered. A build can pass, a client can
connect, and a run can be reported "online" while the player cannot shoot.
No single machine-checked list tells five parallel agents "this must always
work" and loudly identifies the owner and the files that changed when it
breaks.

## Decision

Add one machine-readable invariant registry, one dev-only checker, and one loud
failure path. The registry is the shared contract; the checker proves it on
every run; failures are visible to every agent and attributed to likely owners.

## Registry

`config/invariants/network-lifecycle.json` is the first registry. Each entry:

- `id`: stable name.
- `severity`: `critical` or `high`.
- `owner`: one subsystem owner.
- `paths`: likely owner files, used for attribution.
- `window_s`: evaluation window.
- `grace_s`: time after join/spawn before the invariant is enforced.
- `require`: event names that must appear in the window.
- `forbid`: event names/predicates that must not appear.
- `max_age_s`: a required event must be no older than this.
- `report`: `pass` once per window; `fail` once per episode.

Version the file. Unknown IDs fail closed for `critical` entries.

The list for this phase:

| ID | Severity | Owner | Meaning |
|---|---|---|---|
| `launch.room_code_visible` | critical | dev-loop | room code file + HUD agree, non-empty |
| `launch.mode_started` | critical | dev-loop | client observes mode active |
| `spawn.activates` | critical | session/transport | server Active + client spawn activated |
| `attack.first_accepted` | critical | combat | first shot after spawn is accepted |
| `respawn.activates_and_equips` | critical | session/transport + combat | three lives reach Active, weapon retained, shot accepted each life |
| `reliable.spawn_acked` | critical | session/transport | no spawn ACK timeout episode |
| `reliable.session_adopted` | high | session/transport | session change announced and adopted |
| `damage.presentation` | high | combat | revolver and shotgun both show a confirmed impact |
| `server.tick_alive` | high | perf | server tick rate above the configured floor |

## Checker

A dev-only sidecar, `devscripts/invariant-watch.py`, tails the run's
`server-01/events.jsonl`, `client-01/events.jsonl`, and the run manifest. It
evaluates each item once per second after its grace window. It never changes
gameplay and never runs in production.

It writes:

- `invariant.pass{id, window, evidence}` once per window (bounded).
- `invariant.fail{id, severity, expected, actual, run_id, generation,
  build_id, actor, tick, journal}` once per episode.
- `invariant.recovered{id, after_s}` when a failed invariant passes again.

The checker does not log per tick. It reuses the categorized, rate-limited
logging rules.

## Loud failure

On the first `fail` of an episode:

1. Append one line to `logs/<date>/<run>/dev-loop/alerts.jsonl`.
2. Print a red banner in the dev-loop/dashboard:
   `CRITICAL <id>: <expected>; actual <evidence>; owner <owner>; run <id>`.
3. Raise a shared coordination alert, deduplicated by `(id, generation)`:
   - open/update one issue with the invariant text and evidence,
   - wake the owner first,
   - if no owner responds within one build cycle, broadcast to all active
     agents.
4. Attach attribution to the alert:
   - `git log -n 5 -- <paths>` and the last commit per path,
   - current dirty files overlapping `paths`,
   - active edit leases on `paths`,
   - the build's `changed_paths` and build-note authors,
   - the agents reporting those paths in `agent-coord board`,
   - the run's generation/build and the last generation where the invariant
     passed.

An invariant stays red for the run until it passes its window. A red
`critical` invariant blocks proof completion and marks the run "not ready".

## Agent workflow

- A build note names the invariant IDs it can affect.
- A lane's proof must attach the invariant report for the pinned run.
- The dev-loop does not report a run ready while a critical invariant is red.
- A failure that overlaps more than one owner opens one "contract incident"
  owned by the invariant owner; the owner coordinates, not all agents.
- Do not close the incident until the invariant is green on a pinned run and
  the specification that owns it is updated if the contract changed.

## Noise rules

- Evaluate in windows, never per tick.
- One pass per window, one fail per episode.
- No invariant may add a per-actor 1 Hz record; reuse existing events.
- Missing optional evidence is `unknown`, not `fail`, except for `critical`
  invariants where the required event is the contract.

## Acceptance

- The registry is readable by both humans and the checker.
- The checker produces a green/red report for the current live run.
- A deliberately injected failure (for example, a spawn with no ACK) produces
  one loud `invariant.fail` with the correct owner, paths, blame, and a red
  dashboard banner.
- A recovered failure produces `invariant.recovered` and clears the banner.
