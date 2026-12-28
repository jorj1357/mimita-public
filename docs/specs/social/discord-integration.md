# Discord integration

## Purpose and scope

MiMITA shows optional Discord activity, supports joining a permitted game from
Discord, and displays authorized Discord friends alongside MiMITA friends.
The integration uses the official Discord Social SDK. It does not own gameplay
transport, room admission, Discord server announcements, or release publishing.

## Owners and behavior

- A client integration owns the SDK lifecycle and processes callbacks without
  blocking the game loop. It reports activity changes from the game state.
- Show Playing MiMITA with mode/map and party size when appropriate. Hide
  private session details unless the player permits sharing. Clear activity on
  exit or when disabled. Discord being absent must not prevent play.
- Discord invites carry an opaque, scoped, expiring join reference. Resolve it
  through the existing coordinator and shared pending-connect queue. Recheck
  capacity, compatibility, privacy and password requirements at join time.
  Support cold launch and an already running client. Never put credentials or
  reusable private-room secrets in public presence.
- With explicit Discord authorization, show Discord friends and their permitted
  status in the in-game friends panel. Reuse existing website friendships for
  MiMITA friends. Keep Discord and MiMITA identities distinct until verified
  linking succeeds. Respect blocks, privacy, logout and unlinking.
- Keep tokens in protected storage and perform confidential exchanges on the
  backend. Store verified account links and friendship relations durably;
  presence is short-lived and expires. Do not copy the Discord friend graph
  into a permanent MiMITA database.

## Evidence contract

Use bounded events in the canonical journal, with run/build identity and a
correlation ID for join attempts. Proposed events and proof conditions follow.

- `social.discord.connection` records ready, unavailable, authorized or failed
  with a bounded reason. No tokens or secrets appear in logs.
- `social.discord.activity.applied` records the game state and SDK result.
  A disabled or exited session clears its activity.
- `social.discord.join.requested` and `social.discord.join.result` identify
  the resolved room and outcome. Successful proof also requires the existing
  server registration and client playable events for the same room.
- `social.discord.friends.updated` records counts and authorization state.
  Revocation clears the view. Do not log the friend list or access tokens.

Reject stale, tampered, private and incompatible join references. Verify
Discord absent, authorization denied/revoked, offline and SDK failure paths.
An SDK callback alone cannot prove that a player entered a game. Test with two
authorized Discord accounts for invites and friends and record client/server
journals plus observed Discord UI. Measure callback work and prevent per-frame
network requests or activity updates.

## Decision log

2026-12-28, `issue-c658bdbc80f1`. Application ID
`1587117401999278202` and official SDK 1.11.25943 are available. The first
implementation uses the desktop SDK's unconnected presence API. Linked friends
and invites remain a separate authorized phase. Discord requires OAuth scopes
for the connected presence and relationships flow. Do not treat the local
presence result as proof of a linked identity or working invite.

2026-12-27, `ctx-ff9f5242c8b0`, `issue-c658bdbc80f1`. The user requests status,
Join Game and Discord friends together. Reuse the existing join queue and
friendship owners to keep admission and identity authoritative. The official
SDK and application registration are required for live Discord proof.
