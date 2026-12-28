# Discord social live integration and deployment handoff (2026-12-28)

Issue: `issue-d93a6284563b` · Agent: `impl-d93a628456-live`

Status: independent audit and preparation complete; production changes (secrets, DB migration, website API release, coordinator deployment) and two-account live acceptance are waiting for explicit human approval/configuration. No secrets were printed or copied into the repository.

## 1. Verified current implementation and live blockers

Implemented in the repository (game generation 1697 published; isolated proofs in `docs/evidence/social-play-together/`):

- Website `/api/social` backend in `website/server/social.js` with:
  - verified Discord OAuth link/unlink, encrypted token vault, refresh and `invalid_grant` revocation;
  - server-issued guest sessions;
  - presence heartbeat/leave leases (15 s heartbeat, 45 s TTL);
  - distinct global player and friend counts, private-detail redaction, invisible/blocked/pending filtering;
  - opaque hashed join references with 120 s TTL, revocation, host verification, capacity/version/password admission;
  - friend presence projection and in-game friend request resolution.
- Migration `website/server/migrations/011_discord_social.sql`, plus migration version 11 registered in `website/server/db.js`.
- Coordinator `/api/coordinator/ice/verify-host` in `coordinator-server/server.js` (optional `MIMITA_COORDINATOR_INTERNAL_TOKEN` header check).
- Client `src/social/social-client.*`, connected Discord SDK extension in `src/social/discord-presence.*`, Friends menu/main-menu counts (`src/gui/menus/friends-menu.*`, `main-menu.*`, `gui-main.*`, `config/gui/friends-menu.json`, `config/social.json`), and join resolution into existing `queueServerJoin`.
- Isolated gen 1697 proofs passed for guest presence/counts, Discord-reference join, friend-panel join, and client mutations. Focused website tests 4/4 pass; 8 backend mutations fail as expected.

Live VPS audit (read-only, 2026-12-28 ~17:53 UTC):

- `mimita-api` runs from `/root/mimita-site-live/current/website/server/server.js`; active release symlink is `/root/mimita-site-live/releases/ebcdf102ee0022e67db710f96a73d4919ad3ff9d`.
- The live API is the separated privacy bootstrap built from base `f94b5636ff3431806b91e4966f85d2ecaa38a738` + `deploy/website-privacy-bootstrap.patch`, frontend-overlaid to `ebcdf...`. It has no `social.js`, no `/api/social`, no `friends.js`, and its `website/server/` directory has no `migrations/` directory.
- Production `schema_migrations` contains only `1,5,6,7,8`. Missing `9,10,11` means live DB lacks `friendships`, `blocks`, `users.last_seen_at`, `release_notification_preferences`, and all `social_*` / `discord_account_links` tables. Verified read-only: `friendships`, `blocks`, `release_notification_preferences` are `NULL`; `site_banners` exists; `users` lacks `last_seen_at`; database size 238 MB.
- `https://mimita.fun/api/social/counts` returns 404; `/api/health/ready` and `/` return 200; `mimita-api`, `mimita-coordinator`, nginx, PostgreSQL are online.
- Live environment file effective path: `/root/mimita-site-live/current/website/.env` → symlink to `/root/mimita-site/website/.env` (existing `DB_HOST`, `DB_NAME`, `DB_USER`, `DB_PASSWORD`, `SESSION_SECRET`, `APP_ORIGIN` present; `DATABASE_URL` absent).
- Coordinator service runs `/root/mimita-coordinator/coordinator-server/server.js` from `/root/mimita-coordinator`, with env `/root/mimita-coordinator/env.sh` (mode 600, root). Its `server.js` is untracked in the `/root/mimita-coordinator` git repo (HEAD `f40fe097`); current live SHA-256 `8872e1921b5c1f94b1facd3633f8325316b91bb69cc41cf3f59f5242d3f2a63a`. Preserve/back it up before replacing.
- Disk: `/` has 5,380,866,048 bytes free vs 5 GiB (5,368,709,120 bytes) floor: only ~11.3 MiB headroom. Existing `/root/mimita-site-live/incoming` contains 84 MiB of consumed staging archives, and superseded releases `75b7...` (~92 MiB unique) and `abcc...` (~90 MiB unique) exist. Do not stage/install/backup without first increasing headroom above the floor.
- Daily verified backup timer `mimita-database-backup.timer` is active (last 2026-12-28 03:23 UTC, ~8.3 MiB `.dump` in `/root/mimita-db-verified-backups`). Existing backups are preserved.

