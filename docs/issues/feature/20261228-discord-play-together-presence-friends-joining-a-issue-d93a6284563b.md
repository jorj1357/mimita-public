# issue-d93a6284563b: Discord play together: presence, friends, joining and live online counts

## Human report (verbatim, immutable)

> yes can u make a  issue then a promtp for another strong agent to expand the issue and the issue end goal its good enough solved when i playing mimita = its shown in discord, i can click join someone in mimita from discord and then i join them, i can click join someone from inside mimita and i jointhem
> and stuff liek that
> or seeing how many people are online right now or how much friends are online


## Agent suggestion

### 2026-12-28T16:19:51.311Z — discord-play-together-planning

Planning seed for the next agent. This is a scoped play-together follow-up to issue-c658bdbc80f1 and reuses issue-5d4d90ca6366. Preserve the existing implementation and proof history.

Player journeys
1. Play MiMITA and see the activity on Discord. Confirm real profile display and clearing.
2. From a friend's Discord profile or invite, choose Join Game with MiMITA running or closed. Reach the same permitted playable room through the existing join queue.
3. In MiMITA, open Friends, distinguish Discord and MiMITA friendships, see permitted online/playing status, and join a friend's session.
4. Show online player and online friend counts with explicit definitions. Research whether global online means open client or actively playing, and distinguish Discord-online from playing MiMITA. Count distinct fresh authenticated identities, expire stale sessions, and respect visibility. Decide anonymous and multiple-device treatment explicitly.

Known evidence
- docs/evidence/discord/20261228-presence.json shows SDK callback success on generation 1692, run 20261228_154839. Visual Discord display remains unverified.
- docs/evidence/server-notice-join/k_join_final.json and browser_join_final.json show existing join paths.
- docs/specs/social/discord-integration.md describes authorized friends and invites. OAuth, friends and Discord Join Game remain unimplemented.
- website/server/friends.js uses website activity. It does not prove live gameplay presence.

Plan only. Inspect current owners and official SDK docs, compare alternatives, specify secure linking, join reference lifecycle, count semantics and privacy, event contracts, failure paths, ordered tasks and runnable proof. Record blockers and human decisions. Require two-account Discord UI plus paired game/server journals, expiry and reconnect tests, and mutation checks. No code or builds during planning. Leave implementation and human acceptance open.

## User context

### 2026-12-28T16:22:40.171Z — opencode

<!-- user-context:ctx-be4a56ff2f9f -->
Context: `ctx-be4a56ff2f9f`
Source reference: `ses_d4289fb45ffew1lA0XRH2szakI:msg_2bd760495001g7fHhqRJt2XkaC`

```text
Research and expand issue-d93a6284563b into a complete,
implementation-ready issue that a fresh coding agent can solve.

END GOAL

MiMITA should have a polished social experience comparable to
a professional multiplayer game platform.

From the player's perspective

1. I play MiMITA and my Discord friends see Playing MiMITA.
2. Discord can show my mode, map and party size when permitted.
3. My friend clicks Join Game on Discord and joins my actual
   MiMITA server, whether MiMITA is already open or closed.
4. Inside MiMITA I can see my Discord friends and MiMITA friends,
   who is online, what they are playing, and who I can join.
5. Clicking JOIN inside MiMITA gets me into their playable
   session as quickly as the existing K join flow.
6. MiMITA shows how many players are online right now and
   how many of my friends are online.

RESEARCH

Read AGENTS.md, docs/ROUTER.md and all relevant routed specs.

Inspect
- docs/specs/social/discord-integration.md
- docs/specs/discord/rich-presence.md
- docs/specs/website/website.md
- docs/specs/networking/networking.md
- docs/specs/gui/guiv2.md
- src/social/discord-presence.cpp
- Existing Discord SDK, website identity and friendship owners
- Existing server browser, K join queue and coordinator
- Existing presence, session and count infrastructure

Review issue-c658bdbc80f1 and issue-5d4d90ca6366.
Use official Discord Social SDK documentation.

EXPAND THE ISSUE

Include

- Current implementation versus missing behavior
- Exact file/function owners and reusable call paths
- Recommended architecture and alternatives rejected
- Secure Discord account linking and unlinking
- OAuth setup and secret provisioning without exposing secrets
- Discord friends and MiMITA friends identity handling
- Discord Join Game with running and cold-start client
- In-game friend Join using the existing join queue
- Join reference expiry, permissions and admission checks
- Live global player counts and online friend counts
- Exact definitions for online, playing, offline and invisible
- Deduplication, heartbeat expiry and reconnect handling
- Privacy, blocks, private servers and unavailable Discord
- UI layouts and user actions
- Ordered implementation tasks with dependencies
- Event contracts with good and bad events
- Exact acceptance criteria and runnable proof commands
- Mutation tests and expected failing assertions
- Security, reliability and performance risks
- Remaining decisions and genuine external blockers

COUNTS

Distinguish online MiMITA players, online MiMITA friends,
Discord-online friends, and friends actively playing MiMITA.
Determine which counts the existing infrastructure can prove.
Specify authoritative sources and freshness rules. Avoid
double-counting reconnects and multiple devices.

PROOF

Require actual two-account Discord and MiMITA observations.
Correlate SDK results, join request, server registration and
client playable events in events.jsonl.
Test expired invites, full servers, private sessions,
incompatible builds, disconnects and bad connections.
Prove counts through join, leave, timeout and reconnect.

Preserve existing issue history. Append findings and a complete
cold-agent handoff to the issue using coordination tools.
Keep source inspection, build success, runtime proof and human
acceptance separate.

This activation is research and planning only. Do not implement
gameplay code, start builds or mark the feature solved.

The issue is ready when another agent can implement it in order
without having to rediscover the architecture or guess the
acceptance criteria.
```

## Agent suggestion

### 2026-12-28T16:32:15.553Z — discord-play-together-research

## Research expansion and cold-agent handoff (2026-12-28, agent `discord-play-together-research`) — Part 1/4: goal, current state, owners

Evidence labels: **observed** = read in this checkout or pinned evidence; **inferred** = follows from observed code; **proposed** = implementation contract to build; **unknown/external** = needs credentials, two real Discord accounts, or human product decision. This activation changed no source, started no build, and proved no gameplay.

### End goal and scope
Deliver the six player outcomes: (1) Playing MiMITA appears to Discord friends; (2) mode, map and party size appear when the host permits sharing; (3) a friend clicks Join Game in Discord and reaches the host's actual playable MiMITA room with MiMITA already running or cold-launched; (4) inside MiMITA the player sees authorized Discord friends and accepted MiMITA friends, their status and what they are playing; (5) JOIN inside MiMITA enters that playable session through the same pending-connect/coordinator/ICE path and latency class as the existing K/click join; (6) MiMITA shows current online player and online friend counts with explicit semantics.

This issue owns the authorized social layer. It reuses, and must not fork: `queueServerJoin`/pending-connect (`src/gui/gui-main.cpp`), coordinator/ICE signaling (`coordinator-server/server.js`, `src/network/coordinator-client.*`, `src/network/server-ice.cpp`), server handshake/admission (`src/network/server-packets.cpp`), website account/friendship owners (`website/server/server.js`, `friends.js`, `session.js`, `src/auth/*`), and the desktop Discord adapter (`src/social/discord-presence.cpp`). It does not own gameplay transport, server announcements, release notifications, or account migration.

### Current implementation vs missing behavior (observed in source)
**Discord presence exists but is unconnected and generic.** `src/social/discord-presence.cpp` loads `discord_partner_sdk.dll` from beside the EXE or `MIMITA_DISCORD_SDK_PATH`, initializes `Discord_Client`, sets application id `1587117401999278202`, and calls only `UpdateRichPresence` / `ClearRichPresence`. It loads 12 symbols (`Discord_RunCallbacks`, init/drop/set-app-id, update/clear presence, result helpers, Activity init/drop/type/details/state). `tickDiscordPresence(bool playing, bool multiplayer)` (called at `src/engine/whole-game-entry.cpp:463`) polls `config/discord-presence.json` every 2 s (currently `{"enabled": true}`), coalesces one in-flight update, and publishes only `menu`/`singleplayer`/`multiplayer` with `Main menu`/`In a game`/`Multiplayer`/`Single player`. `shutdownDiscordPresence()` clears on exit (`whole-game-entry.cpp:481`). No map, mode, party, privacy, session id, join secret, or per-policy detail. No `Connect`, `Authorize`, `UpdateToken`, refresh/revoke, status callback, launch command, `SetActivityJoinCallback`, invite/join-request callback, relationship query/change callback. `src/social/discord-sdk-c.h` already declares the required C ABI: `Discord_Client_Authorize/CreateAuthorizationCodeVerifier/UpdateToken/Connect/Disconnect/SetStatusChangedCallback/SetTokenExpirationCallback/RefreshToken/RevokeToken`, `Discord_Client_RegisterLaunchCommand`, `Discord_Client_SetActivityJoinCallback`, `SetActivityInviteCreatedCallback`, `AcceptActivityInvite`, `SendActivityJoinRequest`, `SendActivityJoinRequestReply`, `GetRelationshipsByGroup`, `SetRelationshipGroupsUpdatedCallback`, `SetUserUpdatedCallback`, `ActivityParty`/`Privacy`/`Secrets.SetJoin`/`SetSupportedPlatforms`. Evidence `docs/evidence/discord/20261228-presence.json` (generation 1692, run `20261228_154839`) proves only `discord.presence.sdk_loaded` and `discord.presence.updated` callback success; visual Discord display, second account, private-detail behavior, OAuth, friends and Join Game are unverified/unimplemented. `discord_partner_sdk.dll` is present in the repo root (observed); `devscripts/setup-discord-sdk.py` installs pinned archive `1.11.25943`.

**Accounts/auth exist and are reusable.** `src/auth/auth-system.*` + `auth-token.*` hold the game session token in Windows Credential Manager (file fallback `config/auth-token.json`), expose `AuthSystem::instance().user()` (`id`, `displayName`, `sessionToken`), and call website APIs through `src/website/api-client.cpp` to `https://mimita.fun`. `website/server/server.js` has authenticated `/api/auth/me`, session cookies and game-session link flows (`/api/auth/link-code`, link-claim/poll/finalize, `/api/client-login`, `/api/game/auth`); `website/server/session.js` authenticates and throttles `users.last_seen_at`. No Discord OAuth/link routes or token storage exist.

**Friendships exist for the website only.** `website/server/migrations/009_social_features.sql` defines `friendships(status pending/accepted/blocked)` and `blocks`; `website/server/friends.js` lists accepted non-blocked friends, supports requests/accept/reject/remove/status, and `FRIENDS_LIST_QUERY` returns `website_active` from `users.last_seen_at > now() - 5 minutes`. `session.js` updates `last_seen_at` at most once per 60 s of authenticated website requests. `website/src/pages/Friends.jsx` renders `● Active on website` / `○ Offline`. Per `docs/specs/website/website.md` R-FRIEND-ACTIVITY-01 this proves website activity only, not gameplay presence. There is no in-game friends menu (`src/gui/gui-main.h` has no `GUI_MENU_FRIENDS`), and `config/gui/main-menu.json` has no friends button or counts.

**Joining exists and is proven.** `ServerJoinRequest` and `queueServerJoin`/`cancelPendingServerJoin` live in `src/gui/gui-main.cpp` (~line 960). `src/engine/engine-tick-state.cpp` consumes the pending connect, preloads the requested map, opens `PasswordPopup` for password rooms, and starts `mpIceConnectStart` (async coordinator/ICE) or direct UDP. `src/network/server-browser.*` fetches `POST /api/coordinator/list`, announces new public rooms, and `src/engine/engine-tick.cpp:488-570` renders the K/click JOIN notice with `noticeId`/`joinRequestId`. `coordinator-server/server.js` owns room registration/heartbeat/ready (`/api/coordinator/ice/host`, `ready`, `lookup`, `begin-join`, `host-poll`), 30 s room timeout (`ROOM_TIMEOUT_MS`), full/version checks in `begin-join`, and one-time join tokens validated by `src/network/ice/ice-server.cpp` / server handshake; `src/network/server-ice.cpp` reports host heartbeat with authoritative player count via `coordinatorIceHostPoll(roomCode, sessionId, playerCount)`. Existing client/server proof events: `network.server.joinable`, `network.server.player.registered`, `network.client.join.queued` (with `notice_id`, `join_request_id`, `source`), `network.client.connect.requested`, `network.client.join.playable`, `network.client.join.failed`, `network.client.join.cancelled`. Pinned proof: `docs/evidence/server-notice-join/summary.json`, generation 1663, e.g. `healthy_key_final` (K-to-playable 1938 ms), `healthy_click_final` (2983 ms), `k_join_final.json`, `browser_join_final.json`; reusable harness `devscripts/server-notice-join-test.py`.

**Counts infrastructure is insufficient.** The only live count is `room.players` in each coordinator room, self-reported by host heartbeat (`src/network/server-ice.cpp:165`, `coordinator-server/server.js` `/host-poll`), not identity-based, not global, and expires only with room at 30 s. Website `last_seen_at` is website activity only. There is no presence lease, distinct-player aggregation, friend gameplay count, or count API. `friends.js` does prove accepted friendship + block filtering and can be reused for friendship authorization.

