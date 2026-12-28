# Discord Rich Presence design

# Task
- Session ID: session-discord-presence-20261227
- Owner: codex-discord-presence
- Issue: issue-c658bdbc80f1
- Status: draft specification, implementation pending

# Decision record

## Presence first
- Problem and observed evidence: The user wants Discord activity before server announcements. The client search found no Discord SDK integration and the Developer Portal is signed out.
- Options considered: A centralized presence service was rejected because local Discord RPC covers basic presence. The chosen option is the supported desktop SDK.
- Why this option: It avoids collecting player identity or requiring account linking for basic presence.
- Falsifiable check: A second account sees the current public activity and no private details after a state change.
- Rollback: Remove the client integration while keeping existing webhook services unchanged.

# Evidence and limits
- Discord documentation confirms the 1,000-member threshold applies to Server Discovery. Official game claiming requires a playable Steam release.
- The Developer Portal requires sign-in. No application was created and no SDK was downloaded. No game build or runtime proof was performed.

# Changed files

## File: `docs/specs/discord/rich-presence.md`

Before, no prior text.

After, lines 1–93
````text
# Discord Rich Presence

Status: DRAFT — for review. No implementation is authorized by this draft.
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

No client Discord SDK integration was found in the searched source and config
paths. Website webhook announcements already have a separate owner in the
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
player's activity. The application ID and official SDK package are still
needed. Verify the SDK license and runtime packaging before integration.
Server-start role pings require a separate opt-in announcement design.

## Decision log

- 2026-12-27, issue `issue-c658bdbc80f1`. The user selected Rich Presence
  first. Start with local desktop presence to avoid requiring account linking
  or adding a central presence database.
````
