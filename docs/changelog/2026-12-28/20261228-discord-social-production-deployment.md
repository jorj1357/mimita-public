# Discord social production deployment and live verification

- Agent: `impl-d93a628456-prod`
- Issue: `issue-d93a6284563b`
- Approval: user approved the exact six-step scope (cleanup, verified backup, migrations 009/010/011, website API release, coordinator deploy, live verification) on 2026-12-28.

## Changes

- Pre-deploy cleanup (approved): removed superseded releases `/root/mimita-site-live/releases/75b7aef5...` and `.../abcc5b3c...`, plus old incoming staging archives `68a58984...` and `76e640c4...`. Preserved active `9a468def...`, previous `ebcdf102...`, `55d63...`, `724644...`, all backups, legacy checkout, environment files, articles and avatars. Disk free increased from 5,377,380,352 to 5,584,220,160 bytes (above the 5 GiB floor).
- Fresh verified PostgreSQL backup before any schema change: `/root/mimita-db-verified-backups/mimita-2026-12-28T18-44-10-629Z-de0dd5c1-2759-4c29-8dcf-a4eafbc223db.dump` (8,265,182 bytes, sha256 `a9e6c0ce1d3c8f22e03950c5ee514b31c45c8d6ce286b948a873da0b1393b381`, mode 600, PGDMP custom format, 443 entries, `pg_restore --list` ok). All prior backups preserved (6 total).
- Applied migrations `009_social_features.sql`, `010_release_notifications.sql`, `011_discord_social.sql` transactionally via the staged release `node server/migrate.js`. Production `schema_migrations` moved from `1,5,6,7,8` to `1,5,6,7,8,9,10,11`; verified `friendships`, `blocks`, `release_notification_preferences`, `discord_account_links`, `social_presence_sessions`, `social_guest_sessions`, `social_join_references`, and `users.last_seen_at`.
- Deployed website API release `ea854e27054554b38f7821381ea3b74dba165c09` (archive SHA-256 `081491f0018ad8da72b1d6cbe3eaf435c56a95631a1aa02e1dba82c1fc8da5f2`) over base `a26f4734...` by hard-linking the active runtime (preserved live `website/dist`, runtime `node_modules`, symlinked `.env` and `content/articles`). Active symlink now points to `/root/mimita-site-live/releases/ea854e27054554b38f7821381ea3b74dba165c09`.
  - First staged candidate `a26f4734...` (archive `de3f3ddad...`) failed guest bootstrap live because `/api/social/guest` still required browser CSRF; fixed in `website/server/server.js` commit `ea854e27` by exempting only the guest bootstrap route (all other writes keep CSRF or Bearer auth).
  - Earlier activation attempt of `a26f` was rolled back safely to `9a468def...` because the readiness script's Python urllib public check was blocked by Cloudflare (`403 error 1010`), not an API failure; corrected public checks to curl and activated successfully.
- Deployed coordinator `server.js` from commit `a26f4734...` (sha256 `e0bb27590714c7c0d9578c4292270ade2bd5a3892e9fa91fbe5aa597adb09577`), backed up old live server.js to `/root/mimita-coordinator/coordinator-server/server.js.pre-social-a26f4734` (sha256 `8872e1921b5c1f94b1facd3633f8325316b91bb69cc41cf3f59f5242d3f2a63a`), added `turn-policy.js` and VPS `turn-policy.json` with runtime `enabled: true` to preserve pre-deploy live TURN credential behavior. Earlier coordinator deploy failed `MODULE_NOT_FOUND ./turn-policy`; restored backup and verified online/list before deploying dependent files.
  - Verified coordinator `/api/coordinator/list` 200, `/api/coordinator/ice/verify-host` 403 for missing/wrong token, 200 `room-not-found` for the internal token from `env.sh`, TURN credentials still `ok:true`.
- Added deployment evidence: `docs/evidence/social-play-together/deployment_summary.json`, `live_deployment_api_guest_counts.json`, `live_client_production_guest.json`, `journals/live_client_production_guest.jsonl`.

## Evidence

### Deployed and verified (production)
- Active website release `ea854e27...`; PM2 `mimita-api` online with cwd equal to that release; health `/api/health/ready` 200; `/api/social/counts` public 200 JSON; `/api/friends` 401 (route exists, not 404); `/api/auth/signin` invalid credentials 401; public `/` 200.
- Coordinator PM2 online; list 200; host-verification token behavior verified without printing token; TURN credential endpoint `ok:true`.
- Live API count lifecycle test on production origin: guest bootstrap 200; heartbeat state playing 200; `online_players` 0 -> 1; leave -> 0; second session heartbeat -> 1; after 46 s TTL expiry -> 0; responses include `as_of_utc` and `freshness_ttl_ms: 45000`.
- Live client proof against production `https://mimita.fun`: isolated real client generation 1697 run `20261228_185100` (journal `logs/2026-12-28/20261228_185100/client-01/events.jsonl` and filtered copy in `docs/evidence/social-play-together/journals/live_client_production_guest.jsonl`) logged `social.presence.session.started` (guest, playing, visible), `social.presence.counts` online_players 1, and `network.client.join.playable`; public production `/api/social/counts` moved baseline 0 -> during 1. This proves production website + client presence/count integration without using production Discord secrets.
- Focused website tests `node --test server/social.test.js server/friends.test.js` -> 4 passed; migration PGlite rehearsal passed; all staged server JS passed `node --check`.

