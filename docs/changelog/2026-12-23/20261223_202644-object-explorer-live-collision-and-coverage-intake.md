# Object Explorer live collision and coverage intake

- Session ID: work-cc7eb7b02ad5
- Owner: object-explorer-intake
- Status: documented
- Date: 2026-12-23

## Requested behavior

Expose all interactable world objects through Object Explorer and shared command operations. Investigate the invisible surface in rpg2012 and missing inherited spawn markers.

## Decision record

### Change: Record a capability issue and link the existing collision investigation

- Problem and observed evidence: client-03 journal in run 20261223_033855 reports grounded contact with triangle 176 without an object ID. Meshless spawn markers are loaded separately from Explorer mesh enumeration.
- Options considered:
  1. Attribute the floor to the base GLB. Rejected because the working map deletes its floor and the contact has no source ID.
  2. Record broad Explorer coverage and link the existing collision issue. Chosen.
- Why this option: It preserves the unknown contact cause while making the requested coverage discoverable.
- Falsifiable check: issue-dc2a22c7ef0a contains the user report and linked evidence; future runtime proof must resolve contact to an object ID and show inherited spawns in Explorer.
- Rollback: Amend the issue discussion if later evidence disproves the hypothesis.

## Specification alignment

- docs/specs/architecture/nodes-and-connections.md defines stable identity, typed connections and provenance.
- docs/architecture/ecs-entity-etc/ecs.md describes gradual ECS migration and separate systems.
- docs/architecture/terminal-commands/terminal-commands.md requires shared action functions.

## Evidence and scope

- Read client-03 events.jsonl and the current rpg2012 working map.
- Related issues issue-e922aa742fc6 and issue-2c04d341647e.
- Created issue-dc2a22c7ef0a. No engine, configuration or runtime changes were made.
- The exact invisible surface remains unconfirmed. No build or visual acceptance was performed.
- Existing unrelated checkout changes were preserved.
