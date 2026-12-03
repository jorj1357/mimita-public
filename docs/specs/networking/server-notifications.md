# Server-to-all notifications and result messages

**Status:** current behavior documented; small extensions allowed.
**Purpose:** name the one owner for server-authored messages that every client
must see, so a new mode does not invent a second announcement packet.
**Audience:** gamemode, networking, GUI, and notification contributors.
**Does not:** own player chat, moderation, voice, or map-change protocol.

## Why this file exists

An agent implementing a mode result should not have to discover
`broadcastCommunityNotification` by searching the whole tree. This spec is the
route from the feature intent ("show a message on every screen") to the existing
code.

## Current implementation

| Piece | Owner |
|---|---|
| Server broadcast function | `broadcastCommunityNotification()` in `src/network/server-gamemode.cpp` |
| Wire packet | `ServerNotificationPacket` / `PACKET_SERVER_NOTIFICATION` in `src/network/schema/packet-gamemode.h` |
| Server packet type id | `PACKET_SERVER_NOTIFICATION = 61` in `src/network/packets.h` |
| Client receive | `src/network/multiplayer-tick.cpp`, `PACKET_SERVER_NOTIFICATION` branch |
| Client display | `NotificationSystem::instance().push(title, message, durationTicks, {})` |
| Existing uses | Team Deathmatch / Free For All win messages, map-change countdowns |

Current packet fields:

```text
title[32]
message[192]
durationTicks (uint16)
```

The message is delivered through the reliable gameplay-event queue, so it is
acked and deduplicated per player. It is sent only to players whose spawn state
is `Active`.

## Search record (gate 0f)

Claim: a server-to-all notification path already exists; the mode should reuse
it rather than add a second announcement packet.

```text
command: rg -n "broadcastCommunityNotification" src config docs
roots: src, config, docs
hits: 12 (definition at src/network/server-gamemode.cpp:3215; call sites at
      9640, 9653, 9705; spec references included)
positive control: rg -n "broadcastServerChatMessage" src config docs
positive-control hits: 14 (definition at src/network/server-packet-chat.cpp:110
      and server-join/leave call sites)
```

Additional packet search:

```text
command: rg -n "PACKET_SERVER_NOTIFICATION|ServerNotificationPacket" src config docs
hits: 22 (packet id at src/network/packets.h:116; schema at
      src/network/schema/packet-gamemode.h:258; client branch at
      src/network/multiplayer-tick.cpp:2549)
```

Remaining uncertainty: the search proves the existing path and its consumers;
it does not prove that every future mode uses it. The review checklist and the
router row are the enforcement.

## Rules

1. Use this path for a message that must appear for every active client:
   mode results, "Nobody survived!", map changes, server-wide warnings.
2. Do not use it for ordinary player chat. Player chat uses
   `broadcastServerChatMessage()` and `ChatMessageEventPacket`.
3. The server owns the text. Clients only display it.
4. Do not put per-player private data in the broadcast. Use a per-player packet
   or local result if the text differs by recipient.
5. Keep the headline short enough for the 192-byte message field. If a survivor
   list is longer, send a short headline here and the full list through chat, the
   result screen, or a dedicated result payload.
6. A duplicate or retried broadcast must not show twice. The reliable event id
   and session id are the deduplication identity.
7. A mode must not add `renderSurviveResult()` / `showDeathmatchBanner()` style
   per-mode announcement renderers. The notification owner is shared.

## Extension rules

If a result needs more than a headline:

- Add a bounded `SurviveResultPacket` or a generic mode-result payload with a
  fixed maximum survivor count and names, not an unbounded JSON string.
- Or send the headline through `broadcastCommunityNotification` and the list
  through chat.
- Do not raise the packet size without checking the reliable event and socket
  budgets.

## Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `server.notification.broadcast` | once per accepted broadcast | `event_id`, `title`, `message_bytes`, `recipients`, `duration_ticks` | the message left the server |
| `server.notification.displayed` | client branch runs | `event_id`, `title`, `message_bytes` | the client accepted and displayed it |
| `server.notification.duplicate` | reliable retry is rejected | `event_id`, `player` | deduplication held |

## Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `server.notification.truncated` | message exceeds the field | `event_id`, `requested_bytes`, `capacity_bytes` | the caller must shorten or use a result payload |
| `server.notification.no_recipients` | no active player | `event_id`, `title` | the message was not shown |
| `server.notification.unreliable_drop` | a reliable ack never arrives | `event_id`, `player` | transport failure |

## Accuracy indicators

- Every active client receives exactly one copy of each accepted message.
- Duplicate delivery is zero.
- A 192-byte message is not silently split or truncated.
- Broadcast cost is bounded and does not run per frame.

## Acceptance

1. A mode result message appears on every active client through the existing
   notification path.
2. "Nobody survived!" is one broadcast, not one per player.
3. A duplicate reliable event does not show twice.
4. A long survivor list uses the defined fallback instead of silently cutting
   names.
5. The implementation adds no mode-name branch to the notification owner.

## Open decisions

- Whether to add a reusable `ModeAnnouncement` with style/color, or keep using
  the notification title/message for all modes.
- Whether the full survivor list belongs in a dedicated result packet or in
  chat plus the result HUD.

## Related specifications

- [Gamemode runtime](../gamemodes/gamemodes.md)
- [Survive the Disasters](../gamemodes/survive-the-disasters.md)
- [In-game chat](../ingame-chat/ingame-chat.md)

## Decision log

- 2026-12-03 — Documented the existing `broadcastCommunityNotification` path as
  the shared owner for server-to-all mode messages. Context
  `ctx-6914372d2adf`.