**Issue history.** `issue-c658bdbc80f1` (parent) states Discord account linking, OAuth scopes, friends and invites remain the authorized phase. `docs/specs/social/discord-integration.md` and `docs/specs/discord/rich-presence.md` already specify owners, opaque expiring join reference resolved through existing queue, distinct identities until verified linking, protected tokens, short-lived presence, and evidence events. `issue-5d4d90ca6366` implemented the shared notice/K/click queue and R-NET-JOIN-NOTICE-01; reuse that path unchanged after room resolution. No source inspection here proves runtime behavior; prior evidence is limited as stated in `docs/evidence/discord/20261228-presence.json`.

## Agent suggestion

### 2026-12-28T16:32:35.407Z — discord-play-together-research

## Research expansion — Part 2/4: architecture, account linking, friend identity, join references

### Recommended architecture (proposed)
Three authorities, no duplicate owner:
1. **Client Discord/social adapter** (`src/social/`, extending `discord-presence.cpp`; add e.g. `discord-connected.*`, `social-presence-client.*`, `friend-presence-cache.*` only if one owner per concern stays clear): owns SDK lifecycle and callbacks, token use (access token only, never client secret), presence publication, launch command, Discord relationship snapshot, pending join-secret hold, and converting a resolved join into `queueServerJoin`. Callbacks run on the game thread; no network request or SDK update per frame.
2. **Website social backend** (`website/server/social.js` + `discord-oauth.js`, mounted at `/api/social`; new migration e.g. `011_discord_social.sql`; reuse `authenticate`/game-session auth, `friendships`/`blocks`, `users`): owns verified MiMITA↔Discord account links, encrypted OAuth token storage/exchange/refresh/revoke, presence leases and deduped counts, friend presence projection, privacy/policy, and short-lived join-reference issuance/resolution. This is the only owner of identity, friendship/privacy and social counts. It calls the coordinator server-to-server only to verify a host's `host_session_id` and room liveness (add e.g. internal `/api/coordinator/ice/verify-host` requiring an internal env token, never exposed to clients).
3. **Coordinator + game server keep transport/admission authority**: coordinator still owns room registry, readiness, capacity, protocol/schema checks and ICE tokens; the game server still owns final handshake password/capacity/build admission. Social join resolution never bypasses them.

Data model (names illustrative; align with migration style):
- `discord_account_links(user_id PK/FK users, discord_user_id UNIQUE NOT NULL, discord_username, linked_at, revoked_at NULL, refresh_token_enc, access_token_enc, token_expires_at)`. Store tokens encrypted at rest with backend-only key (`SOCIAL_TOKEN_KEY`); never return refresh tokens to clients; never log tokens. Client keeps only current access token in memory/Credential Manager if needed.
- `social_presence_sessions(session_id UNIQUE per identity, identity_kind account|guest, user_id NULL, guest_token_hash, state menu|playing, room_code NULL, host_session_id_hash NULL (never returned), share_policy, visibility visible|invisible, protocol_version, started_at, last_heartbeat_at, expires_at)`. Heartbeat updates row; expiry `expires_at <= NOW()` using server clock. One row per client instance; counts dedupe by identity `user:<id>` or `guest:<server-issued session>`; cleanup deletes rows older than ~10 min.
- `social_join_references(id hash PK, raw_token, room_code, host_user_id, host_session_id_hash, created_at, expires_at, revoked_at, max_uses NULL, use_count)`; raw token returned once to host, stored hash only; TTL 120 s, rotate/publish new token every 60 s (old expires at own TTL), immediate revoke on leave/privacy/room change/disconnect; never log raw token. Private/password: no ref for private; password-protected public returns `password_required` and never includes password; in-game existing `PasswordPopup` collects it. Optional audit/bounded metrics in backend logs + journal with correlation id, no friend lists/tokens.

**Alternatives rejected (with reason):**
- New direct/presence join transport instead of coordinator/ICE: duplicates admission/transport and breaks R-NET-JOIN-NOTICE-01; rejected.
- Put account linking and counts only in coordinator: coordinator has no account/session/friendship authority and stores ephemeral rooms; website owns accounts/friends and TLS; rejected.
- Use `users.last_seen_at` as gameplay presence/friend count: explicitly website activity only (`website.md`); cannot prove playing/session; rejected.
- Game client calls Discord token exchange directly with client secret or enables Public Client: secret would ship in client; official docs recommend confidential backend exchange; rejected (Public Client only if product later chooses no-backend, not here).
- Merge Discord/MiMITA identities by display name or mutual friend guess: spoof/ambiguity; keep distinct until verified `discord_account_links` row matches Discord user id; rejected.
- Copy Discord friend graph into Postgres: privacy/staleness; SDK keeps it live client-side; backend stores only verified account link; rejected.
- Encode signed room code/password directly in Discord presence secret: leaks/replay and cannot revoke; use server-stored opaque random ref; rejected.
- Count raw room `players` or reconnect inserts as global online: double-counts devices/reconnects and misses menu clients; distinct fresh identity leases required; rejected.

### Secure Discord account linking, unlinking and OAuth setup
Official Discord Social SDK desktop flow (verified against docs fetched 2026-12-28):
- OAuth scopes: `Client::GetDefaultPresenceScopes` = `openid sdk.social_layer_presence` (account linking, friends list, rich presence). Do not request communication scopes unless later needed.
- Register redirect URI in Discord Developer Portal OAuth2 for app `1587117401999278202`: Desktop `http://127.0.0.1/callback`. Client calls `Discord_Client_CreateAuthorizationCodeVerifier` (PKCE challenge/verifier), `Discord_AuthorizationArgs_SetClientId/SetScopes/SetCodeChallenge`, `Discord_Client_Authorize` on explicit player click "Link Discord" (never at startup without consent). Official docs say SDK uses Discord overlay/browser and handles redirect; verify C ABI behavior.
- Client sends only `{code, code_verifier, redirect_uri}` plus its existing MiMITA game session token (existing auth header) to authenticated `POST /api/social/discord/link`. Backend performs confidential server-to-server exchange to `https://discord.com/api/v10/oauth2/token` (`grant_type=authorization_code`, client_id, client_secret, code, code_verifier, redirect_uri), then `GET /users/@me` with access token to verify Discord user id/username. Backend rejects if Discord id already linked to another MiMITA account (409), user deleted, invalid/expired code, or unverified account; stores link + encrypted refresh token, returns short-lived SDK access token + verified Discord profile id/name to client. No token/secret/code/verifier in logs, journal, URLs, or chat.
- Client calls `Discord_Client_UpdateToken(Bearer, accessToken)` then `Discord_Client_Connect()`. Keep unconnected desktop presence for players who never link. On `SetStatusChangedCallback(Ready)` snapshot `GetRelationshipsByGroup`; start connected presence. On `SetTokenExpirationCallback` or status error call authenticated `POST /api/social/discord/token` so backend refreshes using stored refresh token (server-to-server, returns new access token); on Discord `400 invalid_grant`, clear local token/link view, emit `social.discord.connection` `revoked|failed`, fall back to unconnected presence. Optional later hardening: `APPLICATION_DEAUTHORIZED` webhook verified with Discord public key.
- Unlink: `DELETE /api/social/discord/link` authenticated; backend calls Discord token revoke endpoint with client credentials, deletes/revokes link row and encrypted tokens; client calls `Disconnect`, clears in-memory token/cached friend list, emits `social.discord.friends.updated` authorized=false counts 0 and `social.discord.unlink.completed`; unlinked desktop presence can continue per setting. Unlink must not sign out MiMITA or stop offline play. MiMITA logout disconnects this client's connected session; server-side link persists until unlink/revoke.
- Secret provisioning: `DISCORD_CLIENT_ID=1587117401999278202`; add `DISCORD_CLIENT_SECRET` and `SOCIAL_TOKEN_KEY` (32+ random bytes for at-rest encryption) only to VPS website env (`/root/mimita-site/website/.env`), never repo/Git/client/log. Per `docs/operations/website-operations.md` never print/source/paste `.env`; check only presence. Per `website-agent-deployment.md`, secret and DB-schema changes are outside standing routine authorization: operator/human must provision secret and approve/apply migration. Local tests mock Discord HTTP; live OAuth requires real secret + registered redirect URI (external blocker).
- `discord_account_links`/presence migration is a schema change requiring explicit human approval under website rules; implement/test locally with PGlite, do not apply production without approval.

### Friend identity handling (Discord vs MiMITA)
- MiMITA friend = accepted `friendships` row, not blocked either direction; reuse `/api/friends` query/auth; add gameplay presence projection in `social.js` rather than reusing `website_active`. Do not break `R-FRIEND-ACTIVITY-01` website badge; in-game uses new gameplay fields and may label website activity separately.
- Discord friend = SDK relationship where `DiscordRelationshipType == Friend` from `GetRelationshipsByGroup`/`GetRelationships`; filter out `Blocked`, `PendingIncoming`, `PendingOutgoing`, `Implicit`, `Suggestion` from friends count/list. Use `SetRelationshipGroupsUpdatedCallback`, `SetRelationshipCreated/DeletedCallback`, `SetUserUpdatedCallback`; cache handles, refresh via coalesced dirty flag (no per-frame loop). Only this app's activity appears in `UserHandle.GameActivity` per official docs.
- Verified merge: backend returns `discord_linked` (and verified `discord_user_id` only to authorized accepted friends/self) from `discord_account_links`. Client merges a MiMITA friend row with a Discord friend row only when verified Discord id matches; show both badges. Otherwise keep separate rows. Unlinked Discord friends never expose a MiMITA profile unless separately linked + MiMITA friends. Minimum actions: reuse website friend management; respect Discord `Blocked` and MiMITA `blocks` for visibility/join; Discord friend requests/blocking via SDK may follow later.
- Never upload the Discord friend list to backend. Backend never claims Discord-online status; client computes `discord_friends_online` and Discord game activity locally. Backend only supplies authorized MiMITA friend presence and verified links.

### Join reference, expiry, permissions, admission (proposed exact behavior)
- Host must be signed in to MiMITA, Discord connected/linked with sharing/join allowed, in a live public non-password session. Host client gets room/host session identity from server/room (`host_session_id` in server ICE state; never log it) and calls authenticated `POST /api/social/join-references` with room code, host_session_id, visibility policy, build/protocol/schema; backend verifies room via coordinator and host session match, returns raw opaque token (random >=128-bit, stored hash only), `expires_at` now+120 s, `refresh_after` now+60 s. Host rotates/refreshes before expiry and on room/map/mode/player-count/visibility change; old token valid until own expiry; backend revokes immediately on private toggle, host leave/disconnect/room close, or privacy change.
- Connected host Activity: `Playing`, details/state include mode + map only when `share_details` permitted; `ActivityParty` id = opaque session/party id, currentSize = authoritative server player count (or 1 solo), maxSize = server max; privacy Public when sharing allowed else generic/Private; `ActivitySecrets.SetJoin(join_ref)` only when sharing and joins permitted; `SupportedPlatforms = Desktop`; clear secrets/details for private/invisible/disabled. Never put room code/password/address/account id in presence; join secret is opaque ref only. Unconnected desktop presence stays generic "Playing MiMITA"/menu without join secret; connected presence requires link.
- Discord click Join (running): `SetActivityJoinCallback(joinSecret)` registered at startup before `Connect`. Callback copies secret in memory, creates `correlation_id`, emits `social.discord.join.requested` (`source:"discord_join"`, `has_ref:true`, no raw secret). Resolve immediately `POST /api/social/join/resolve` `{join_ref, correlation_id, client_build, protocol}` (Bearer MiMITA session if present or guest session token). Backend hashes ref, rejects not_found/expired/revoked/private/blocked/full/incompatible/rate_limited, verifies room live/owned/host policy; on success returns room code + metadata + admission ticket/expires_at, emits `social.discord.join.result` accepted; client calls `queueServerJoin` with `source:"discord_join"`, `joinRequestId` = correlation, metadata, and enters existing state/menu path. Existing coordinator `begin-join` and server handshake recheck capacity/version/password/build and are authoritative; failures map to existing `network.client.join.failed` plus rejected/terminal `social.discord.join.result`; never stuck. Rejections show actionable notification (`Invite expired`, `Server full`, `Incompatible version`, `Private server`, `Password required`, `Room closed`, `Blocked`) and emit bounded reason; no retry loop.
- Discord click Join (cold launch): `Discord_Client_RegisterLaunchCommand(appId, "mimita://")` (or verified executable launch command; actual URI/OS association to verify with real second account) called every start before Connect. Discord launches game and holds pending join up to 180 s from click (official docs). On startup initialize SDK, register all callbacks (`SetActivityJoinCallback` etc.) *before* `Connect`, connect/update token as early as possible before main-menu/account UI and world load, hold pending secret in memory, resolve and `queueServerJoin` once ready; show visible `Joining friend...` while waiting. Never persist secret to disk/log. If callback never arrives within 180 s or SDK unavailable emit bad-path `social.discord.join.missed` with bounded reason and no stale join. Recipient must be connected/authorized to Discord app for callback (recipient link required; unlinked recipient needs link prompt/provisional account — see decisions).
- In-game friend JOIN: row with fresh `playing` friend and join allowed shows JOIN. Client calls authenticated `POST /api/social/join/request` `{target_user_id, session_id?, correlation_id}` or uses target's fresh join_ref; backend verifies accepted non-blocked MiMITA friendship (or verified linked Discord path), visibility/join allowed, guest/session fresh, resolves/mints same ref/ticket, returns room metadata or bounded reason. Client calls same `queueServerJoin` with `source:"friend_join"`; identical notification/cancel/password popup/engine path; K/click unchanged. For Discord-only friends (no MiMITA link): JOIN/Ask uses SDK `SendActivityJoinRequest(targetDiscordUserId)`; host `SetActivityInviteCreatedCallback` receives type JoinRequest; host client shows approve prompt or auto-approves only if public+join setting+capacity, then `SendActivityJoinRequestReply`; requester `AcceptActivityInvite` yields joinSecret then same resolve/queue. If denied/expired show pending/denied and do not queue. If SDK proves a different documented behavior, record actual behavior; do not invent a second transport.
- Password/private: private sessions never mint join refs, show generic presence, JOIN disabled; password-protected public rooms may expose mode/map/party if permitted but resolve returns `password_required` without password; in-game friend JOIN opens existing `PasswordPopup` (queue resume after password), Discord join shows instruction/password prompt if available for that room, never bypasses server password. Full/incompatible checks at resolution (fast reject), coordinator `begin-join`, server handshake (final), all rechecked at join time; never trust ref after expiry.
- Reference abuse: rate limit per token/IP/account, max uses bounded by capacity/attempts, revoke immediately on policy change/rotation, never queue expired/revoked refs, audit ref id hash/prefix only. Discord join path may be guest; if joiner has linked MiMITA account enforce blocks either direction. In-game path always enforces website friendship. Two-account proof must show non-friend cannot see private details and blocked MiMITA friend cannot join.