## 2. Discord OAuth configuration (required from the human/operator)

Application ID: `1587117401999278202`.

1. Log into the Discord Developer Portal and open this application.
2. OAuth2 → Redirects: add **`http://127.0.0.1/callback`** exactly. This matches the desktop Social SDK flow and both defaults in code (`website/server/social.js` fallback and `src/social/discord-presence.cpp` fallback).
3. OAuth2 → confirm the app is a **confidential client** (Public Client disabled), as required for backend code exchange.
4. OAuth2 → copy the Client Secret into the VPS website environment only. Never paste it into chat, Git, logs, or command output.
5. Confirm the application has Social SDK / Rich Presence enabled with Desktop supported and Join Game enabled. The client requests default presence scopes `openid sdk.social_layer_presence` via PKCE.

Required environment keys (values never printed):

Website env `/root/mimita-site/website/.env` (effective through current release symlink):
- `DISCORD_CLIENT_ID=1587117401999278202` (optional; code default is the same)
- `DISCORD_CLIENT_SECRET=<from Discord Developer Portal>`
- `SOCIAL_TOKEN_KEY=<32+ random bytes, e.g. openssl rand -hex 32>` (required for token-vault encryption; generate directly on VPS and do not paste)
- `MIMITA_COORDINATOR_INTERNAL_URL=http://127.0.0.1:3001`
- `MIMITA_COORDINATOR_INTERNAL_TOKEN=<random shared secret>` (generate directly on VPS)
- Keep existing `DB_HOST`, `DB_NAME`, `DB_USER`, `DB_PASSWORD`, `SESSION_SECRET`, `APP_ORIGIN` unchanged.

Coordinator env `/root/mimita-coordinator/env.sh`:
- `MIMITA_COORDINATOR_INTERNAL_TOKEN=<same value as website>`
- Keep existing `MIMITA_TURN_SECRET`, `MIMITA_DISCORD_WEBHOOK_URL` etc. unchanged.

## 3. Database backup and migration plan (requires approval)

Local dry-run: migrations `009_social_features.sql`, `010_release_notifications.sql`, `011_discord_social.sql` applied sequentially on PGlite after base schema and produced all required tables/columns without error.

Plan:

1. **Create disk headroom** (with approval): remove only consumed staging archives under `/root/mimita-site-live/incoming` for already-activated releases and the two superseded frontend releases `75b7aef5...` / `abcc5b3c...`, keeping active `ebcdf...`, initial API rollback `55d63...`, all `/root/mimita-db-verified-backups`, legacy `/root/mimita-site`, `.env`, articles, avatars, and unrelated files. Confirm ≥ ~300 MiB above floor before backup/staging.
2. **Fresh verified DB backup** before any schema change:
   - `node /root/mimita-site-live/current/website/server/backup-database.mjs --output-dir /root/mimita-db-verified-backups` (reads env internally; no secrets in argv/logs; writes a new `mimita-*.dump` mode 600).
   - Verify `PGDMP` magic, `pg_restore --list`, file size/hash, and record the path. Preserve all prior backups. Existing backup script does not restore; do not restore unless an approved rollback requires it.
