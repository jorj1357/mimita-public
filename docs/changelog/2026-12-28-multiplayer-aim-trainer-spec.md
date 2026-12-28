# Multiplayer Aim Trainer specification

Issue `issue-61d8a9f0c427`, context `ctx-672df5ed7eaf`.

## Changes

- Added the [multiplayer trainer spec](../specs/gamemodes/aim-trainer-multiplayer.md)
  with creator controls, four practice modes, reusable tools and proof rules.
- Added the [research handoff](../handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md)
  with source observations, open decisions and ordered verification.

## Decision record

The existing trainer has physical targets and shared scores per player, while
FFA Test demonstrates Luau NPC and motion setup. Neither establishes the
requested secure multiplayer menu or complete shared tool authoring.

Hardcoding another native mode was rejected because the creator wants to edit
the experience in Luau. Treating the existing GUI state table as replication
was rejected because it does not establish server permission checks.

The proposed spec reuses native simulation owners and puts rules in Luau.
The [spec decision log](../specs/gamemodes/aim-trainer-multiplayer.md#decision-log)
records the scope. A live two-client test with one unauthorized settings
request and a visible button press can falsify the authority and GUI contract.

## Validation

Source inspection and document validation only. No game code, build or live
runtime behavior changed in this session.
