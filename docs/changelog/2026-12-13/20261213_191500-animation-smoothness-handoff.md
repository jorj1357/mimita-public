# Animation smoothness handoff

## Task

- Date: 2026-12-13 (UTC)
- Issue: issue-7c963343e9bf
- Status: Created a cold-start handoff for the full animation smoothness investigation and implementation sequence.

## Decision record

- Problem: A new agent needs one durable entry point that carries the complete goal (local, NPC, and remote jitter plus arm aim smoothness), the diagnostics-first requirement, existing evidence limits, regression work, and human acceptance without treating the issue as already fixed.
- Options considered: hand over only the original Juggernaut arm symptom (rejected because the parent scope also includes local/remote pose jitter, NPC animation, planted feet, and physical aim); tell the next agent to rediscover the task from chat (rejected because that loses provenance and wastes investigation); create a self-contained handoff linked to the authoritative issue/spec/task records and exact next action (chosen).
- Rationale: The handoff gives a cold agent a direct sequence while keeping specifications, current task states, and coordinator records authoritative.
- Falsifiable check: A fresh agent can start at `animation-owner-evidence-map`, inspect current runtime/build identity, complete the owner map without behavior edits, then proceed to diagnostics before any pose tuning; the handoff explicitly distinguishes unproven runtime behavior and the not-yet-implemented automatic regression gate.
- Residual: The handoff does not implement a fix, start the continuation agent, prove animation behavior, or guarantee that all possible actor/workload combinations are smooth.

## Changed work

- Added `docs/handoffs/2026-12-13-animation-smoothness-handoff.md` with current evidence snapshot, source map, spec-backed metrics, task sequence, runtime/build rules, first commands, and final acceptance conditions.
- No source, specification, issue, build, or runtime behavior changed.

## Validation and limits

- Reviewed the handoff against `docs/specs/dev-loop/agent-context-handoff.md`, current animation/replicated-pose contracts, runtime-scenario workflow, and the current issue/task records.
- At preparation time, evidence-watch found no running game; dev-loop showed source generation 96 vs latest successful EXE source generation 92 with a build/batch active. These are marked as a transient snapshot that the next agent must refresh.
- No build or gameplay test was run; no behavior proof is claimed.