## Agent suggestion

### 2026-12-28T16:32:51.779Z — discord-play-together-research

## Research expansion — Part 3/4: presence counts, UI, event contract

### Presence leases, heartbeats, expiry, counts — exact definitions
**Authoritative source:** website social backend presence lease table, server clock `NOW()`, fed by client heartbeats authenticated by existing MiMITA session token or server-issued anonymous guest session token. Not `last_seen_at`, not room `players`, not Discord status. Room `players` stays server-authoritative party size for host activity/join metadata (already reported by `server-ice.cpp` host-poll); never sum rooms for global count.

**Lease protocol:** `POST /api/social/presence/heartbeat` every 15 s while interactive client alive (menu or playing; pause/editor still online while process alive; dedicated/export process never sends). Body: client instance id (random per launch, new on restart), state `menu|playing`, room code + host_session_id only if hosting, build/protocol/schema, visibility `visible|invisible`, share policy `{share_activity, share_details, allow_friends_join, allow_discord_join}`. Server writes/updates by (identity, session_id), `last_heartbeat_at=NOW()`, `expires_at=NOW()+45s`. TTL 45 s (three missed beats). `POST /api/social/presence/leave` on clean exit/disconnect sets `left_at`/deletes lease immediately; crash expires via TTL. First heartbeat on startup after auth/guest token; if auth `Checking`, use guest identity then upgrade to account identity on sign-in (leave guest lease, start account lease) without double count. No per-frame heartbeat; coalesce requests; backoff 5/15/30 s while offline; never block game loop; backend unavailable leaves game playable.

**Exact terms:**
- **Online MiMITA player / `online_players` (global count):** distinct fresh non-invisible identities with >=1 lease where `expires_at > NOW()`: authenticated identity = `user:<users.id>`, guest identity = `guest:<server-issued guest session>`; multiple devices/sessions/reconnects of one account count once; guest counts once per session; includes menu and playing. (Recommended default; product decision if guests excluded — UI tooltip "players with MiMITA open".) Response includes `as_of_utc`.
- **Online MiMITA friend / `mimita_friends_online`:** distinct accepted, non-blocked MiMITA friends of viewer with >=1 fresh visible non-invisible lease. Multiple devices count once. Excludes self, pending, blocked either direction, invisible, expired.
- **Discord-online friend / `discord_friends_online`:** viewer's SDK relationships where `DiscordRelationshipType == Friend` and `UserHandle.Status() != Offline` (Online, Idle, Dnd, Streaming count online; Invisible/Unknown/Offline offline), computed locally; excludes Blocked/pending. Never sent to backend.
- **Friends actively playing MiMITA / `friends_playing_mimita`:** distinct persons in union of (a) MiMITA friends with fresh visible lease `state == playing` (playable session; menu/editor/loading-not-playable excluded) and (b) Discord friends whose `GameActivity` for this app is present (not invisible/offline). Merge (a)+(b) when verified `discord_account_links` maps MiMITA friend to same Discord user id; otherwise Discord-only friend counts once via Discord; no double count. Private/not-share-details still counts as playing (generic "Playing MiMITA") but exposes no mode/map/party/join; invisible excluded. Global `playing_players` optional, not required.
- **Offline:** no fresh lease (expired >45 s, left, crashed, launcher closed) or Discord Offline. Stale lease must never display.
- **Invisible:** player toggles hide: appears Offline in MiMITA friend list/counts, excluded from `online_players` and `friends_playing_mimita`, no join ref, resolve returns unavailable; clear detailed Discord activity/join secret so Discord shows offline/generic per policy; never display mode/map/party.
- **Playing:** reached playable session (`network.client.join.playable` observed for client; lease state playing); host playing when server+client playable; party size from authoritative server count clamped [1,max]. Menu/browser/editor = online not playing.
- **Freshness:** every API response includes `as_of_utc` and `freshness_ttl_ms=45000`; UI refreshes counts at most 1/s or on change; friends panel refresh on open + every 15 s + event-driven; stale indicator if last successful fetch >45 s; backend outage shows last known with last-updated or `—`, never fabricates fresh counts. Tests: join increments exactly once; duplicate heartbeat/reconnect/multiple devices do not increment account; leave decrements immediately; stop heartbeats unchanged until 45 s then decrements; reconnect within TTL no double; after expiry new heartbeat increments once; two accounts see same global and own friend counts; blocked/invisible excluded.

### UI layout and user actions (proposed)
Use existing JSON GUI layout (`config/gui/*.json`, `src/gui/gui-main.cpp`, `uiDrawText/uiButton`) and notifications; no new renderer.
- Main menu (`config/gui/main-menu.json`): add `FRIENDS` button (e.g. below AVATAR/HELP) and live line/panel `ONLINE: N players · N friends online` with breakdown if space (`X MiMITA · Y Discord · Z playing`). Refresh only while menu active.
- New `GUI_MENU_FRIENDS` + `config/gui/friends-menu.json`, drawn by `src/gui/menus/friends-menu.cpp/.h` (follow online-menu helper pattern). Header `FRIENDS`; Discord row `Link Discord` or `Discord: Linked as <name> [Unlink]`; privacy toggles `Share activity on Discord`, `Share session details`, `Allow friends to join`, `Invisible`; global header `N players online`; sections/tabs `Playing MiMITA (n)` rows [avatar/name][Discord/MiMITA/linked badge][mode · map · party][JOIN], `Online — Discord (n)`, `Online — MiMITA (n)`, `Offline (n)`; states `Discord unavailable — showing MiMITA friends`, `Not signed in — sign in to see friends`, `No friends yet`; row JOIN disabled with reason when not permitted (`Private`, `Full`, `Incompatible`, `Link Discord to join Discord friends`, `Invite expired`). Keyboard: click/Enter within menu; no global single-key conflict; Esc/back like other menus; never steal chat/terminal/editor input or K. Profile view not required.
- Settings/privacy may live in Friends header and/or existing settings; if adding `config/social.json`, document defaults/hot reload; `config/discord-presence.json` can stay master enable. Reuse `NotificationSystem::pushImportantAction` for join progress/cancel (`Joining <friend>...` with CANCEL via `cancelPendingServerJoin`) and `pushCritical`/important for bounded failures; cold Discord join shows `Discord invite: connecting to <server>...`; password reuses existing `PasswordPopup`; no new transport. Also surface counts in Online/Community browser header if cheap. Verify layout 1280x720 and 1920x1080.

### Event contract (canonical journal; bounded fields, no secrets/friend lists)
Keep existing `discord.presence.*` and `network.*` events working; add `social.discord.*`/`social.presence.*` (or documented aliases; do not break existing evidence). All fields bounded strings/enums; never raw tokens, secret/code/verifier/join ref, friend names/ids list, password, IP, or private room map/mode when hidden. Include `correlation_id`/`join_request_id` where applicable.

Good events:
- `social.discord.connection`: `status` `ready|unavailable|authorized|revoked|failed|disconnected`, bounded `reason_code` (`not_linked|sdk_missing|token_expired|invalid_grant|discord_offline|revoked|disabled`), `authorized` bool; no token.
- `social.discord.activity.applied`: `activity_kind` (`menu|singleplayer|multiplayer|private|invisible|cleared`), `visibility`, `details_shared` bool, `party_size`/`party_max` (0 hidden), `has_join_ref` bool, `result` (`success|failed|skipped`). Existing `discord.presence.updated` may also emit for SDK callback compatibility; proof uses this.
- `social.discord.link.started|succeeded|failed|unlink.completed` (client; bounded reason; no tokens).
- `social.discord.join_ref.issued|rotated|revoked`: `ref_id` hash prefix, `room_code` only if public, `expires_in_ms`, `reason_code`; never raw ref.
- `social.discord.join.requested`: `correlation_id`, `source` (`discord_join|discord_invite|friend_panel|discord_join_request`), `has_ref` bool, `is_cold_launch` bool, `received_at_ms`.
- `social.discord.join.result`: `correlation_id`, `outcome` (`accepted|rejected`), `reason_code` (`ok|expired|not_found|revoked|private|blocked|room_gone|full|incompatible_version|password_required|rate_limited|unauthorized|sdk_unavailable`), `room_code` only on accepted if shareable, `resolve_ms`, `next_event` expected `network.client.join.queued` or `none`.
- `social.discord.friends.updated`: `authorized` bool, `discord_online_count`, `discord_playing_count`, `mimita_online_count`, `merged_count`, `playing_total_count`, `snapshot_reason` (`connect|relationship|user_updated|refresh|revoked`); no names/ids; revoke zeroes counts.
- `social.presence.session.started|upgraded|left`: short session fingerprint, `identity_kind`, `state`, `reason_code`. `social.presence.heartbeat.failed` on failure/recovery only (not every beat). Client `social.presence.counts` on change/at most 1/s: `online_players`, `mimita_friends_online`, `discord_friends_online`, `friends_playing_mimita`, `as_of_utc`, `freshness_ttl_ms`, `source` (`server|cache|unavailable`), `changed` bool. `social.presence.visibility.changed`; `social.presence.lease.expired` observed.
- Existing correlation chain for success: `social.discord.join.result` accepted → `network.client.join.queued` (source discord_join/friend_join, same join_request_id) → `network.client.connect.requested` → server `network.server.player.registered` (same room/player) → client `network.client.join.playable`; in-game friend also friend presence session id in queue/result.

Bad events/conditions (absent in good runs; explicit reject events so tests assert):
- `social.discord.join.result` rejected reasons above for expired/full/private/incompatible/blocked/unknown ref; `social.discord.join.missed` (cold launch callback absent/after window), `social.discord.join.stranded` (accepted/enqueued without playable within timeout), optional `social.presence.count.mismatch` client-side compare; any `activity.applied` with `details_shared=true` for private/invisible; `friends.updated` non-zero after revoke; duplicate `network.client.join.queued`/connect for one correlation; leak assertion scan (journal/events contain no raw join ref, token, client secret, password, private map/mode when hidden, friend id/name lists).

## Agent suggestion

### 2026-12-28T16:33:13.342Z — discord-play-together-research

## Research expansion — Part 4/4: ordered tasks, acceptance/proof, mutations, risks, decisions

