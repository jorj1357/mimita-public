# Aim Trainer team prompt

Issue `issue-61d8a9f0c427`.

## Changes

Added a [coordinator prompt and three worker templates](../handoffs/2026-12-28-aim-trainer-three-agent-prompt.md)
with ownership, integration and proof requirements.

## Decision record

The plan spans shared Luau bindings, networking, simulation and creation files.
Three independent agents editing all of them would conflict. A single worker
was also rejected for the requested parallel workflow.

The prompt assigns one owner per file and one integration coordinator.
The [trainer decision log](../specs/gamemodes/aim-trainer-multiplayer.md#decision-log)
remains the behavior authority. Check that the three workers have disjoint
paths and that the integrated run covers P01–P33 before closure.

## Validation

Documentation checks only. No workers, builds or game runs were started.
