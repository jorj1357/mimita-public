# Survive the Disasters spec pass

Date: 2026-12-03
UTC timestamp: 2026-12-03T18:17:00Z
Agent: survive-disasters-specs
Task: Specify the Survive the Disasters infinite loop, points, arena reset,
shop pads, moon impact, surface traversal, NPC chat/emotion boundary, and
existing-code discoverability.

## Result

SPEC_ONLY — no source, config, build, or runtime behavior changed.

## Scope

The old mode spec described a milestone-1 random-weapon last-alive prototype.
This pass replaces it with the requested endless social survival loop and writes
the companion contracts needed before implementation.

## Decisions recorded

- Endless loop: 10-second intermission, disaster, result, repeat.
- 10 actors; humans and NPCs are both actors; bots fill unused slots.
- Round ends at the timer or when zero actors are alive. One surviving actor
  keeps the round running.
- Survival points are non-spendable, server-tracked, local-mirrored, and never
  decrease. They unlock tools by lifetime threshold; unlocking never subtracts.
- RPG gold remains a separate spendable currency.
- No immediate disaster repeat; per-server disaster number survives restarts.
- Dedicated arena: 100 m square, 20 m house, 20 m shop; touch pads unlock tools;
  per-round reset restores the whole map.
- Per-face movement surfaces: `flat`, `ramp`, `climbable`, `wall`; flat slopes do
  not slow or launch; step-up preserves horizontal momentum.
- Ladders get their own spec; swimming is spec-only for now.
- The moon is a generic high-energy impact body, not a special wipe rule. Real
  size/mass/speed are allowed as a celestial representation, not as a 1,737 km
  rigid-body collision mesh.
- NPC chat/emotion is a separate opt-in NPC/chat workstream.
- JSON disasters now; Luau later.
- `match_skipresults`-style console command is optional; the default actor rule
  is unchanged.

## Files

New:

- `docs/specs/gamemodes/survive-arena.md`
- `docs/specs/gamemodes/disaster-celestial-impact.md`
- `docs/specs/data-saving/mode-points-ledger.md`
- `docs/specs/movement/surface-traversal.md`
- `docs/specs/movement/ladders.md`
- `docs/specs/movement/swimming.md`
- `docs/specs/npc-behavior/actor-chat-and-emotion.md`
- `docs/specs/networking/server-notifications.md`

Updated:

- `docs/specs/gamemodes/survive-the-disasters.md` (rewritten)
- `docs/specs/gamemodes/mode-packs.md` (disaster catalog v2)
- `docs/specs/data-saving/data-saving.md` (§56 now points to the ledger)
- `docs/specs/entity-editor/entity-editor.md` (surface, reset, shop, region
  authoring)
- `docs/specs/actor-presets/actor-presets.md` (dialogue/phrase-set reference)
- `docs/specs/world-projects/world-overrides.md` (dialogue runtime contract link)
- `docs/specs/README.md` (required existing-owner/reuse map)
- `docs/ROUTER.md` (routes for the new specs and server notifications)

Issue discussions:

- `issue-b80abf025211` — full mode decision record
- `issue-4df5f174932e` — disaster catalog v2
- `issue-216e509afae2` — NPC chat/emotion contract

## Existing-code discoverability

The requested server broadcast was already implemented:

- `broadcastCommunityNotification()` in `src/network/server-gamemode.cpp`
- `ServerNotificationPacket` / `PACKET_SERVER_NOTIFICATION` in
  `src/network/schema/packet-gamemode.h` and `src/network/packets.h`
- client branch in `src/network/multiplayer-tick.cpp`
- display through `NotificationSystem::push`

A second chat path exists through `broadcastServerChatMessage()` in
`src/network/server-packet-chat.cpp`.

To make this discoverable next time:

- added `docs/specs/networking/server-notifications.md` with the exact owners;
- added a router row for server-to-all announcements/result messages;
- added an **Existing owners / reuse map** requirement to
  `docs/specs/README.md`;
- added an **Existing owners** table to the Survive spec;
- required the reuse map to be read before code search in `docs/ROUTER.md`.

## Search record (gate 0f)

```text
claim: a server-to-all notification path exists and should be reused
command: rg -n "broadcastCommunityNotification" src config docs
roots: src, config, docs
hits: 12 (definition at src/network/server-gamemode.cpp:3215; call sites at
      9640, 9653, 9705)
positive control: rg -n "broadcastServerChatMessage" src config docs
positive-control hits: 14 (definition at src/network/server-packet-chat.cpp:110)
```

```text
command: rg -n "PACKET_SERVER_NOTIFICATION|ServerNotificationPacket" src config docs
hits: 22 (packet id at src/network/packets.h:116; schema at
      src/network/schema/packet-gamemode.h:258; client branch at
      src/network/multiplayer-tick.cpp:2549)
```

Remaining uncertainty: the search proves the existing path and its consumers,
not that every future mode will use it. The router row and review checklist are
the enforcement.

## Validation

- `python devscripts/check-control-coverage.py` —
  `Reference coverage: 28 items, 27 consumed, 1 known gap, 0 missing, 0 no proof`.
- `python devscripts/check-reference-coverage.py` — same result.
- `git diff --check` on the touched spec files — no whitespace errors (only
  Git LF/CRLF warnings).
- No build or runtime run; no gameplay behavior was changed.

## Open items

- Choose implementation ownership for M1 (core loop), M2 (arena + hazards),
  M3 (points/shop), M4 (catalog/composition), NPC chat/emotion, movement
  surfaces/ladders/swimming, and celestial impact.
- Add a reference-coverage domain for the new spec names when they become config
  bindings.
- Weldable destructible house remains a future spec; it does not block the loop,
  shop, or points.

## Related specs

- `docs/specs/gamemodes/survive-the-disasters.md`
- `docs/specs/gamemodes/survive-arena.md`
- `docs/specs/gamemodes/mode-packs.md`
- `docs/specs/gamemodes/disaster-celestial-impact.md`
- `docs/specs/data-saving/mode-points-ledger.md`
- `docs/specs/npc-behavior/actor-chat-and-emotion.md`
- `docs/specs/networking/server-notifications.md`