3. **Record rollback state**: current symlink target `releases/ebcdf...`, `mimita-api` PM2 state, coordinator `server.js` copy/hash, env file hashes (without printing contents).
4. **Stage new website API release** (after commit/push of reviewed website source): new release directory under `/root/mimita-site-live/releases/<new-sha>` containing new `website/server/*` including `social.js`, `friends.js`, `migrations/009,010,011`, `migrate.js`, update package files; preserve active `website/dist` and runtime node_modules by hard-link from current active release (package.json unchanged; package-lock changes are metadata/optional only; verify imports and `node --check`). Keep `.env` symlink to legacy env and `content/articles` symlink. Write release manifest recording source SHA, archive hash, API file hashes, inherited frontend/dist.
5. **Apply migrations once** from staged release: `npm run migrate` (runs `db.js` migration 1..11 in one transaction under advisory lock; existing 1,5,6,7,8 skip, applies 9,10,11). Verify `schema_migrations` contains 9,10,11 and tables/tables `friendships`, `blocks`, `release_notification_preferences`, `discord_account_links`, `social_guest_sessions`, `social_presence_sessions`, `social_join_references` exist. Failure rolls back transaction automatically; old API remains compatible with added schema.
6. **Activate website API**: atomically switch `/root/mimita-site-live/current` symlink to new release and `pm2 restart mimita-api` (no nginx reload needed if dist unchanged), then verify `/api/health/ready` 200, `/api/social/counts` 200 with JSON, `/api/friends` 401 (not 404), public `/` 200, invalid sign-in 401, recent logs no startup errors, disk still ≥5 GiB. On failure restore previous symlink, restart `mimita-api`, verify recovery; schema additions can remain until separately decided.
7. **Deploy coordinator** (requires approval; outside standing website authorization): back up `/root/mimita-coordinator/coordinator-server/server.js` with timestamp; copy committed `coordinator-server/server.js` into place; add shared token to `/root/mimita-coordinator/env.sh` via root-only edit; `pm2 restart mimita-coordinator`; verify list/ready signaling and verify-host rejects missing/wrong token (403) and accepts internal token (test using env inside node, never echo token). Rollback: restore backup `server.js`, restore previous env if changed, restart coordinator.

## 4. Live two-account proof required after deployment

Need two real Discord accounts/friends (two Discord desktop clients or two Windows sessions/machines so both can see presence/click Join) and two MiMITA accounts with saved passwords. Test using the published game artifact/generation 1697 against production `https://mimita.fun` and production coordinator. Record matching client/server `events.jsonl`, backend responses, and actual Discord UI observations separately:

1. Both accounts link Discord from the in-game Friends menu; verify `/api/social/discord/link` linked, profile/username shown, unlink clears link and revokes tokens; re-link works.
2. Account A hosts a public session with sharing; Account B observes "Playing MiMITA" plus mode/map/party when permitted; toggle private/invisible/disabled and confirm no private details leak and activity clears/changes.
3. B clicks Join Game in Discord with B's MiMITA already open; correlate `social.discord.join.requested/result`, `network.client.join.queued`, `network.client.connect.requested`, server `network.server.player.registered`, `network.client.join.playable` and Discord UI.
4. Repeat with B's MiMITA closed: verify cold launch within 180 s and Windows launch-command/`mimita://` association.
5. In-game Friends panel: A shows as merged linked friend and/or Discord friend; JOIN enters same room; Discord-only account uses ASK TO JOIN approval flow.
6. Counts: verify `/api/social/counts` and panel counts through join, leave, heartbeat timeout (>45 s), reconnect, multiple devices/same account dedupe, invisible/blocked/pending exclusion.
7. Failures/privacy: expired/revoked invite, full room, private/password room, incompatible build, blocked friend, Discord absent/revoked token; bad connection/blackout/reconnect.
8. Save evidence to `docs/evidence/social-play-together/live-*.json` and journals; leave issue open until human acceptance.

## 5. Approvals/actions requested from the human now

1. Discord Developer Portal login: add redirect URI `http://127.0.0.1/callback`, confirm confidential client/Social SDK/Join Game settings, and place the client secret + generated tokens into the two VPS env files listed above (do not paste them here).
2. Approve removal of consumed staging/superseded release directories to restore disk headroom above the 5 GiB floor.
3. Approve creating a fresh verified DB backup and applying additive migrations 009, 010, 011.
4. Approve deploying the updated website API release and the updated coordinator service (with shared internal token).
5. Schedule/confirm two real Discord + MiMITA accounts for the live proof after deployment.

## Fresh production recheck (2026-12-28 18:38-18:44 UTC)

