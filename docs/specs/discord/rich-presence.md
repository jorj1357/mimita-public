# Discord Rich Presence

Status: Desktop presence adapter implemented, runtime acceptance pending.
Owner: client social integration. Companions: [Website](../website/website.md),
[Discord announcements](../website/youtube-discord-announcements.md).

## Purpose and scope

Show opted-in players' current MiMITA activity on Discord. Server-start role
announcements, account linking, Discord game claiming and joining friends have
separate owners and are outside this presence contract.

## Evidence contract

R-DISCORD-PRESENCE-01 owns the displayed activity.

| Status | Applies | Owner | Supersedes | Last reviewed |
| --- | --- | --- | --- | --- |
| draft | desktop client | client social integration | - | 2026-12-27 |

Good events

| Event | When | Fields | Proves |
| --- | --- | --- | --- |
| discord.presence.sdk_loaded | Desktop SDK initialized | result | SDK initialized locally |
| discord.presence.updated | SDK confirms an activity change | activity_kind, result | the client submitted the current state |
| discord.presence.cleared | sharing disabled or client exits | reason, result | the client requested removal |

Bad events

| Event | When | Fields | Means |
| --- | --- | --- | --- |
| discord.presence.unavailable | SDK or Discord unavailable | reason | integration could not update |
| discord.presence.stale | old activity survives a state change | activity_kind | the displayed state may be wrong |

Accuracy indicators include update count per state change, time from a state
change to SDK confirmation, and zero activity submissions when sharing is off.
The rule is falsified if a second Discord account sees stale or private details.
Numbers: event-driven updates on meaningful changes; no per-frame submissions.

## Current state and reuse map

The desktop presence adapter lives in `src/social/discord-presence.cpp`.
Website webhook announcements have a separate owner in the
linked specification. The client starts in `src/main.cpp:main` and runs
`src/engine/engine-tick.cpp:engineTick`. Reuse the existing game state owners
for map, mode and connection state after tracing their lifetimes.

## Terms

Presence is the activity displayed on a Discord profile. A public session is
one whose host permits its details to be shared. A private session has no
shareable server details.

## Desired behavior and ordering

The desktop client uses the registered MiMITA application identity and Discord's
supported SDK. Basic presence works with a running Discord desktop client
without requiring account linking. A player can disable sharing in MiMITA.
Show the main menu or the current public mode and map. Only include player
counts when the server permits sharing. Private sessions show a generic
activity. Do not send addresses, passwords, account identifiers or chat.

Initialize on the interactive client only. Update after meaningful state
changes, coalesce changes while an update is in flight, and clear on disable
or shutdown. A dedicated server and export subprocess do not publish presence.
The local game remains usable if Discord is absent.

## Failure modes and performance

Treat missing SDK runtime, missing app configuration and Discord disconnection
as nonfatal. Retry with bounded backoff on reconnection. Keep the latest state
only, bound diagnostic frequency, and avoid blocking the simulation thread.
Measure SDK update latency and main-thread time in the runtime journal.

## Acceptance

Observe menu, public match, private match, disabled sharing, Discord restart
and game exit with two accounts. Compare actual Discord display with journal
events. Confirm no private details, no repeated per-frame updates and no
presence from a dedicated server.

## History and open decisions

The existing webhook transport handles server messages and cannot set a
player's activity. The SDK runtime is loaded from beside the executable.
Server-start role pings require a separate opt-in announcement design.

## Local setup

Download the official C++ archive from the MiMITA application's Social SDK
Downloads page, then run

```powershell
python devscripts/setup-discord-sdk.py "$HOME\Downloads\DiscordSocialSdk-1.11.25943.zip"
```

The script verifies the pinned archive hash and installs the Windows x64
runtime beside `mimita.exe`. Provision the release builder the same way.
Release packaging requires the runtime and SDK notices when sharing is enabled.
Set `enabled` to false in `config/discord-presence.json` to stop sharing.
Run the Discord desktop client with activity sharing enabled, launch MiMITA,
and check the Discord profile. Inspect `discord.presence.updated`,
`discord.presence.cleared`, and `discord.presence.unavailable` in the run journal.
The SDK callback establishes submission success. A second account observing
the profile is still required for visual acceptance.

## Remaining authorized social work

Configure the confidential OAuth exchange on the MiMITA backend and register
the matching redirect URI in the Discord portal. Keep the client secret on
the backend and out of the game, logs and Git. Request the SDK's default
presence scopes only after the player selects Link Discord. Store tokens in
protected storage and support refresh, unlink and revocation.

Once connected, use the SDK's grouped relationships for the friends panel.
Join callbacks must resolve a short-lived server-issued reference through the
existing join queue and recheck admission. Register the callback before
connecting so a cold launch can receive the pending invite. Prove both flows
with two authorized accounts and the existing client/server journals.

## Decision log

- 2026-12-28, issue `issue-d93a6284563b`. Connected social presence is added
  behind explicit Discord OAuth linking (`openid sdk.social_layer_presence`,
  desktop redirect `http://127.0.0.1/callback`). The client stores only a
  short-lived bearer access token; the website keeps the encrypted refresh
  token and performs the confidential exchange. The SDK adapter registers all
  callbacks (including `SetActivityJoinCallback`) before `Connect`, registers
  a local launch command for cold join, publishes party/join secret only for
  permitted public sessions, and maps joins to `queueServerJoin`. Presence
  leases heartbeat every 15 s with a 45 s TTL; invisible clears shareable
  details and join references. Unconnected desktop presence remains available
  when Discord is not linked and absent Discord remains nonfatal.
- 2026-12-28, issue `issue-c658bdbc80f1`. The MiMITA application is registered
  as `1587117401999278202` and the official Windows C++ SDK 1.11.25943 was
  downloaded. Use the SDK's desktop presence path before connecting a client
  account. The SDK explicitly permits `UpdateRichPresence` after
  `SetApplicationId` without `Connect` on desktop. Friends and authorized
  invites require a separate OAuth connection. Keep that work open until the
  account-linking and join-reference contracts are implemented and verified.
- Load the official runtime from the executable directory when available.
  A missing runtime or Discord client must leave the game usable. Package the
  SDK notices with the runtime. Publish generic activity for multiplayer until
  the authoritative room-sharing policy is connected.

- 2026-12-27, issue `issue-c658bdbc80f1`. The user selected Rich Presence
  first. Start with local desktop presence to avoid requiring account linking
  or adding a central presence database.