### Not yet verified (needs two real accounts/manual Discord interaction)
- Two real Discord accounts + two MiMITA accounts: actual Discord profile "Playing MiMITA" with mode/map/party and privacy/invisible clearing; Discord Join Game with MiMITA running and cold launch (Windows launch command/`mimita://` association, 180 s callback); real OAuth link/unlink/revocation/token refresh via live backend; in-game Friends panel merged Discord/MiMITA friends and Discord-only ask-to-join; blocked/full/private/password/incompatible/expired/reconnect cases in live Discord UI; human visual acceptance.
- Issue remains open for that acceptance.

## Decision record

- Problem and evidence: live API was the old separated privacy-bootstrap runtime (`f94b5636` + patch) with no social/friends routes or migrations 009–011; production had only migrations 1,5,6,7,8. Disk was ~9 MiB above the 5 GiB floor before cleanup. Local implementation had only mock-backend isolated proofs.
- Options considered:
  - Deploy only `social.js` onto the old API: rejected because `friendships`/`blocks`/`last_seen_at` tables and migrations 9/10 were missing and old server.js has no social routes.
  - Deploy full current API with fresh migrations after backup: chosen, with additive single-transaction migrations, release rollback symlink, and preserved frontend/deps/persistent links.
  - Skip cleanup and stage release: rejected because staging/backup would cross the 5 GiB floor.
  - Disable TURN by applying repo default `turn-policy.json` false on the old coordinator: rejected because live coordinator returned TURN credentials before deployment and disabling relay fallback was not part of this approval; set runtime policy enabled true to preserve behavior.
  - Apply CSRF requirement to `/api/social/guest`: rejected because the game has no browser CSRF cookie before obtaining a guest token; exempted only that bootstrap route; authenticated writes still require Bearer and browser writes still require CSRF.
- Chosen option: verified backup, additive migrations 009–011, full current website API release `ea854e27...` with preserved runtime/frontend, coordinator update with `turn-policy.js` and runtime policy preserving TURN, explicit health/token verification and rollback on any failure.
- Why: restores all live social owners and schema transactionally, keeps rollback releases and backups intact, verifies production API/count lifecycle and real client integration, and avoids changing unrelated relay behavior.
- Falsifiable check: production guest presence increments and expires counts with matching live client journal; coordinator rejects missing/wrong internal token and accepts configured token; any failure during activation restores previous release/service; two-account live proof remains required before closing issue.

## Remaining work / blockers

- Live two-account Discord/MiMITA acceptance (listed above) requires the user's two Discord desktop accounts/sessions and two MiMITA accounts. No secrets are required in chat; the user should link through the in-game Friends menu and perform/confirm the Discord UI interactions once scheduled.
- Existing rollback paths: website switch symlink back to `/root/mimita-site-live/releases/9a468def...` (or `ebcdf...`/`55d63...`) and `pm2 restart mimita-api`; coordinator restore `server.js.pre-social-a26f4734` and `pm2 restart mimita-coordinator`; DB backup path recorded above (restore only with explicit approval). Post-deploy normal website/API health checks passed; unrelated unrelated existing game/docs changes in shared tree were preserved.

## Changed source and configuration

- `website/server/server.js`: exempt `/api/social/guest` from browser CSRF bootstrap check (commit `ea854e27`).
- `coordinator-server/server.js`: load optional `export MIMITA_COORDINATOR_INTERNAL_TOKEN` from `/root/mimita-coordinator/env.sh` (commit `a26f4734`).
- Deployment artifacts/metadata: `docs/evidence/social-play-together/{deployment_summary.json,live_deployment_api_guest_counts.json,live_client_production_guest.json,journals/live_client_production_guest.jsonl}`, `docs/handoffs/2026-12-28-discord-social-live-deployment.md`.
- Production VPS changes (not in Git): cleanup of approved old releases/staging archives; backup dump in `/root/mimita-db-verified-backups/`; release `releases/ea854e27...` symlinked as `current`; coordinator `server.js`, `turn-policy.js`, `turn-policy.json` (runtime enabled true), backup `server.js.pre-social-a26f4734`; migrated DB schema versions 9/10/11. Environment files were not modified by this deployment.