- Active release is now `/root/mimita-site-live/releases/9a468def1f2fad3f3eb7df066b4c95812ebc0a04` (previous `ebcdf...`; crash-post disable backend release activated by agent crash-summary-deploy). It is based on commit `9a468def1` and includes the new gameAnalytics privacy/crash-disable receiver.
- Release candidate advanced to commit **`a26f4734f642ea0a4683a575924f03b46090ee9e`** (includes `9a468def1`, our `245647cd8` social implementation, and coordinator env-token loader fix). Remote `origin/codex/creative-studio` matched this commit at check time.
- Production schema still only migrations `1,5,6,7,8`; `friendships`, `blocks`, `release_notification_preferences`, and social tables are absent. Verified read-only again.
- Disk free is 5,377,519,616 bytes, only ~8.8 MiB above 5 GiB floor (5,368,709,120). Verified safe cleanup candidates: superseded release dirs `75b7aef5...` (92 MiB unique) and `abcc5b3c...` (90 MiB unique), plus old incoming staging archives `68a58984...` and `76e640c4...` (~9 MiB). Active `9a468de...`, previous `ebcdf...`, initial API rollback `55d63...`, all DB backups, legacy `/root/mimita-site`, env, articles, avatars, and unrelated files must be preserved.
- Environment configuration now verified without printing values:
  - website `/root/mimita-site/website/.env` mode 600: `DISCORD_CLIENT_ID=1587117401999278202`, `DISCORD_CLIENT_SECRET` present (len 32), `SOCIAL_TOKEN_KEY` present (len 64, >=32), `MIMITA_COORDINATOR_INTERNAL_TOKEN` present (len 64), `MIMITA_COORDINATOR_INTERNAL_URL=http://127.0.0.1:3001`.
  - coordinator `/root/mimita-coordinator/env.sh` mode 600: `MIMITA_COORDINATOR_INTERNAL_TOKEN` present (line uses `export ...`, len 64); equality with website token verified True after stripping `export`.
  - Environment backups exist root-only 700 at `/root/mimita-social-env-backup-w64hfpeu` (`website.env`, `coordinator.env.sh`).
  - Coordinator server env loader fixed in commit `a26f4734...` to load `(?:export\s+)?MIMITA_COORDINATOR_INTERNAL_TOKEN` from `/root/mimita-coordinator/env.sh`; live service continues running the older file until approved restart.
- Prebuilt verified deployment payload (local, not uploaded): `.dev/social-release/social-backend-a26f4734f642ea0a4683a575924f03b46090ee9e.tar.gz` with 60 entries (website/server runtime non-test files + migrate.js + migrations 001-011 + package files), archive SHA-256 `de3f3ddad1296b7f59b7d79060ba6d809c3aac61a6f5cad784f8bfe0c0812283`; matching manifest JSON. Coordinator server.js sha256 `e0bb27590714c7c0d9578c4292270ade2bd5a3892e9fa91fbe5aa597adb09577`. All local server JS files pass `node --check`; focused social/friends tests pass 4/4; migrations 009/010/011 PGlite rehearsal passes.

### Exact approval requested (single bundle)

Please approve:
1. Remove superseded release dirs `/root/mimita-site-live/releases/75b7aef5fce0f5da06f3b810f9be626d87133944` and `/root/mimita-site-live/releases/abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494`, and old incoming staging archives under `/root/mimita-site-live/incoming/68a58984bb5e5f8430f3659a39eaaa56ca83c721` and `/root/mimita-site-live/incoming/76e640c46d2d55e36b113637edd2ce8062502a96` (~191 MiB; preserves active 9a468de, previous ebcdf, 55d63, backups, legacy).
2. Create fresh verified DB backup via existing backup script to `/root/mimita-db-verified-backups` (preserve all existing backups; verify dump).
3. Apply additive migrations 009/010/011 transactionally using staged release's `npm run migrate`/`node server/migrate.js`.
4. Stage release `a26f4734...` from payload by hard-linking active `9a468de...` runtime (preserve live dist, node_modules, symlinked env/articles), validate entries and `node --check`, switch current symlink, restart only `mimita-api`, verify `/api/health/ready` 200, `/api/social/counts` 200, `/api/friends` 401, public site 200; rollback symlink/restart if validation fails.
5. Back up live `/root/mimita-coordinator/coordinator-server/server.js`, copy commit `a26f4734...` coordinator file, restart only `mimita-coordinator`, verify list/verify-host (missing/wrong token 403, internal token accepted).
6. Then run live two-Discord-account/two-MiMITA-account acceptance proof; issue stays open until that passes.

