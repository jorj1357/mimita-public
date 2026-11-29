# RPG profile snapshot and sharing decision

- Owner: `rpg-data-saving-implementation`
- Tracker issue: `issue-29115dfd03db`
- Status: design decision recorded; runtime behavior remains unproven
- Date, time, timezone: 2026-11-29T19:40Z

## Decision

- World profiles remain isolated by default. Cross-world progression sharing requires an explicit host/world enablement and a stable shared progression group; names alone never imply shared identity.
- Same-server profile visibility uses one logical complete profile snapshot per player and profile revision, carrying gold, XP, inventory, playtime, and a test/accepted label.
- Send that logical snapshot on initial join, recovery, or a committed profile change. Position continues through the existing movement snapshot owner.
- Packet layout, reliability, chunking, batching, and any delta encoding remain open for measured 100-player capacity work. Multiple transport packets must still represent one atomic logical profile revision/event.
- A host's choice to accept local test data is per-world and labels it as test data; it does not establish globally verified rewards.

## Evidence and scope

- The user selected: “share when explicit enable”.
- The existing RPG profile spec already describes world isolation, a complete logical snapshot, and deferred transport details; this clarification was appended to the shared issue discussion.
- No source or compiler input changed. No build or runtime proof is claimed. Local save/load, same-server synchronization, and 100-player capacity remain unproven.
