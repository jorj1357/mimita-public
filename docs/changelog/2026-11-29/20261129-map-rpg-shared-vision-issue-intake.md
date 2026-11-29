# Shared Map Editor, Infinite XXITY, and RPG authoring issue intake

- Timestamp: `2026-11-29T17:49:00Z`
- Agent: `map-rpg-issue-intake`
- User context: `ctx-14a6956a806c` (full report preserved verbatim and linked to the shared issue threads)
- Result: extended the existing shared creator workflow parent, linked the report to current editor, Infinite XXITY, RPG/world storage, and environment issues, and created a focused NPC actor-preset dialogue/emotion issue. No implementation or runtime validation was performed.

## Shared parent and focused issue

- `issue-565902eed8a7` remains the general creator/Map Editor parent for map editing, Infinite XXITY, RPG authoring, and project persistence. Added the user's full clarification as linked context and an issue discussion proposal to split measurable slices into existing owners.
- `issue-216e509afae2` captures authored NPC dialogue and emotion cues per actor preset, including saved/reloaded authoring and live runtime acceptance.

## Existing issue threads linked

- `issue-ba939787ffa3`: GLB/block editing parity, transform gizmos, materials and properties, arbitrary mesh editing and pivot semantics.
- `issue-d69d22e34259`: Infinite XXITY editing, map/project revisions and forks, environment controls, day/night and built-in primitives.
- `issue-78c8b724ed0e`: RPG NPC dialogue/shop flows, progression persistence, reward verification, synchronization and reconnect catch-up.
- `issue-1e01f275c858`: map-scoped skybox, lighting, fog, rain, ambient settings and day/night controls.
- `issue-5534074d9309`: Lua/scripts, reusable in-repository primitives, and the long-horizon cross-platform/storage direction.

## Evidence and limits

The user describes desired behavior and explicitly says decentralized storage and its security/recovery model need more planning. These are requests and design questions, not evidence that a current feature is broken or already implemented. No run/build/journal was supplied. The brain issue discussion calls out design questions around authority, signing, anti-fabrication checks, key loss, availability, backup, scripting sandbox, and feature ownership. Each implementation slice still needs its own acceptance and runtime evidence.