### Ordered implementation tasks (also created/linked in coordination with dependencies)
- **d93a-t1-spec** (no deps): Update `docs/specs/social/discord-integration.md`, `docs/specs/discord/rich-presence.md`, `docs/specs/website/website.md` (friends presence/counts), `docs/specs/gui/guiv2.md` (friends UI/counts), cross-ref `docs/specs/networking/networking.md` only if join contract needs; add rule ids/event tables/decision log. No code. Acceptance: cold spec review; owners/reuse map, event/privacy/count definitions, no contradiction.
- **d93a-t2-backend-social** (dep t1): New migration (human-approved for prod), `website/server/social.js` + `discord-oauth.js`, routes for link/link exchange/unlink/token refresh, guest session, presence heartbeat/leave/counts, friend presence projection, join ref issue/resolve/request, coordinator host-verification call, rate limits/encryption/auth; PGlite/unit tests with mocked Discord + local coordinator; no real secret committed. Acceptance: link/unlink/revoke/refresh/privacy/dedupe/count/expiry two-user/two-session tests.
- **d93a-t3-presence-client** (dep t2): Client social presence module (account/guest token, 15 s heartbeat + TTL awareness, menu/playing/playing-host state, privacy/invisible, leave/upgrade, bounded events, no per-frame/blocking); count fetch/cache; wire from `whole-game-entry`/engine tick/auth/lifecycle; reuse auth token, add guest token endpoint. Acceptance: journal+API prove join/menu/playing/leave/timeout/reconnect/multi-device dedupe; offline backend leaves game playable.
- **d93a-t4-sdk-connected** (dep t2,t3; can start with mocks): Extend `src/social/discord-presence.cpp`/split connected adapter: load needed SDK symbols, Authorize PKCE default presence scopes, UpdateToken/Connect/Disconnect, status/token-expiration/backend refresh, unlink/revoke, launch command registration, relationship snapshot/groups/callbacks, Activity fields party/details/privacy/join secret, desktop+connected coexistence, coalesced updates. Acceptance: connected SDK status/link/unlink/relationship/timeout behavior with mock/real; no secrets in logs; absent/unavailable SDK safe.
- **d93a-t5-join-reference-client** (dep t2,t4): Host join-ref issue/rotate/revoke via backend, activity secret/party updates, `SetActivityJoinCallback` registered before Connect, cold-launch pending secret queue + early connect, resolver → `queueServerJoin` (`source:"discord_join"`), Discord-only friend join request/approval (`SendActivityJoinRequest`, host callback/reply, `AcceptActivityInvite`), password/private handling, event/reason mapping; no new transport. Acceptance: running+cold two-account joins reach existing playable chain; expired/full/private/incompatible/blocked reject cleanly with reasons.
- **d93a-t6-friends-ui** (dep t3,t4,t5): Friends menu + main-menu counts, merge/dedupe/status/badges, link/unlink/privacy controls, JOIN actions (MiMITA direct + Discord request), notifications/cancel/password reuse, degraded/empty states, config JSON/text layout at 1280x720 and 1920x1080. Acceptance: UI actions reach same queue; counts match server; no private details to unauthorized/invisible; input ownership preserved.
- **d93a-t7-harness-mutation** (dep t3,t4,t5,t6): Extend/new isolated harness (`devscripts/social-play-together-test.py` + local website/coordinator mock/proxy + root dev-loop isolated runs) for two-account backend/auth simulation and real-client correlation; test-only mutation hooks with expected failing assertions; persist evidence under `docs/evidence/social-play-together/`. Acceptance: healthy/failure/mutation matrix deterministic offline; no production Discord/webhook/secret.
- **d93a-t8-live-proof-handoff** (dep t7 + approved secret/redirect/deploy): With two real Discord + two MiMITA accounts, observe actual Discord profiles, Join Game running+cold, in-game JOIN/friends/counts, join/leave/timeout/reconnect/bad connection, failure cases; persist journals/measurements/observed UI notes; update issue/spec/changelog; leave human acceptance and production deployment analytically separate; do not mark solved without verified proof or exemption. Remove/keep test mutations env-gated only; preserve unrelated work.

### Acceptance criteria (observable, all require retained evidence)
1. Two real Discord friend accounts: A links Discord, launches MiMITA, starts public server with sharing; B sees Playing MiMITA on A's profile with mode/map/party when permitted; when A sets private/disabled/invisible, B sees generic/no private details (actual Discord UI screenshot/notes on B).
2. B clicks Join Game in Discord with MiMITA running → B enters A's exact room; repeat with B's MiMITA closed → Discord cold-launches B and B reaches playable room within SDK 180 s window. Evidence chain matches run/build/room/player: `social.discord.join.result` accepted → `network.client.join.queued` (matching join_request_id, source) → `network.client.connect.requested` → server `network.server.player.registered` → client `network.client.join.playable`, plus actual Discord UI observation. Record callback/resolve→queued and selection→connect/playable latencies; selection-to-connect <=50 ms class and playable comparable to existing `k_join_final.json` (report medians, not exact ms).
3. In-game Friends panel for signed-in viewer shows Discord + MiMITA friends, online/playing status, permitted mode/map/party and JOIN; clicking JOIN enters same playable room through shared queue with cancel/password/failure; merged linked friend appears once/counts once; blocked/pending hidden; Discord-only unlinked friend cannot bypass approval. Measure JOIN click→connect/playable vs K path.
4. Counts verified in API + UI: two accounts -> online_players 2, each mimita_friends_online 1 when visible, friends_playing_mimita 1 when one plays; Discord-online friend count reflects SDK status not MiMITA. Join increments at most once; duplicate heartbeat/reconnect/multiple devices same account keep 1; clean leave immediate; heartbeat stop stays until 45 s TTL then drops; stale >45 s never shown; reconnect after expiry adds once; invisible/blocked/pending excluded; viewers see own friend counts; guest counts one session and never appears as friend; global matches backend `COUNT(DISTINCT identity)` at sampled `as_of_utc`.
5. Failure/admission matrix: expired ref (>120 s), revoked ref (privacy toggle/host leave), unknown/tampered ref, full, incompatible protocol/schema, private/not-listed, password-protected (prompt/no bypass), blocked MiMITA account, non-friend Discord contract (no Join UI), coordinator unavailable, Discord absent/disabled/unlinked/revoked/expired token, guest cold join, bad connection/blackout/reconnect: specific bounded reason, no stuck state, no queue for rejected, no private detail leak, offline gameplay unaffected.
6. Security/privacy: no raw token/client secret/code/verifier/join ref/password/friend names in logs/journals; encrypted at rest; unlink revokes+clears; expiry server-enforced; rate limited; tampering cannot broaden scope; migration tested; no secret in Git.
7. Performance: <=1 heartbeat/15 s/client; no per-frame SDK/activity/network; update/relationship callbacks bounded/coalesced; counts query indexed/bounded; measure activity/update counts and main-thread time; no duplicate outbound update when state unchanged.

### Runnable proof plan (implement harness in t7; existing commands verified)
- Website/backend tests (PGlite, mocked Discord HTTP, no secret): `cd website; npm test` (focused `node --test server/social.test.js server/discord-oauth.test.js server/presence.test.js` after adding); `npm run build` if frontend touched.
- Coordinator contract: `python -m unittest devscripts/quality/test_coordinator_server_announce.py` plus new host-verify/social test; local coordinator with `MIMITA_TEST_COORDINATOR_MUTATION` for existing mutations.
- Build only through root dev-loop: `python devscripts/build-note.py --changes ... --why ... --files ... --expected-seconds ...`; `python devscripts/agent-coord.py build request --auto --kind integration --why ... --expected-seconds ... --paths ... --issue issue-d93a6284563b`; after approval `python devscripts/dev-loop.py --request agent-build --build-request <id>`; delegate wait to subagent; read postmortem.
- Isolated local harness: existing `python devscripts/server-notice-join-test.py --mode key|click --build-id <id> --game-generation <g> --out docs/evidence/...json`; new `python devscripts/social-play-together-test.py --source discord|friend|friend-request --cold --failure <expired|full|private|password|incompatible|blocked|discord-unavailable|coordinator-down> --badconn <preset> --out ...` for deterministic local backend/SDK mock and real-client events; add isolated profiles as needed.
- Live two-account proof (external setup required, not CI): local/prod website with `DISCORD_CLIENT_SECRET` only in env (never echo), real Discord desktop on both accounts, pinned MiMITA via root dev-loop isolated/visible runs; inspect `python devscripts/evidence-watch.py list --json`/`tail`; save journals + screenshots/notes; aggregate with `python devscripts/measure-events.py <run> --event ... --latency-a ... --latency-b ... --out ...`; persist `docs/evidence/social-play-together/<label>.json` and raw journals before pruning.
- Mutation tests (test-only env/local backend hooks; never leave broken behavior; each must fail named assertion, record `mutation_*.json`):
  * `omit_join_callback` — skip `SetActivityJoinCallback` registration; proof fails waiting requested/accepted (running+cold).
  * `accept_expired_ref` — bypass TTL in local backend; proof fails asserting expired rejected/no queue.
  * `skip_full_check` (existing coordinator mutation) — full room accepted; proof fails at reject expectation.
  * `skip_version_check` (existing) — incompatible accepted; proof fails.
  * `double_count_reconnect` — count session rows not distinct identity; reconnect/second-device count assertion fails (must stay unchanged).
  * `stale_lease_counts` — ignore `expires_at`/TTL; timeout assertion fails after 45 s.
  * `leak_private_details` — put private map/mode in activity/details; privacy journal/UI assertion fails.
  * `show_blocked_friend` — include blocked/pending in projection; friend list/count assertion fails.
  * `omit_playable`/`omit_player_registered` (existing style) — accepted join without playable proof; assertion fails (no success without correlated registration+playable).
  * `wrong_room` — resolve/queue wrong room; room/server registration match fails.
  * `duplicate_join` — duplicate callback/resolve; assertion fails (one queued/connect per correlation).
  * `no_revoke_on_unlink` — unlink leaves token/view; assertion fails friends cleared/token rejected.
- Proof artifact contract per run JSON: run/build/generation/SHA, client/server journal paths+PIDs, account labels (no secrets), correlated event subset with timestamps, latency ms (SDK callback→resolve, resolve→queued, queued→connect, connect→server registered, registered→playable), room/server identity match, counts samples with `as_of_utc`/`freshness_ttl_ms`, failure reason, mutation/expected assertion/actual, human Discord UI observations separated.

### Risks, reliability, performance
Security: OAuth secret/refresh tokens at rest (server env/key, encryption, never log/return refresh; PKCE/auth-session binding; revoke on unlink; duplicate Discord link rejected; rate limits; join refs random/hashed/TTL/server checks; no password in presence; admission always server-side). Reliability: Discord absent/unlinked/revoked/rate-limited degrades to MiMITA friends/offline play; cold launch race (callbacks before Connect, early init, hold secret <=180 s, no disk/log); double counts/reconnect/multi-device (distinct identity predicate, lease upserts, server clock TTL); stale friendly list (TTL+events+revoke zero); token expiry mid-session (refresh callback/backend, fallback reauth); backend/coordinator outage (labeled cache, no false success). Performance: no per-frame network/SDK; 15 s heartbeat; coalesce presence/activity; relationship dirty flag; bounded events (no per-beat spam/friend lists); indexes on `(expires_at, identity)` and friendship user/status; background HTTP not blocking main thread (follow server-browser/api-client patterns). Privacy: never store Discord friend graph; only verified link id shared to authorized friends; private/invisible/disabled defaults; minimal data; account deletion cascade; unlink clears.

### Remaining decisions and genuine external blockers
Human/product decisions (defaults above allow implementation): global online count includes guests+menu clients vs authenticated playing only; default public/private share+join policy; Discord-only friend JOIN auto-approve vs host approval; invisible excluded from global (recommended yes); Discord provisional accounts for unlinked cold-join recipients (recommended defer; prompt linking). Secrets/schema/deployment requiring human/operator per AGENTS + website rules: provision Discord application `1587117401999278202` client secret in VPS `.env`, register redirect `http://127.0.0.1/callback` in Discord Developer Portal, configure Discord activity sharing/Join Game settings, approve/apply migration. Genuine proof blockers: no real client secret/two-account Discord credentials in repo; second-account visual Discord/Join Game + Windows cold launch command/OS association must be observed manually; production coordinator/website deploy and schema/secret changes not authorized by this planning activation; prior cold EXE rebuild issue (`World` symbols) may recur—check dev-loop status/postmortem first. Official docs caveats: verified account required; recipient must be connected/authorized to receive ActivityJoin callback; 180 s cold-launch window; SDK exposes only this app's game activity; verify actual C ABI behavior of 1.11.25943 against `discord-sdk-c.h` and docs, do not invent flags.

### Cold-agent first steps / do not retry
1. Read `AGENTS.md`, `docs/ROUTER.md`, `docs/specs/social/discord-integration.md`, `docs/specs/discord/rich-presence.md`, `docs/specs/website/website.md`, `docs/specs/gui/guiv2.md`, `docs/specs/networking/networking.md` R-NET-JOIN-NOTICE-01/event list, `website/server/friends.js`, `friends.test.js`, `session.js`, `src/social/discord-presence.cpp`, `discord-sdk-c.h`, queue code, `coordinator-server/server.js`, `docs/evidence/server-notice-join/summary.json`.
2. Run `agent-coord.py sync --agent <you>`, inspect brain/board, claim tasks in order, use edit leases, build note/request approval, root dev-loop only. This planning activation made no source/build changes.
3. Ask human for decisions/external setup blocking production; build local PGlite/mock tests first so source proceeds without secrets.
4. Do not retry: `last_seen_at` as gameplay presence; storing Discord friend graph in DB; client secret in client/repo or enabling Public Client; second join transport; treating build/SDK callback as runtime or human proof; logging tokens/refs; room passwords/private details in public presence; counting room `players`/session rows as global online; marking done without two-account runtime + human acceptance or explicit exemption.
5. Keep claims separated in issue/changelog: source inspection, build success, runtime proof, human acceptance. Preserve append-only issue history and unrelated edits/processes.

## Research finding (current_code)

### 2026-12-28T16:34:01.503Z — discord-play-together-research

Finding: `finding-6f0a3fcc9823` (observed)

