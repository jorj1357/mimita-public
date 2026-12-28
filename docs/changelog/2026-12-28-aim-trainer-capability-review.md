# Task

Review Luau Aim Trainer and proposed one-NPC duel.

# Changes

Inspected the Aim Trainer and ffatest templates and the Luau host bindings. Recorded findings in issue-b70e4edead79. No gameplay code changed.

# Decision record

The existing trainer uses physical targets. The ffatest template demonstrates NPC and motion authoring. A global spawn override cannot guarantee opposite player and NPC spawn locations.

Replacing the trainer was rejected because it would remove existing scenarios. Changing the global spawn policy was rejected because it affects other actors.

Propose a separate Luau scenario and verify spawn ownership before promising instant opposing respawns. This preserves the existing trainer. The related decision is recorded in [the trainer spec](../specs/gamemodes/aim-trainer-luau.md) and the proposal in issue-b70e4edead79.

The falsifiable check is a pinned live run showing one NPC and repeated deaths returning each participant to the designated side without duplicates.

# Validation

Source inspection only. No build or live duel run was performed.
