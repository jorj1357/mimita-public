# Discord desktop presence integration

## Changes

- Added the Windows desktop Social SDK presence adapter and interactive client lifecycle hooks. The adapter currently publishes generic menu, single-player and multiplayer states.
- Added pinned SDK provisioning and release inventory checks for the runtime and license notices. Dev Loop launches pass the local SDK path to immutable EXE artifacts.
- Recorded the social integration design and outstanding authorization work in the Discord specs.

## Evidence

Game generation 1692 published successfully through the root Dev Loop. Build attempt `game-dll-20261228T154434607561Z-91d92a`, code hash `84c87be8c54baa3f58285834ea3ac3696d7df91261571a14ba84876d85893349`.

[Persisted SDK callback evidence](../../evidence/discord/20261228-presence.json) records `discord.presence.sdk_loaded` and `discord.presence.updated` with success in run `20261228_154839`. This establishes SDK submission only. The run encountered server tick stalls and was stopped. Discord profile appearance, exit clearing and reconnect were not visually verified.

The separate post-build normal-launch verifier failed with a truncated dashboard RPC JSON response. Report `.dev/post-build-verification/game-dll-20261228T154434607561Z-91d92a.json`. The build publication succeeded. The verifier failure is still open.

SDK provisioning and Python syntax checks passed. A local packaging fixture checked that an enabled presence package rejects a missing runtime and includes the runtime and notices when provisioned. No public release was published.

## Decision record

Problem and evidence: MiMITA needs a player activity status on Discord. The official SDK supports desktop presence without an OAuth connection, while friends and authorized invites need a connected identity.

Alternatives considered

- Use the existing Discord webhook, rejected because it sends server messages and cannot set a player's activity.
- Require account linking for basic presence, rejected because it introduces authorization and backend dependencies for a desktop feature supported without them.
- Publish room details immediately, rejected because the authoritative sharing policy is not connected yet.

Chosen option: Use the official desktop SDK for generic activity first, and preserve the existing admission and friendship owners for the authorized social phase.

Why: This gives a nonblocking, optional status path without exposing room details or credentials. The decision is recorded in [Rich Presence](../../specs/discord/rich-presence.md) and [Discord integration](../../specs/social/discord-integration.md).

Falsifiable check: A pinned client run must log a successful SDK update after a state change. A second Discord account must observe the intended profile and clearing before visual acceptance is claimed.

## Remaining work

OAuth account linking and protected token storage, the Discord friends panel, scoped join references and Discord Join Game are not implemented. Configure the confidential exchange on the backend and register its matching redirect URI in the Discord portal. Never put the client secret in the game or repository. Verify with two authorized accounts and correlate the actual join with existing server registration and playable events.

## Changed source and configuration

New files have no prior text. The following excerpts identify the edits. Existing unrelated changes in shared files were preserved.

- `src/social/discord-presence.cpp:1` — after `// R-DISCORD-PRESENCE-01 (docs/specs/discord/rich-presence.md).`.

- `src/social/discord-presence.cpp:144` — after `void tickDiscordPresence(bool playing, bool multiplayer) {`.

- `src/social/discord-presence.cpp:188` — after `void shutdownDiscordPresence() {`.

- `src/social/discord-presence.h:6` — after `void tickDiscordPresence(bool playing, bool multiplayer);`.

- `src/social/discord-presence.h:7` — after `void shutdownDiscordPresence();`.

- `src/social/discord-sdk-c.h:3` — after `#ifndef DISCORD_HEADER_CDISCORD_H_`.

- `config/discord-presence.json:2` — after `"enabled": true`.

- `devscripts/setup-discord-sdk.py:8` — after `SHA256 = "88f2ff9761f6534cfd2ed197c569d568331398386b0658220dde6e35364804c6"`.

- `devscripts/setup-discord-sdk.py:11` — after `def main():`.

- `external/discord-social-sdk/License-Notices.txt:1` — after `Open Source Software Disclosure`.

- `src/engine/whole-game-entry.cpp:8` — after `#include "social/discord-presence.h"`.

- `src/engine/whole-game-entry.cpp:463` — after `tickDiscordPresence(gameState && *gameState == GAME_PLAYING,`.

- `src/engine/whole-game-entry.cpp:481` — after `shutdownDiscordPresence();`.

- `devscripts/dev-loop.py:6772` — after `**({"MIMITA_DISCORD_SDK_PATH": str(ROOT / "discord_partner_sdk.dll")}`.

- `devscripts/dev_loop/parallel_test_runs.py:951` — after `**({"MIMITA_DISCORD_SDK_PATH": str(ROOT / "discord_partner_sdk.dll")}`.

- `devscripts/release_inventory.py:197` — after `presence_config = source_root / "config/discord-presence.json"`.

- `devscripts/release_inventory.py:205` — after `add("discord-sdk-notices.txt", source_root / "external/discord-social-sdk/License-Notices.txt")`.

- `devscripts/release_builder.py:221` — after `for runtime_dep in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll", "discord_partner_sdk.dll"):`.

- `devscripts/unstable_publish_local.py:154` — after `sdk_runtime = repo / "discord_partner_sdk.dll"`.

- `docs/specs/discord/rich-presence.md:25` — after `| discord.presence.sdk_loaded | Desktop SDK initialized | result | SDK initialized locally |`.

- `docs/specs/social/discord-integration.md:55` — after `2026-12-28, `issue-c658bdbc80f1`. Application ID`.

- `docs/evidence/discord/20261228-presence.json:2` — after `"scope": "Desktop SDK initialization and activity callback only",`.

The SDK header and notices are official archive copies. For new files, there was no prior text. For existing files the presence hooks, environment fields and packaging checks were added to the prior implementation.