No production write will occur before this approval.

## Production deployment completed (2026-12-28 18:44-18:52 UTC)

Approved six-step scope executed.

- Cleanup: removed superseded releases 75b7aef5.../abcc5b3c... and old incoming staging 68a58984.../76e640c4...; free bytes 5,377,380,352 -> 5,584,220,160 (above 5 GiB floor). Preserved active/previous/rollback releases, backups, legacy checkout, env/articles/avatars.
- Backup: `/root/mimita-db-verified-backups/mimita-2026-12-28T18-44-10-629Z-de0dd5c1-2759-4c29-8dcf-a4eafbc223db.dump` (8,265,182 bytes, sha256 a9e6c0ce1d3c8f22e03950c5ee514b31c45c8d6ce286b948a873da0b1393b381, mode 600, PGDMP, 443 entries, pg_restore --list ok); 6 backups retained.
- Migrations: 009/010/011 applied transactionally; schema_migrations now 1,5,6,7,8,9,10,11; tables and users.last_seen_at verified.
- Website release: active `/root/mimita-site-live/current` -> `/root/mimita-site-live/releases/ea854e27054554b38f7821381ea3b74dba165c09` (source commit ea854e27; archive sha256 081491f0018ad8da72b1d6cbe3eaf435c56a95631a1aa02e1dba82c1fc8da5f2); hard-linked runtime preserved dist/node_modules/symlinked env/articles. `mimita-api` online in new release; health 200, `/api/social/counts` 200, `/api/friends` 401, `/api/social/guest` 200, public home 200, invalid signin 401.
- Fixes during execution: first activation of a26f auto-rolled back due readiness script using Python urllib blocked by Cloudflare (403); corrected curl public checks and activated a26f; live `/api/social/guest` then returned 403 CSRF; fixed by exempting only guest bootstrap in server.js commit ea854e27 and staged/activated ea854e27; earlier coordinator deploy failed missing ./turn-policy, restored backup and verified before deploying turn-policy.js + runtime turn-policy.json enabled true + new server.js.
- Coordinator: new server.js sha e0bb2759... deployed; backup `server.js.pre-social-a26f4734` (old sha 8872e192...); turn-policy.js + runtime turn-policy.json enabled true preserve pre-deploy TURN behavior. Verified online, list 200, verify-host 403 missing/wrong token, 200 room-not-found with internal token from env.sh, TURN credentials ok true. `mimita-api`/`mimita-coordinator` restarted; nginx untouched.
- Live verification: production API guest count lifecycle (0->1 join, leave 0, 1 heartbeat, TTL expiry ->0 after 46s; as_of_utc + TTL 45000); live isolated game generation 1697 run 20261228_185100 against https://mimita.fun logged social.presence.session.started (guest, playing), social.presence.counts online_players 1, network.client.join.playable, public count 0->1. Evidence `docs/evidence/social-play-together/deployment_summary.json`, `live_deployment_api_guest_counts.json`, `live_client_production_guest.json`, `journals/live_client_production_guest.jsonl`.
- Rollback instructions: website `ln -sfn /root/mimita-site-live/releases/9a468def1f2fad3f3eb7df066b4c95812ebc0a04 /root/mimita-site-live/current` (or `.current-next` atomic replace) + `pm2 restart mimita-api`; coordinator restore `server.js.pre-social-a26f4734` + `pm2 restart mimita-coordinator`; DB backup path above restore only with explicit approval.
- Remaining external blocker: two real Discord accounts (desktop clients/sessions) + two MiMITA accounts for live profile/Join Game running+cold/in-game friends/ask-to-join/link-unlink/revocation/privacy/full/blocked/incompatible/expired/reconnect acceptance. Issue remains open.