Presence: src/social/discord-presence.cpp loads discord_partner_sdk.dll and uses unconnected desktop UpdateRichPresence/ClearRichPresence only; generic menu/singleplayer/multiplayer; config/discord-presence.json; no Connect/OAuth/party/secrets/launch command/join callback/relationships; evidence docs/evidence/discord/20261228-presence.json callback-only generation 1692 run 20261228_154839.

Data: {
  "collected_utc": "2026-12-28T16:34:01.291Z",
  "commit": "bccb7396211bafe5d7d2d402b34080d919594ff9",
  "dirty": false,
  "file_sha256": "b4972f65149c584c1938211ede27b40efd362a40c656517dbc213487abb4e063",
  "function": "tickDiscordPresence",
  "line": 144,
  "line_sha256": "6174a8797c2c8765e8ca7603db4d871097619f73b58e05798a9f0fc2065f2f1f",
  "line_text": "void tickDiscordPresence(bool playing, bool multiplayer) {",
  "path": "src/social/discord-presence.cpp"
}

## Research finding (current_code)

### 2026-12-28T16:34:02.715Z — discord-play-together-research

Finding: `finding-791968f6e277` (observed)

Join: shared queueServerJoin in src/gui/gui-main.cpp consumed by src/engine/engine-tick-state.cpp -> mpIceConnectStart; coordinator-server/server.js owns room/ICE/begin-join/full/version/capacity; server-ice.cpp host heartbeat reports players; proof events network.server.player.registered / network.client.join.queued / network.client.join.playable; docs/evidence/server-notice-join/summary.json and devscripts/server-notice-join-test.py prove K/click notice join.

Data: {
  "collected_utc": "2026-12-28T16:34:02.565Z",
  "commit": "bccb7396211bafe5d7d2d402b34080d919594ff9",
  "dirty": false,
  "file_sha256": "14fa6daa21b6272863b1a084b89777a3d89f1b9c13ca62673245de7a2e6978d7",
  "function": "queueServerJoin",
  "line": 960,
  "line_sha256": "837a9e18bfd6e3179d7e64fa7c72ee55b1e2ec54685b497d2e4a4369a38bca7c",
  "line_text": "bool queueServerJoin(const ServerJoinRequest& request)",
  "path": "src/gui/gui-main.cpp"
}

## Research finding (current_code)

### 2026-12-28T16:34:04.174Z — discord-play-together-research

Finding: `finding-b92030f6cfef` (observed)

Identity/friends/counts: website/server/server.js auth/link flows, session.js, friends.js accepted friendships+blocks and last_seen_at website_active (R-FRIEND-ACTIVITY-01 website only), migrations/009_social_features.sql; src/auth/auth-token.cpp stores session tokens in Credential Manager; no Discord OAuth/link, no in-game friends UI, no presence lease or global/friend gameplay count.

Data: {
  "collected_utc": "2026-12-28T16:34:03.928Z",
  "commit": "bccb7396211bafe5d7d2d402b34080d919594ff9",
  "dirty": false,
  "file_sha256": "5745b5569730d12e51aeac02e68e174d63ec8f0a695bb753675bca854ad4ed5c",
  "line": 16,
  "line_sha256": "91423c3b783649128c4b35f78ee1f4c9d2f822147f0fe3a6b139c2a3b9575d8a",
  "line_text": "COALESCE(u.last_seen_at > NOW() - INTERVAL '5 minutes', FALSE) AS website_active,",
  "path": "website/server/friends.js"
}

## Research finding (current_code)

### 2026-12-28T16:34:05.273Z — discord-play-together-research

Finding: `finding-eb14650694de` (observed)

Discord SDK C ABI already exposes Authorize/PKCE/UpdateToken/Connect/Refresh/Revoke, RegisterLaunchCommand, SetActivityJoinCallback, AcceptActivityInvite, activity party/secrets/platforms, relationships and user updated callbacks; current adapter loads only 12 presence symbols.

Data: {
  "collected_utc": "2026-12-28T16:34:05.129Z",
  "commit": "bccb7396211bafe5d7d2d402b34080d919594ff9",
  "dirty": false,
  "file_sha256": "70b26b89ce0d7708e63ed05f9900de0f1e419fcae940884c1e01c34d0ac076a2",
  "line": 2007,
  "line_sha256": "1e94cbe956358674c7dbc0ba9d3675c452694225ee0293b5db05a3eb03446090",
  "line_text": "void DISCORD_API Discord_Client_SetActivityJoinCallback(Discord_Client* self,",
  "path": "src/social/discord-sdk-c.h"
}

## Research finding (missing_capability)

### 2026-12-28T16:34:06.260Z — discord-play-together-research

Finding: `finding-ba1d79f62f76` (proposed)

Missing: (1) verified MiMITA-Discord account link/token vault/OAuth confidential exchange/unlink/refresh/revoke; (2) connected SDK lifecycle, callbacks before Connect, launch command, relationships, party/details/privacy/join secret, activity join/invite handling; (3) authoritative presence leases with TTL/dedupe/multi-device/reconnect/invisible semantics and global/friend counts; (4) server-side short-lived opaque join reference/resolve/revoke with admission checks; (5) in-game friends panel + main menu counts + link/privacy controls; (6) two-account and mutation proof harness.

## Research finding (external_reference)

### 2026-12-28T16:34:07.269Z — discord-play-together-research

Finding: `finding-1c243b71da84` (observed)

