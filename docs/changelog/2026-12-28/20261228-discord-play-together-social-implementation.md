# Discord play-together social presence, friends, joining and counts

- Agent: `impl-d93a628456`
- Issue: `issue-d93a6284563b`
- Branch/checkout: shared checkout `C:\mimita-v9`; preserved unrelated working-tree edits and processes.

## Changes

- Added the authorized website social layer under `/api/social` (`website/server/social.js`, migration `011_discord_social.sql`): verified Discord OAuth link/unlink with encrypted token storage and backend refresh (`invalid_grant` clears the link), server-issued guest sessions, 15 s presence heartbeat with 45 s server-clock TTL, deduplicated global/friend counts, friend gameplay projection with private-detail redaction and blocks, and opaque hashed join references with expiry/revocation/admission checks. Added `/api/coordinator/ice/verify-host` to bind join references to the registered host session. Registered migration version 11 in `website/server/db.js`.
- Added client social integration (`src/social/social-client.*`): account/guest token selection, nonblocking heartbeat and count/friend refresh, host join-reference issue/rotation/revoke, Discord link/token bridge, join reference/request resolution into the existing `queueServerJoin` pending-connect path, bounded `social.*` events, and test-only mutation hooks. Wired interactive-client tick/shutdown in `whole-game-entry.cpp`; exposed `hostedRoomSession().iceHostSessionId` in `server-ice.cpp`.
- Extended the Discord SDK adapter (`src/social/discord-presence.cpp/.h`): optional connected symbols, OAuth PKCE authorize/project token connect with callbacks registered before Connect, launch-command registration, relationship snapshots/callbacks, activity party/details/privacy/join secret/supported platforms, activity join secret handoff, invite join-request auto-reply/accept, and Discord-only friend `SendActivityJoinRequest`. Unconnected desktop presence remains nonfatal when Discord is absent; all secrets stay in client memory/backend env only.
- Added the Friends menu (`src/gui/menus/friends-menu.*`, `config/gui/friends-menu.json`) and main-menu FRIENDS button/live counts (`src/gui/menus/main-menu.*`, `config/gui/main-menu.json`, `src/gui/gui-main.*`, `config/social.json`): live player/Discord/MiMITA/playing counts, link/unlink, share/join/invisible toggles, merged friend sections with JOIN/JOIN+Discord badge, Discord-only ASK TO JOIN, offline/degraded states.
- Added a `social` terminal diagnostic command (`joinref`, `joinfriend`, `link`, `unlink`, `refresh`) and an isolated real-client proof harness `devscripts/social-play-together-test.py` using a local mock social service, local coordinator and pinned dev-loop test runs.
- Updated specs: `docs/specs/social/discord-integration.md`, `docs/specs/discord/rich-presence.md`, `docs/specs/website/website.md`, `docs/specs/gui/guiv2.md`.

## Evidence

### Source inspection / tests
- Focused website tests: `cd website; node --test server/social.test.js server/friends.test.js` -> 4 passed (presence leases/dedupe/expiry/invisible/private redaction; join reference expiry/revoke/block/full/incompatible/password/friend request; OAuth link/token refresh/invalid_grant/unlink).
- Full website `npm test` still has unrelated pre-existing VIP/returnTo failures in the shared tree; social/friends tests pass.
- Backend mutation checks: 8 mutated runs (`accept_expired_ref`, `skip_full_check`, `skip_version_check`, `double_count_reconnect`, `stale_lease_counts`, `leak_private_details`, `show_blocked_friend`, `no_revoke_on_unlink`) all failed the expected assertions; results in `docs/evidence/social-play-together/mutation_*.json` and `mutation_summary.json`.
- Coordinator contracts: existing announce/readiness contract passes (`coordinator_baseline.json`); new host-verification contract `coordinator_verify_host.json` ok=true (wrong host rejected, not-ready rejected, ready returns room metadata).

### Build evidence (separate from runtime proof)
- `build-request-2d22452e6187` failed externally with zero diagnostics while compiling `map-editor-commands.cpp` (daemon terminated; postmortem `.dev/build-timings/game-dll-20261228T165525459534Z-5bbe2e.json`).
- `build-request-6241ccc7cf0f` published generation 1695 (`game-dll-20261228T171106708323Z-ad9092`) with 14 TUs compiled, no errors; `social-client.cpp`, `friends-menu.cpp`, `discord-presence.cpp` compiled/linked.
- `build-request-637b65dc64c5` published generation 1697 (`game-dll-20261228T172017404694Z-70f318`), code hash `fcd845777c9838cfe88567079e5bb047ba0dc3be0719da72c8a87329831999c7`, `build/game/generation-1697/game-g1697.dll`. Postmortem: one TU (social-client) 12.3 s, no dominant phase, mean CPU 55%, min free RAM 2997 MB. Separate post-build normal-launch dashboard verifier failed with dashboard RPC JSON parse; publication succeeded.

