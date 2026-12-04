# Never-wait-for-build gate: name the OpenCode mechanism

Date: 2026-12-03. Agent: `dashboard-win-arrows`. Context:
`ctx-79b399151dff`. Issue: `issue-15e04a1c9d6e`.

## What was asked

User, verbatim:

> if u are waiting for a build, never wait, how to put that in agent
> instructiosn like for opencode in sepcific, let a sub agent run and then when
> teh event fires it will alert u , instaed of u waiting for it
>
> put that in agents md and as an issue for agents to figure out how to make ti
> better bc its a hack fix for right now

## What changed

- **`AGENTS.md` gate 5b** already said never to block the main agent on a
  whole-game DLL build. It now names the concrete OpenCode mechanism so the
  instruction is actionable per runtime: launch a background subagent with the
  `task` tool (e.g. `subagent_type: general`), rely on its completion
  notification as the wake event, and do not `Start-Sleep` or poll
  `dev-loop.py --status` in the main agent.
- **`issue-15e04a1c9d6e`** already existed for the first-class replacement
  (build-completion event: schema, exactly-once wake for
  success/failure/timeout/cancel, durable delivery, no polling). Appended a
  verification/next-step suggestion instead of filing a duplicate issue.

## Evidence boundaries

- Documentation + issue discussion only. No source, build, or runtime change.
- This subagent delegation is explicitly a temporary harness workaround, not the
  desired end state. The issue remains open and unowned for a future agent to
  implement the event path and then update gate 5b.