Official Discord Social SDK docs fetched 2026-12-28: account-linking-with-discord (default presence scopes openid sdk.social_layer_presence, desktop redirect http://127.0.0.1/callback, PKCE CreateAuthorizationCodeVerifier, Authorize, confidential server exchange, UpdateToken/Connect, 7-day token/refresh, invalid_grant recovery, revoke); managing-game-invites (party+join secret+supported platforms enable invites; RegisterLaunchCommand; 180 s cold-launch window; callbacks before Connect; AcceptActivityInvite; join request/reply); creating-a-unified-friends-list (GetRelationshipsByGroup OnlinePlayingGame/OnlineElsewhere/Offline, SetRelationshipGroupsUpdatedCallback/UserUpdated, only this app activity visible); setting-rich-presence (details/state/party/secrets/desktop platform; unconnected RPC presence has no auth).

## Research finding (alternative)

### 2026-12-28T16:34:08.486Z — discord-play-together-research

Finding: `finding-045393283835` (proposed)

Rejected: second join transport (breaks R-NET-JOIN-NOTICE-01/duplicate admission); coordinator-only identity/counts (no accounts/friends); website last_seen_at as gameplay presence (website-only contract); client-side client secret/Public Client (secret ship); display-name merging (spoof); storing Discord friend graph (privacy); raw room code/password in presence (leak/unrevocable); room players or session rows as global count (double-counts). Chosen: client SDK + website social backend (identity/links/presence/join refs) + existing coordinator/server admission + shared queueServerJoin.

## Research finding (interpretation)

### 2026-12-28T16:34:09.557Z — discord-play-together-research

Finding: `finding-a25dfd51ab94` (proposed)

Counts: online_players = distinct fresh non-invisible identity leases (user:<id>, guest:<server session>) at server NOW with TTL 45 s; mimita_friends_online = viewer accepted non-blocked friends with fresh visible lease; discord_friends_online = local SDK Friend relationships with status != Offline (Invisible/Unknown/Offline excluded); friends_playing_mimita = deduped union of MiMITA friends with state=playing and Discord friends with GameActivity, merged only via verified discord_account_links match. Heartbeat 15 s, leave immediate, expire 45 s, multiple devices/reconnects dedupe by identity; invisible/blocked/pending excluded. Existing infra proves only per-room host-reported players and website activity.

## Research finding (event)

### 2026-12-28T16:34:10.846Z — discord-play-together-research

Finding: `finding-52166f0a134f` (proposed)

New bounded events: social.discord.connection, social.discord.activity.applied, social.discord.link.*/unlink.completed, social.discord.join_ref.issued/rotated/revoked, social.discord.join.requested/result(+missed/stranded), social.discord.friends.updated, social.presence.session.*/heartbeat.failed/counts/visibility.changed/lease.expired. Success chain: join.result accepted -> network.client.join.queued(source discord_join|friend_join, join_request_id) -> network.client.connect.requested -> server network.server.player.registered -> client network.client.join.playable. Never log raw ref/token/secret/password/friend list/private hidden details. Existing discord.presence.* and network.* remain compatible.

Data: {
  "collected_utc": "2026-12-28T16:34:10.680Z",
  "commit": "bccb7396211bafe5d7d2d402b34080d919594ff9",
  "dirty": false,
  "file_sha256": "6507b4853597f280def1cba5c5eaa18afa5949778122ab695375d6ebad14d7f2",
  "line": 31,
  "line_sha256": "6de77610161682e971ae9d054f30771b1ba171df85a9786b3aac1be5972b5761",
  "line_text": "## Evidence contract",
  "path": "docs/specs/social/discord-integration.md"
}

## Research finding (implementation)

### 2026-12-28T16:34:11.939Z — discord-play-together-research

Finding: `finding-230dd40d0e2f` (proposed)

Tasks d93a-t1-spec, t2-backend-social (migration, OAuth/token vault, presence leases/counts, join refs, PGlite tests), t3-presence-client (heartbeat/state/privacy/counts), t4-sdk-connected (Authorize/Connect/relationships/activity/refresh/unlink), t5-join-reference-client (host ref rotate/revoke, SetActivityJoinCallback before Connect, cold launch pending secret, Discord join request flow, resolve -> queueServerJoin), t6-friends-ui (menu/counts/link/privacy/JOIN/degraded states), t7-harness-mutation, t8-live-proof-handoff. Full owners, data model, admission and proof details in appended issue suggestion parts 1-4.

## Research finding (test)

### 2026-12-28T16:34:13.094Z — discord-play-together-research

Finding: `finding-8a864f3c2e34` (proposed)

Proof requires two real Discord+MiMITA accounts actual UI observation + correlated journals for running/cold Join Game, in-game JOIN, friend/match/merge, privacy/invisible/disabled/revoked token, expired/revoked/unknown ref, full/incompatible/private/password/blocked, coordinator down, bad connection/blackout/reconnect, count join/leave/timeout/reconnect/multi-device/guest. Local PGlite/mock tests + devscripts/server-notice-join-test.py isolation pattern + new social-play-together-test.py; mutations: omit_join_callback, accept_expired_ref, skip_full_check, skip_version_check, double_count_reconnect, stale_lease_counts, leak_private_details, show_blocked_friend, omit_playable, wrong_room, duplicate_join, no_revoke_on_unlink.

Data: {
  "collected_utc": "2026-12-28T16:34:12.931Z",
  "commit": "bccb7396211bafe5d7d2d402b34080d919594ff9",
  "dirty": false,
  "file_sha256": "a241a4c23b5a3efb916bb2d1a81fd3ef8b4df73480612f326d7c108db97ec6cd",
  "line": 1,
  "line_sha256": "021fb596db81e6d02bf3d2586ee3981fe519f275c0ac9ca76bbcf2ebb4097d96",
  "line_text": "{",
  "path": "docs/evidence/server-notice-join/summary.json"
}

## Research finding (user_experience)

### 2026-12-28T16:34:13.727Z — discord-play-together-research

Finding: `finding-f28212c4572d` (proposed)

Player UI: main menu FRIENDS button + live ONLINE N players / N friends; new GUI_MENU_FRIENDS JSON layout with link/unlink, privacy/invisible toggles, sections Playing MiMITA/Online Discord/Online MiMITA/Offline, badges, JOIN buttons with disabled reasons, degraded Discord/sign-in states; in-game/Discord join progress/cancel/errors reuse NotificationSystem and PasswordPopup; click/Enter only, no text-input/key conflicts.

## Research finding (hypothesis)

### 2026-12-28T16:34:14.717Z — discord-play-together-research

Finding: `finding-8a1b4ebc74d8` (hypothesized)

Falsifiable: with TTL 45 s heartbeat 15 s distinct-identity aggregation, counts match authoritative query through join/leave/timeout/reconnect and never double-count devices; resolve->queue adds <50 ms selection latency and playable latency stays within healthy notice-join class; private/invisible/blocked paths leak zero hidden fields.

## Research finding (related_issue)

### 2026-12-28T16:34:15.693Z — discord-play-together-research

Finding: `finding-05172ae3a53d` (observed)

Parent issue-c658bdbc80f1 owns broader friends/game presence/release notifications and states authorized OAuth/Discord phase remains; issue-5d4d90ca6366 owns shared K/click join/notice path and R-NET-JOIN-NOTICE-01 reused here.

## Research finding (question)

### 2026-12-28T16:34:16.449Z — discord-play-together-research

Finding: `finding-6139b81d8268` (unknown)

Human/external: default guest/menu inclusion in global online count; default share/join policy; Discord-only friend auto-approve vs prompt; invisible exclusion; provisional-account fallback for unlinked cold-join recipients; operator must provision DISCORD_CLIENT_SECRET/SOCIAL_TOKEN_KEY, register redirect URI http://127.0.0.1/callback, approve/apply DB migration, and provide two-account Discord proof setup.

## Task linked

### 2026-12-28T16:34:28.113Z — discord-play-together-research

Task: d93a-t1-spec (step 0)

## Task linked

### 2026-12-28T16:34:29.012Z — discord-play-together-research

Task: d93a-t2-backend-social (step 0)

## Task linked

### 2026-12-28T16:34:30.038Z — discord-play-together-research

Task: d93a-t3-presence-client (step 0)

## Task linked

### 2026-12-28T16:34:30.943Z — discord-play-together-research

Task: d93a-t4-sdk-connected (step 0)

## Task linked

### 2026-12-28T16:34:31.911Z — discord-play-together-research

Task: d93a-t5-join-reference-client (step 0)

## Task linked

### 2026-12-28T16:34:32.884Z — discord-play-together-research

Task: d93a-t6-friends-ui (step 0)

## Task linked

### 2026-12-28T16:34:33.812Z — discord-play-together-research

Task: d93a-t7-harness-mutation (step 0)

## Task linked

### 2026-12-28T16:34:34.786Z — discord-play-together-research

Task: d93a-t8-live-proof-handoff (step 0)

## Research check

### 2026-12-28T16:34:47.495Z — discord-play-together-research

Checked 6 source finding(s): valid=6, stale=0, missing=0, moved=0.

## Research complete

### 2026-12-28T16:34:53.274Z — discord-play-together-research

Summary: Expanded into implementation-ready research/handoff: verified current SDK presence, auth/friends, shared K/click join and per-room count infrastructure; documented recommended client-SDK + website-social-backend + existing coordinator/server admission architecture, rejected alternatives, secure OAuth link/unlink/token provisioning, Discord/MiMITA identity merge, join-reference lifecycle/admission/running+cold join, authoritative presence leases/counts definitions (TTL 45s, 15s heartbeat, distinct identities), UI/events, 8 ordered tasks with dependencies, two-account proof/mutation matrix, risks and external blockers. Source inspection only; no build/runtime proof claimed; implementation and human acceptance remain open.

Structured findings: 15

## User context

### 2026-12-28T16:39:55.523Z — opencode

<!-- user-context:ctx-74028ff33699 -->
Context: `ctx-74028ff33699`
Source reference: `ses_d4289fb45ffew1lA0XRH2szakI:msg_2bd85d46700154z91AgWjGAGc5`

```text
Implement issue-d93a6284563b.

Research is complete. Read the full cold-agent issue and
follow its 8 ordered tasks and dependencies.

Start with d93a-t1-spec, then implement through d93a-t8-live-proof-handoff.

Reuse the existing Discord SDK integration, website identity
and friendship systems, and existing K/server-browser join queue.

Implement real live presence, online counts, Discord friends,
in-game joining and Discord Join Game.

Follow AGENTS.md and the root Dev Loop build authority.
Use approved builds and real runtime journals.

For every task, record evidence and specific failures.
Do not mark the issue solved from source inspection or build success.

Final acceptance requires two accounts proving Discord status,
Discord-to-MiMITA joining, in-game friend joining and accurate
online counts, including privacy and reconnect cases.

If secure credentials or external setup are needed, explain
exactly what I must configure without asking me to paste secrets.
Continue independent work while external setup is pending.
```

## Attempt

### 2026-12-28T16:54:12.079Z — impl-d93a628456

Source: build (build-request-2d22452e6187:requested)
Hypothesis: Implement Discord play-together social backend, client presence, connected SDK and friends UI (issue-d93a6284563b)
Result: unknown
Files: website/server/social.js,website/server/db.js,website/server/server.js,coordinator-server/server.js,src/social/social-client.cpp,src/social/social-client.h,src/social/discord-presence.cpp,src/gui/menus/friends-menu.cpp,src/gui/menus/friends-menu.h,src/gui/menus/main-menu.cpp,src/gui/menus/main-menu.h,src/gui/gui-main.cpp,src/gui/gui-main.h,src/engine/whole-game-entry.cpp,src/network/server-ice.cpp,config/gui/main-menu.json,config/gui/friends-menu.json,config/social.json
Build: build-request-2d22452e6187 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-28T16:54:33.286Z — opencode

<!-- user-context:ctx-8ecbb5561174 -->
Context: `ctx-8ecbb5561174`
Source reference: `ses_d426cc826ffeBi7XJ1S1g3vKlz:msg_2bd9339ba0012tafDX3J6VRXSi`

```text
You are a subagent spawned by another session.
Read-only build observer for C:\mimita-v9. Observe approved root dev-loop build request `build-request-2d22452e6187` (agent impl-d93a628456, issue-d93a6284563b) until terminal status (published or failed/rejected/superseded). Do not edit any files, do not trigger or approve builds, do not stop processes. Check `python devscripts/dev-loop.py --status --json`, `python devscripts/agent-coord.py --agent build-observer build status build-request-2d22452e6187 --json` if useful, and `.dev/build-timings/*.json` / build log as needed. Wait/poll with sleep inside your session until terminal (the build may take several minutes). Return concise: terminal status, build attempt id, published game generation/DLL path if any, cold EXE artifact if any, first up to 8 compile/link errors with file:line, postmortem path, build event path.
```

## Attempt

### 2026-12-28T17:10:37.730Z — impl-d93a628456

Source: build (build-request-6241ccc7cf0f:requested)
Hypothesis: Retry whole-game build after daemon termination; complete Discord play-together implementation (issue-d93a6284563b)
Result: unknown
Files: website/server/social.js,website/server/db.js,website/server/server.js,coordinator-server/server.js,src/social/social-client.cpp,src/social/social-client.h,src/social/discord-presence.cpp,src/social/discord-presence.h,src/gui/menus/friends-menu.cpp,src/gui/menus/friends-menu.h,src/gui/menus/main-menu.cpp,src/gui/menus/main-menu.h,src/gui/gui-main.cpp,src/gui/gui-main.h,src/engine/whole-game-entry.cpp,src/network/server-ice.cpp,src/terminal/debug-commands.cpp,config/gui/main-menu.json,config/gui/friends-menu.json,config/social.json
Build: build-request-6241ccc7cf0f generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-28T17:10:47.929Z — opencode

<!-- user-context:ctx-33a778c4f0da -->
Context: `ctx-33a778c4f0da`
Source reference: `ses_d425de56cffesofDN3u3jXjRkq:msg_2bda21abf001SiFGQGUZr80J2h`

```text
You are a subagent spawned by another session.
Read-only build observer for C:\mimita-v9. Observe approved root dev-loop build request `build-request-6241ccc7cf0f` (agent impl-d93a628456, issue-d93a6284563b) until terminal status. Do not edit/trigger/approve/stop anything. Check dev-loop status/events/build-timings as needed with short sleeps until terminal (likely several minutes). Return concise: terminal status, attempt id, published game generation/DLL path, first up to 10 compile/link errors with file:line, postmortem path, build event path, whether new files src/social/social-client.cpp, src/gui/menus/friends-menu.cpp, src/social/discord-presence.cpp compiled.
```

## Agent suggestion

### 2026-12-28T17:12:49.732Z — impl-d93a628456

## Implementation progress and build attempt 1 failure (2026-12-28, agent impl-d93a628456)

Implemented first vertical slice:
- Specs updated (t1): docs/specs/social/discord-integration.md, discord/rich-presence.md, website/website.md, gui/guiv2.md.
- Website backend (t2): migration 011_discord_social.sql (discord_account_links, social_guest_sessions, social_presence_sessions, social_join_references), website/server/social.js mounted /api/social (OAuth link/refresh/unlink encrypted token vault, guest token, heartbeat/leave leases 15s/45s, counts/friend presence, join ref issue/revoke/resolve/request, host verify), db.js migration 11, coordinator-server /api/coordinator/ice/verify-host. Focused tests website/server/social.test.js + friends.test.js pass 4/4. Full website npm test has unrelated pre-existing VIP/returnTo failures. Coordinator verify-host local contract evidence docs/evidence/social-play-together/coordinator_verify_host.json ok=true; baseline announce contract passes.
- Client (t3/t4/t5/t6 partial): src/social/social-client.cpp/h presence heartbeat, counts/friend cache, link/token bridge, join-ref rotation, join resolve/request -> queueServerJoin; src/social/discord-presence.cpp extended dynamic SDK connected adapter (authorize PKCE, UpdateToken/Connect, callbacks before Connect, launch command, relationships groups, party/details/privacy/join secret, invite/join callbacks, join request send); friends-menu.h/cpp + main-menu FRIENDS button/live counts + config/gui/friends-menu.json + config/social.json; hostedRoomSession iceHostSessionId; terminal `social joinref|joinfriend|link|unlink|refresh` debug surface. Local runtime harness devscripts/social-play-together-test.py added (not yet run).

Build attempt build-request-2d22452e6187 (`game-dll-20261228T165525459534Z-5bbe2e`) FAILED with zero compiler/linker diagnostics: worker externally terminated while compiling src/mapeditor/map-editor-commands.cpp, exit code 0x40010004, 8 compiled TUs / 13 pending, 779 skipped; host CPU mean ~98.6%, min free memory ~181 MB, max TU queue wait 530s, dev-loop daemon unresponsive and restarted (PID 18968 -> 24100). Postmortem .dev/build-timings/game-dll-20261228T165525459534Z-5bbe2e.json + .jsonl. Not a code failure; retried as build-request-6241ccc7cf0f after new build note for post-request edits (more events/join-request/test hook/backend any-host ref). Runtime proof and two-account live acceptance remain open.

## Agent suggestion

### 2026-12-28T17:16:29.908Z — impl-d93a628456

Post-build record for build-request-6241ccc7cf0f (generation 1695, attempt game-dll-20261228T171106708323Z-ad9092): published OK, 163.9s total (compile 120.5s, link 7.84s, 14 compiled / 786 skipped, 0 failed). All new TUs compiled and linked: social-client.cpp (37.4s), discord-presence.cpp (29.7s), friends-menu.cpp (21.9s), gui-main.cpp (39.3s), map-editor.cpp (64.0s), debug-commands.cpp (33.6s), whole-game-entry.cpp (32.4s). Postmortem largest measured cause from my change: editing src/gui/gui-main.h fanned out to 13 affected sources and compile dominates; map-editor.cpp was already invalidated (64s, not my file). Header fanout 13 for gui-main.h; suggestion for next build: avoid modifying gui-main.h (use an out-of-line enum/menu hook or new header) and reduce PCH fanout, but no further build required for this slice. Resource: mean CPU 86.6%, peak 100%, min free RAM 943 MB, per-TU wait up to 103s; jobs throttled 9->1->3->2. Post-build launch verifier later failed on unrelated dashboard JSONDecodeError; this is not a build failure. Runtime proof for generation 1695 is next.

## Attempt

### 2026-12-28T17:20:11.916Z — impl-d93a628456

Source: build (build-request-637b65dc64c5:requested)
Hypothesis: Final social-client correlation/mutation update for issue-d93a6284563b
Result: unknown
Files: src/social/social-client.cpp
Build: build-request-637b65dc64c5 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-28T17:27:11.320Z — impl-d93a628456

Source: proof (task-proof-44cd89d434dc)
Hypothesis: verify proof task-proof-44cd89d434dc for d93a-t3-presence-client
Result: pass
Build: game-dll-20261228T172017404694Z-70f318 generation=1697
Run: 20261228_172147
Evidence: logs/2026-12-28/20261228_172147/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-28T17:27:11.904Z — impl-d93a628456

Source: proof (task-proof-cfff65cf21ea)
Hypothesis: verify proof task-proof-cfff65cf21ea for d93a-t5-join-reference-client
Result: pass
Build: game-dll-20261228T172017404694Z-70f318 generation=1697
Run: 20261228_172405
Evidence: logs/2026-12-28/20261228_172405/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-28T17:27:12.495Z — impl-d93a628456

Source: proof (task-proof-f9ad8cd9c612)
Hypothesis: verify proof task-proof-f9ad8cd9c612 for d93a-t6-friends-ui
Result: pass
Build: game-dll-20261228T172017404694Z-70f318 generation=1697
Run: 20261228_172429
Evidence: logs/2026-12-28/20261228_172429/client-01/events.jsonl
Next: close the task with this proof

## Attempt

### 2026-12-28T17:27:13.361Z — impl-d93a628456

Source: proof (task-proof-a357a5eca713)
Hypothesis: verify proof task-proof-a357a5eca713 for d93a-t7-harness-mutation
Result: pass
Build: game-dll-20261228T172017404694Z-70f318 generation=1697
Run: 20261228_172458
Evidence: logs/2026-12-28/20261228_172458/client-01/events.jsonl
Next: close the task with this proof

## Agent suggestion

### 2026-12-28T17:27:40.340Z — impl-d93a628456

## Final implementation handoff (2026-12-28, agent impl-d93a628456)

### Claims separated by evidence type
- **Source implemented (observed)**: website social backend + migration 11 (`website/server/social.js`, `migrations/011_discord_social.sql`, `db.js`, `server.js`), coordinator host verify (`coordinator-server/server.js`), client social module (`src/social/social-client.cpp/.h`), connected Discord SDK adapter (`src/social/discord-presence.cpp/.h`), Friends menu + main-menu counts (`src/gui/menus/friends-menu.cpp/.h`, `main-menu.cpp`, `gui-main.*`, `config/gui/friends-menu.json`, `config/social.json`), whole-game social tick (`whole-game-entry.cpp`), host session id propagation (`server-ice.cpp`), debug terminal command (`debug-commands.cpp`), runtime harness (`devscripts/social-play-together-test.py`), specs updated (discord-integration, rich-presence, website, guiv2).
- **Build success**: generation 1697 published (`build/game/generation-1697/game-g1697.dll`, attempt `game-dll-20261228T172017404694Z-70f318`, code hash `fcd845777c9838cfe88567079e5bb047ba0dc3be0719da72c8a87329831999c7`) through approved root dev-loop request `build-request-637b65dc64c5`; zero compile/link errors. Earlier 1695 published (`...ad9092`). First attempt `...5bbe2e` failed externally (daemon termination, zero diagnostics; postmortem recorded). Generation 1697 postmortem: one changed TU (social-client) 12.3s, no dominant cause, mean CPU 55%, min free RAM 2997 MB. Separate dashboard normal-launch verifier failed with JSON parse (not a build failure).
- **Test evidence**: focused website tests `node --test server/social.test.js server/friends.test.js` -> 4 pass (`docs/evidence/social-play-together/website_social_tests.txt`); full website npm test still has unrelated pre-existing VIP/returnTo failures. Backend mutation runs (8) all failed expected assertions (`mutation_summary.json` + `mutation_*.json`): accept_expired_ref, skip_full_check, skip_version_check, double_count_reconnect, stale_lease_counts, leak_private_details, show_blocked_friend, no_revoke_on_unlink. Coordinator announce baseline + new verify-host contract ok (`coordinator_baseline.json`, `coordinator_verify_host.json`).
- **Runtime proof, pinned gen 1697, isolated real dev-loop clients (not production)**:
  - Guest presence/counts `runtime_guest_gen1697.json` (`ok=true`, run 20261228_172147): `social.presence.session.started` state playing, two heartbeats 15s apart, `social.presence.counts` online_players=1, as_of_utc/TTL present.
  - Discord-reference join `runtime_discord_join_gen1697.json` (`ok=true`): target server run 20261228_172358 room ULH79Q2, watcher 20261228_172405; correlated sj_3b0e546f544d659e56fc169c flows `social.discord.join.requested` -> `join.result accepted` -> `network.client.join.queued(source=discord_join)` -> `network.client.connect.requested` -> target `network.server.player.registered(room=ULH79Q2, player_id=2)` -> `network.client.join.playable` (1765ms selection-to-playable, spawn+first snapshot). Mock social backend used locally; no production Discord/website touched.
  - Friend-panel join `runtime_friend_join_gen1697.json` (`ok=true`): target 20261228_172423 room GQZRZ9L, watcher 20261228_172429; correlated sj_63dafb82e7cf872c433b884a source friend_join, server player_id 2, playable 1694ms.
  - Client mutations on gen1697: `mutation_client_drop_accepted_join.json` expected timeout + `social.discord.join.stranded`; `mutation_client_wrong_room.json` expected failure queued WRONGROOM then `network.client.join.failed reason=room_expired`. Both fail as intended. Filtered journal excerpts saved under `docs/evidence/social-play-together/journals/`; summary at `docs/evidence/social-play-together/summary.json`.
- **Changelog**: `docs/changelog/2026-12-28/20261228-discord-play-together-social-implementation.md` written and validated (`changelog.py --validate` passes; decision record included).
- **Tasks**: d93a-t1-spec (exempt spec), t3-presence-client, t5-join-reference-client, t6-friends-ui, t7-harness-mutation marked done with verified proofs/exemption. t2-backend-social, t4-sdk-connected, t8-live-proof-handoff remain OPEN pending the external/live proof below.

### What is still open / exact operator steps (do not paste secrets in chat)
1. **Website/coordinator external provisioning & deploy**:
   - Discord Developer Portal application `1587117401999278202`: register redirect URI `http://127.0.0.1/callback` and confirm Rich Presence / Join Game settings.
   - VPS website `.env`: add `DISCORD_CLIENT_SECRET` and `SOCIAL_TOKEN_KEY` (32+ random bytes; encryption key for token vault). Optionally set the same `MIMITA_COORDINATOR_INTERNAL_TOKEN` in coordinator env and website env so `/api/coordinator/ice/verify-host` requires the internal header (currently optional/empty means endpoint open to matching host id).
   - Human/operator approval required to apply migration `011_discord_social.sql` to production PostgreSQL and deploy website + coordinator (schema/secret changes outside standing routine website authorization). No production deploy was performed here.
2. **Live two-account proof (t8, human acceptance)**: with two real Discord accounts/friends and two real MiMITA accounts linked through live website: observe Discord profile "Playing MiMITA" with mode/map/party when permitted and generic/cleared when private/invisible/disabled; click Join Game with MiMITA running and cold (verify Windows launch command/`mimita://` association and 180s pending callback); verify in-game Friends panel link/unlink, Discord+MIMITA merge, Discord-only ask-to-join approval, privacy/blocks, expired/full/private/password/incompatible rejects, token refresh/revocation, counts through join/leave/timeout/reconnect, and bad connection/blackout. Correlate live SDK results with join result, server registration, client playable events and actual Discord UI screenshots/notes.
3. **Connected Discord SDK live verification (t4)**: compiled and code path present, but real Discord desktop OAuth authorize/connect/relationships/invite callback and token refresh against actual Discord services remain unproven; only unconnected SDK load and mock social backend were exercised in isolated runs. Confirm actual C ABI behavior on SDK 1.11.25943 (PKCE scopes, SetActivityJoinCallback before Connect, launch command, relationship groups) during the two-account proof.
4. **Minor polish/verification**: Discord password_required rejection currently shows a message (in-game friend path opens existing PasswordPopup); visual Friends layout at 1280x720/1920x1080 not screenshot-verified; full repository website suite has unrelated pre-existing VIP/returnTo failures; a build-friction record for the first failed/terminated 12-minute build was observed in shared tree (existing build-friction issues) and not duplicated here.

No secrets were committed or printed. Unrelated working-tree edits and other agents' running processes were preserved. Do not mark issue closed until live two-account proof and human acceptance are recorded or explicitly exempted.

## User context

### 2026-12-28T17:52:31.398Z — opencode

<!-- user-context:ctx-ab9e61114807 -->
Context: `ctx-ab9e61114807`
Source reference: `ses_d4289fb45ffew1lA0XRH2szakI:msg_2bdc84f6a001ivS3bGi8gehE96`

```text
Continue issue-d93a6284563b with live integration and
deployment verification.

Read the issue, changelog and existing runtime evidence.

1. Verify the current implementation and remaining blockers.
2. Prepare secure Discord OAuth configuration.
3. Verify the redirect URI matches the implemented flow.
4. Identify required VPS environment variables without
   exposing any secrets.
5. Prepare database backup and migration plan.
6. Coordinate authorized deployment of website and coordinator.
7. Test with two real Discord and MiMITA accounts.
8. Prove Discord status, Join Game, in-game friend joining,
   online counts, privacy and reconnect behavior.
9. Record matching events.jsonl evidence and actual results.

Do all independent work first. Tell me exactly when I need
to log in, configure something in Discord, or approve deployment.

Keep the issue open until live acceptance passes.
```

## Agent suggestion

### 2026-12-28T17:59:51.620Z — impl-d93a628456-live

## Live integration audit and deployment preparation (2026-12-28, agent impl-d93a628456-live)

Independent work completed; no production writes/secrets/migration/deploy performed. Source commit pushed: `245647cd8e49db1e44400b82e139412e229ef108` on `codex/creative-studio`. Handoff with exact commands/rollback: `docs/handoffs/2026-12-28-discord-social-live-deployment.md`.

Verified blockers (read-only VPS audit):
- Active release `/root/mimita-site-live/current` -> `releases/ebcdf102...`; API base is separated privacy bootstrap from `f94b5636` with frontend overlay. Live API has no `/api/social` (404), no `friends.js`, no `migrations/` directory.
- Production `schema_migrations` = 1,5,6,7,8 only. Missing 9/10/11; live DB lacks `friendships`, `blocks`, `users.last_seen_at`, `release_notification_preferences`, all `social_*`/`discord_account_links` tables. DB size 238 MB; `site_banners` exists; `friendships`/`blocks` NULL.
- Live website env `/root/mimita-site-live/current/website/.env` -> `/root/mimita-site/website/.env`: `DISCORD_CLIENT_ID`, `DISCORD_CLIENT_SECRET`, `SOCIAL_TOKEN_KEY`, `MIMITA_COORDINATOR_INTERNAL_TOKEN`, `MIMITA_COORDINATOR_INTERNAL_URL` all MISSING; DB/SESSION/APP_ORIGIN present.
- Coordinator `/root/mimita-coordinator/coordinator-server/server.js` service online but live file hash `8872e192...` differs from new `coordinator-server/server.js`; coordinator env `/root/mimita-coordinator/env.sh` missing `MIMITA_COORDINATOR_INTERNAL_TOKEN`; server.js untracked in coordinator repo (backup required).
- Disk free 5,380,866,048 bytes vs 5 GiB floor 5,368,709,120 (only ~11.3 MiB margin). Consumed staging archives in `/root/mimita-site-live/incoming` (~84 MiB incl ebcdf 73 MiB) and superseded releases 75b7 (~92 MiB unique)/abcc (~90 MiB unique) identified for cleanup with approval; preserve current ebcdf, initial 55d63, verified backups, legacy checkout, env/articles/avatars.
- Verified OAuth redirect URI in code = `http://127.0.0.1/callback` (desktop SDK default in discord-presence.cpp and fallback in social.js); official Discord docs require registering it for app 1587117401999278202.
- Local PGlite dry run of migrations 009,010,011 sequentially passed and created required tables/columns.

Required human actions before deployment/live test (secrets never pasted in chat):
1. Discord Developer Portal login: OAuth2 Redirects add `http://127.0.0.1/callback`; confirm confidential client (Public Client off) + Social SDK/Rich Presence/Join Game desktop enabled; copy Client Secret to VPS website env only.
2. Set website env `/root/mimita-site/website/.env`: `DISCORD_CLIENT_ID=1587117401999278202` (optional, code default), `DISCORD_CLIENT_SECRET`, `SOCIAL_TOKEN_KEY` (32+ random bytes), `MIMITA_COORDINATOR_INTERNAL_URL=http://127.0.0.1:3001`, `MIMITA_COORDINATOR_INTERNAL_TOKEN`. Set same token in `/root/mimita-coordinator/env.sh`.
3. Approve disk cleanup (consumed staging archives + superseded releases 75b7/abcc) to regain >5 GiB headroom + staging/backup room.
4. Approve fresh verified DB backup (`backup-database.mjs` to `/root/mimita-db-verified-backups`, preserve all existing backups), additive migrations 009/010/011 in one transaction, website API release deployment (current API + migrations, preserve live dist/node_modules via hardlink, symlink switch + `pm2 restart mimita-api`, verification + rollback), and coordinator server deployment (`pm2 restart mimita-coordinator`, backup untracked server.js first).
5. Provide/confirm two real Discord accounts (two desktop clients/sessions) and two MiMITA accounts for live proof (status, Discord Join Game running+cold, in-game friend join, counts/privacy/reconnect) after deployment.

Issue remains open until live deployment and two-account acceptance pass.

## User context

### 2026-12-28T18:36:19.797Z — opencode

<!-- user-context:ctx-f91050fa36b3 -->
Context: `ctx-f91050fa36b3`
Source reference: `ses_d4289fb45ffew1lA0XRH2szakI:msg_2bdf069c5001lDiV2KSkL2809q`

```text
Continue issue-d93a6284563b through production deployment and live verification.

Your goal is to finish everything you are authorized to finish.
Work independently until a genuine external blocker requires me.

READ FIRST
- AGENTS.md
- docs/ROUTER.md
- docs/handoffs/2026-12-28-discord-social-live-deployment.md
- The full issue and latest coordination state
- Existing implementation and evidence for issue-d93a6284563b

CURRENT STATE

The local social implementation was built and tested on generation 1697.

Discord setup has progressed since the handoff
- OAuth redirect http://127.0.0.1/callback was saved and verified.
- Public Client is disabled.
- I entered DISCORD_CLIENT_SECRET directly into the VPS .env.
- Website and coordinator environment variables were configured.
- SOCIAL_TOKEN_KEY was generated securely.
- MIMITA_COORDINATOR_INTERNAL_TOKEN matches on both services.
- MIMITA_COORDINATOR_INTERNAL_URL is configured.
- Environment backups exist at
  /root/mimita-social-env-backup-w64hfpeu
- Both environment files have permissions 600.

Verify configuration by checking presence and equality without
printing secrets. Never expose credentials in chat, logs or Git.

PHASE 1 — RECHECK PRODUCTION

Perform fresh read-only checks of
- Current deployed website API SHA and active release
- Current coordinator version
- Available disk space and minimum disk threshold
- Database migration history and actual schema
- Environment variable presence
- Existing backup and rollback options
- Whether pushed commit 245647cd8e49db1e44400b82e139412e229ef108
  is still the correct release candidate

The old audit found migrations 009, 010 and 011 missing.
Verify this again before acting.

PHASE 2 — PREPARE DEPLOYMENT

Prepare the safest deployment plan.

The new website API includes more than Discord routes. Review
all differences between the live API and the proposed release.

Preserve
- Existing production frontend
- Environment files
- Database contents
- Articles and avatars
- Existing backups
- Active release
- Required rollback release
- Unrelated services

Check disk cleanup candidates individually. Never delete active,
referenced or unverified files.

Prepare a verified database backup and rollback procedure.
Check migration compatibility and transactional behavior.

Run available local validation and migration rehearsals.
Verify the website and coordinator use matching internal tokens.

PHASE 3 — PRODUCTION

For destructive cleanup, production migrations, deployment and
service restarts, obtain explicit approval for the exact scope
if it has not already been granted.

Bundle the necessary approval into one concise request.

After approval, execute the approved sequence without asking
again for every individual step.

- Create and verify a fresh database backup.
- Apply required migrations 009, 010 and 011 safely.
- Stage and validate the website API release.
- Preserve the live frontend and runtime dependencies.
- Activate the release with a tested rollback path.
- Back up the existing coordinator server.js.
- Deploy the matching coordinator.
- Restart only the required services.
- Verify health, API routes, database schema and coordinator
  host verification.
- Roll back the affected component if validation fails.

Do not publish secrets or change unrelated services.

PHASE 4 — LIVE PROOF

Use actual Discord and MiMITA accounts where available.

Prove
1. Playing MiMITA appears on Discord.
2. Discord Join Game works with MiMITA already running.
3. Discord Join Game works from a cold launch.
4. In-game friends JOIN reaches the correct playable server.
5. Discord friends and MiMITA friends display correctly.
6. Online player and friend counts update and expire correctly.
7. Private, full, blocked, incompatible and expired sessions
   are handled safely.
8. Disconnect and reconnect recover correctly.
9. Link, unlink and revoked authorization behave correctly.

Correlate client/server events.jsonl journals with join requests,
actual server registration and playable state.

Use the root Dev Loop and approved build process for any needed
game changes. Follow AGENTS.md.

If two real accounts or manual Discord interaction are required,
finish every independent check first, then tell me the exact
actions I need to perform.

PHASE 5 — FINISH

Persist evidence, deployment identities, migration results,
backup paths, rollback instructions and remaining blockers.

Update the issue and handoff. Write and validate the required
changelog.

Keep the issue open until real end-to-end acceptance passes.

Do not stop just because one command fails. Diagnose the
failure, use a safe authorized recovery and continue independent
work.

Final report
- What is deployed
- What was actually verified
- What remains unverified
- Any rollback or recovery performed
- Exact actions needed from me
```

## Agent discussion and suggestions

### 2026-12-28T18:39:02.925Z — impl-d93a628456-prod

Message: `msg-5fe208c39fbd` (question)

Subject: (no subject)

I am preparing a production website API release for issue-d93a6284563b (new website/server/social.js, migrations 009-011, coordinator verify-host). I see your scoped backend release for issue-99d779b91335 based on ebcdf102 (gameAnalytics.js) is in progress. Is your activation committed/in progress, and can you tell me when it completes so I can prepare mine on top of the active release without overwriting your change? I will not touch /root/mimita-site-live/current until we agree order.

## Agent suggestion

### 2026-12-28T18:41:31.304Z — impl-d93a628456-prod

Fresh production recheck (agent impl-d93a628456-prod, 2026-12-28 18:38-18:44 UTC):
- Active release now 9a468def1f2fad3f3eb7df066b4c95812ebc0a04 (previous ebcdf...) after crash-post backend release. Schema still migrations 1,5,6,7,8; social/friends/release tables absent. Disk free 5,377,519,616 bytes (~8.8 MiB above 5 GiB floor). Cleanup candidates verified safe: superseded releases 75b7... (92 MiB unique), abcc... (90 MiB unique), old incoming archives 68a.../76e... (~9 MiB) = ~191 MiB; preserve active 9a468de, previous ebcdf, 55d63, backups, legacy, env, articles, avatars.
- Environment config verified without printing values: website env mode 600 has DISCORD_CLIENT_ID (matches 1587117401999278202), DISCORD_CLIENT_SECRET len32, SOCIAL_TOKEN_KEY len64, MIMITA_COORDINATOR_INTERNAL_TOKEN len64, MIMITA_COORDINATOR_INTERNAL_URL exact http://127.0.0.1:3001; coordinator env mode 600 has export MIMITA_COORDINATOR_INTERNAL_TOKEN len64; equality true after stripping export. Env backups at /root/mimita-social-env-backup-w64hfpeu.
- Found blocker before deploy: coordinator env.sh line uses `export MIMITA_COORDINATOR_INTERNAL_TOKEN=...` and server.js did not load it. Fixed local coordinator env loader to support optional export prefix and pushed commit a26f4734f642ea0a4683a575924f03b46090ee9e (candidate includes 9a468de crash fix, 245647 social, coordinator fix). Live coordinator still old until deploy.
- Prebuilt payload .dev/social-release/social-backend-a26f4734....tar.gz (60 entries, archive sha de3f3dda...); coordinator sha e0bb2759...; node --check all server js; focused website tests 4/4; PGlite migration 009/010/011 rehearsal passed.
- Awaiting single bundled human approval for: cleanup superseded releases 75b7/abcc + incoming 68a/76e (~191 MiB), fresh verified backup, migrations 009/010/011, stage/activate website release a26f4734 (preserve live dist/node_modules/env), backup+deploy coordinator and restart only mimita-api/mimita-coordinator, verify health/routes/verify-host, then live two-account proof. Handoff updated docs/handoffs/2026-12-28-discord-social-live-deployment.md.

## Agent suggestion

### 2026-12-28T18:47:32.986Z — impl-d93a628456-prod

Deployment progress 18:47 UTC: cleanup freed ~207 MiB; fresh verified backup created (mimita-2026-12-28T18-44-10-629Z-de0dd5c1-2759-4c29-8dcf-a4eafbc223db.dump, 8,265,182 bytes, sha256 a9e6c0ce..., 443 entries, PGDMP + pg_restore list ok); migrations 009/010/011 applied successfully (schema_migrations 1,5,6,7,8,9,10,11; tables friendships/blocks/release_notification_preferences/discord_account_links/social_* + users.last_seen_at verified); website API release a26f4734... activated and verified (PM2 cwd new release, health 200, /api/social/counts 200 JSON, /api/friends 401, public site 200, home 200). First activation attempt rolled back safely because readiness script used urllib against Cloudflare which got 403 (not API fault); corrected to curl public checks and activated successfully. Coordinator deploy attempt failed: new server.js requires ./turn-policy which is absent from live coordinator-server dir (live dir had only old server.js + backup); rolled back coordinator to backup server.js 8872e... and verified online/list ok. Next: deploy committed coordinator-server/turn-policy.js, turn-policy.json with new server.js and verify; then live verification.

## Agent suggestion

### 2026-12-28T18:52:16.696Z — impl-d93a628456-prod

Production deployment executed under user-approved six-step scope (2026-12-28 18:44-18:52 UTC):
- Cleanup removed superseded releases 75b7.../abcc... and old staging 68a.../76e..., free 5,377,380,352 -> 5,584,220,160 bytes; preserved active/previous/rollback releases, backups, legacy, env/articles/avatars.
- Fresh verified backup mimita-2026-12-28T18-44-10-629Z-de0dd5c1-2759-4c29-8dcf-a4eafbc223db.dump (8,265,182 bytes, sha256 a9e6c0ce..., 443 entries, PGDMP, pg_restore list ok, 6 backups preserved).
- Migrations 009/010/011 applied transactionally; schema_migrations 1,5,6,7,8,9,10,11; tables friendships/blocks/release_notification_preferences/discord_account_links/social_* and users.last_seen_at verified.
- Website active release ea854e27054554b38f7821381ea3b74dba165c09 (source commit ea854e27, archive sha 081491f0...), hard-linked runtime preserving dist/node_modules/env symlink/articles. Fixed live guest CSRF issue during deployment (guest bootstrap exemption in commit ea854e27). Verified PM2 cwd, health 200, /api/social/counts 200, /api/friends 401, /api/social/guest 200, public home 200, invalid signin 401. First a26f activation auto-rolled back due readiness script Python urllib blocked by Cloudflare 403; corrected curl check and activated.
- Coordinator server.js e0bb2759... deployed after backing up old 8872e192... to server.js.pre-social-a26f4734; added turn-policy.js and runtime turn-policy.json enabled true to preserve live TURN credential behavior. First attempt failed missing ./turn-policy and was rolled back before successful deploy. Verified online, list 200, verify-host 403 missing/wrong token and 200 room-not-found with internal token, TURN credentials ok true.
- Live verification: production API count lifecycle 0->1 heartbeat, leave 0, heartbeat 1 then TTL expiry 45s ->0 after 46s; live client generation 1697 run 20261228_185100 against https://mimita.fun logged social.presence.session.started guest playing, social.presence.counts online_players 1, network.client.join.playable; public counts baseline 0 -> during 1. Evidence persisted docs/evidence/social-play-together/{deployment_summary.json,live_deployment_api_guest_counts.json,live_client_production_guest.json,journals/live_client_production_guest.jsonl}. Changelog docs/changelog/2026-12-28/20261228-discord-social-production-deployment.md written/validated.
- Remaining blocker: two real Discord accounts (two desktop sessions/clients) + two MiMITA accounts for live Discord profile/Join Game running+cold/in-game friends/ask-to-join/link-unlink/revocation/privacy/full/blocked/incompatible/expired/reconnect. Issue stays open.

## Attempt

### 2026-12-28T18:52:23.061Z — impl-d93a628456-prod

Source: proof (task-proof-e3aa7d21599f)
Hypothesis: verify proof task-proof-e3aa7d21599f for d93a-t2-backend-social
Result: pass
Build: game-dll-20261228T172017404694Z-70f318 generation=1697
Run: 20261228_185100
Evidence: logs/2026-12-28/20261228_185100/client-01/events.jsonl
Next: close the task with this proof

## User context

### 2026-12-28T18:53:40.715Z — opencode

<!-- user-context:ctx-e89931b24122 -->
Context: `ctx-e89931b24122`
Source reference: `ses_d4289fb45ffew1lA0XRH2szakI:msg_2be004bda0017Ujmc3MS0GYdDC`

```text
Production deployment is complete.

Prepare the pinned visible MiMITA clients for the
two-account live Discord acceptance test.

Do everything you can automatically. Guide me through
the Discord and MiMITA login steps that require me.

Verify each player-visible behavior and record the
matching events.jsonl evidence.

Keep issue-d93a6284563b open until the live tests pass.
```

## User context

### 2026-12-30T19:02:26.990Z — social-integration-plan

<!-- user-context:ctx-bf59c405bbac -->
Context: `ctx-bf59c405bbac`
Source reference: `codex-01a2c852-cbf0-7c01-90ad-d3c59a35dcf6:user-1`

```text
how is like our socialness and discord intergration and content integration etc working

mimita posts a short = discord notifacirton?
short to tiktok/insta/uouutbe = discord ping?
mimtia posts a stream = ping?
we can expand it to have other  craetors get pings too? 

Ingame, 
mimita on = i ahve status of mimtia plauing in some mode
freinds in discord can click "join" and its 
if u have mimita opens mimita and joins that room
if u dont it leads to downlaod page?

mimtia friedns themselves like
alice on mimita in tdm mode 
bob turns on  mimita 
alice gets notif or sees main menu like there ar 2 ppl total online
alice and bob
and if both friedns then u can just message direct and its like 
messages are sent thru server to server?
like peer to peer?
or mimita servr stores them?
both ppl can have copies of the messages to have like histroy but should say liek this isnt backced up or cloud preserverd an stuff 

and 
total new perrson 
auto updater works too

nwe person goes to mimita.fun 
downlaods
gets 1 installer
just spam "ok" on all the queestions
puts a drsktopshortcut
probably disable start on startup? laeve an option if the want it

mmiita startup = check for udates
default = check unstable branch
ez settings change to switch to stable relese cehcking only 

if latest = u are on latest updaet of (buidl name/id)
if not latest = u are (buidls) behind
new update will autoo install in 15 sec Or if u press this button
or if u press X/no/dont then it wont do it  and u can disable auto updats in the settings 

auto update = 
ideally the .exe not closing 

its like

user profile/program files? or x86? or app data or local idk?/mimita/core (has like reused things like  so u arent just re downloading exe over and over)

or

then /versions/old , one ur on right now
not clled old its the previous build number
new = new buidl nubmer 
installs it from github in background
and then 
is it an installer as well?
we'd put a .exe installer on github and then it just auto runs ? the mimtia .exe auto runs the installer exe adn then it auto closes and opesn?
or would benefit from having mimtialauncher again?
if we have that then it would maek it so u can launch mimita.exe

or even the dev loop dahsboard thats 

i think taht would be cooler bc thats what i use 
just needs to be prettier  but it would be cool 

or idk

lets plan this out  can u inspect code and see if this is what its like now and can do this  whatts missing
```

## Agent suggestion

### 2026-12-30T19:04:01.315Z — social-integration-plan

Context ctx-bf59c405bbac: Review existing presence and join proof with two real accounts, including cold launch and download fallback. Proposed friend DMs should reuse website messages with authenticated server mediation; decide retention and local caching explicitly. In-game messaging is not established by current website endpoints. Treat this as a proposal pending design review.