### Runtime proof (pinned generation 1697, isolated real dev-loop runs)
- `docs/evidence/social-play-together/runtime_guest_gen1697.json` (`ok=true`, run `20261228_172147`): guest session heartbeat state `playing`, recurrent heartbeat (2 requests), counts event `online_players=1`, `as_of_utc`, TTL 45000; journal excerpt `journals/runtime_guest_gen1697.jsonl`.
- `docs/evidence/social-play-together/runtime_discord_join_gen1697.json` (`ok=true`): target server run `20261228_172358` room `ULH79Q2`, watcher `20261228_172405`; correlated `social.discord.join.requested/result` -> `network.client.join.queued(source=discord_join, join_request_id=sj_3b0e546f544d659e56fc169c)` -> `network.client.connect.requested` -> target `network.server.player.registered(room=ULH79Q2, player_id=2)` -> watcher `network.client.join.playable` (1765 ms selection-to-playable; first post-spawn snapshot applied). Journal excerpt `journals/runtime_discord_join_gen1697.jsonl`.
- `docs/evidence/social-play-together/runtime_friend_join_gen1697.json` (`ok=true`): target server `20261228_172423` room `GQZRZ9L`, watcher `20261228_172429`; correlated friend join `sj_63dafb82e7cf872c433b884a`, source `friend_join`, server registered player_id 2, playable 1694 ms. Journal excerpt `journals/runtime_friend_join_gen1697.jsonl`.
- Client mutation proof on gen 1697: `mutation_client_drop_accepted_join.json` expected timeout with `social.discord.join.stranded`; `mutation_client_wrong_room.json` expected failure with queued `WRONGROOM` then `network.client.join.failed reason=room_expired`. Both fail as intended.
- Runtime proof uses a local mock social service and local coordinator (no production webhook/website/secret touched). Generation 1695 earlier runs also passed and are retained; gen 1697 is final.

### Human acceptance still open
- No live Discord client/second-account observation was performed: Discord profile display, real OAuth authorize with confidential client secret, link/unlink/revocation against live website, real Discord Join Game (running + cold launch) and Discord-only ask-to-join with two real Discord accounts remain unproven.
- Website migration 011 and website/coordinator deployment were not applied to production; VPS env values were not touched.

## Decision record

- Problem and observed evidence: Existing `src/social/discord-presence.cpp` only submitted generic unconnected desktop presence; website friendships proved website `last_seen_at` activity only; K/click join already existed through `queueServerJoin`/coordinator/ICE but had no social entry point; room `players` counts were host-reported per-room, not distinct global players.
- Options considered:
  - Add a second social join transport: rejected because it duplicates admission and breaks the existing proven notice/K/click join owner.
  - Store presence/counts only in the coordinator: rejected because the coordinator has no account/friendship/privacy authority and rooms are ephemeral.
  - Reuse `users.last_seen_at` or room `players` for counts: rejected because they cannot prove distinct fresh identities or friend gameplay presence.
  - Exchange OAuth codes in the game client with a client secret / Public Client: rejected because it would ship a secret; the website performs confidential exchange and stores refresh tokens encrypted.
  - Merge Discord and MiMITA identities by display name: rejected; merge only on verified `discord_account_links` Discord user id.
  - Put raw room code/password in Discord presence: rejected; use hashed opaque 120 s join references rechecked by backend and existing coordinator/server admission.
  - Store the Discord friend graph in the database: rejected; relationships stay live in the SDK client and backend stores only verified links.
- Chosen option: client SDK adapter + website `/api/social` identity/presence/join-reference owner + existing coordinator/server admission + shared `queueServerJoin`. Presence leases heartbeat 15 s / expire 45 s; counts dedupe distinct fresh identities (`user:<id>` / guest session), exclude invisible/blocked/pending, and `friends_playing_mimita` merges only verified links. Join references are random opaque tokens stored hashed, TTL 120 s, revoked on privacy/leave, and resolve into `queueServerJoin(source=discord_join|friend_join)`.
- Why: this preserves one transport/admission authority, keeps secrets off the client, gives defined privacy/expiry/deduplication semantics, and makes join latency comparable to the existing K flow (measured 1694-1765 ms selection-to-playable in local isolated runs).
- Falsifiable check: two-account live runs must show actual Discord profile/Join Game and tied client/server events; pinned gen 1697 isolated runs and backend mutations already fail when the queue, room, expiry, dedupe, privacy or block invariants are broken. Specification decisions are recorded in `docs/specs/social/discord-integration.md` and `docs/specs/discord/rich-presence.md`.

## Remaining work / external blockers

- Configure `DISCORD_CLIENT_SECRET` and `SOCIAL_TOKEN_KEY` in the VPS website environment and register redirect URI `http://127.0.0.1/callback` for Discord application `1587117401999278202`; set matching optional `MIMITA_COORDINATOR_INTERNAL_TOKEN` on coordinator/website. Never paste secrets into chat or commit them.
- Obtain human approval to apply migration `011_discord_social.sql` and deploy website/coordinator changes (schema/secret changes are outside standing routine deployment authority).
- Run live two-account Discord proof (profile details/private/invisible, Join Game running+cold launch/Windows launch command association, link/unlink/revoke, friends panel and Discord-only ask-to-join, failure/reconnect cases) and human visual acceptance. No production secret/deploy was performed in this session.
- Full website suite has unrelated pre-existing VIP/returnTo failures; owned focused tests pass.

## Changed source and configuration

Owned files changed:
- New: `website/server/migrations/011_discord_social.sql`, `website/server/social.js`, `website/server/social.test.js`, `src/social/social-client.cpp`, `src/social/social-client.h`, `src/gui/menus/friends-menu.cpp`, `src/gui/menus/friends-menu.h`, `config/gui/friends-menu.json`, `config/social.json`, `devscripts/social-play-together-test.py`, `docs/evidence/social-play-together/*`.
- Modified: `website/server/db.js`, `website/server/server.js`, `coordinator-server/server.js`, `src/social/discord-presence.cpp`, `src/social/discord-presence.h`, `src/gui/menus/main-menu.cpp`, `src/gui/menus/main-menu.h`, `src/gui/gui-main.cpp`, `src/gui/gui-main.h`, `src/engine/whole-game-entry.cpp`, `src/network/server-ice.cpp`, `src/terminal/debug-commands.cpp`, `config/gui/main-menu.json`, `docs/specs/social/discord-integration.md`, `docs/specs/discord/rich-presence.md`, `docs/specs/website/website.md`, `docs/specs/gui/guiv2.md`.
- Existing unrelated shared-tree edits were preserved and not claimed.
