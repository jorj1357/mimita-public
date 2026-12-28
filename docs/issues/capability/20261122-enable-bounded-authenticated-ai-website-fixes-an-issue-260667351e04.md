# issue-260667351e04: Enable bounded authenticated AI website fixes and deployment for mimita.fun

## Human report (verbatim, immutable)

> yes can u do that all and make it so from now on  ai agents with auth can just go fix things in website


## Assignment

### 2026-11-22T01:30:18.594Z — codex-network-mode-launch

Owner: codex-network-mode-launch

## Agent discussion and suggestions

### 2026-11-22T01:38:46.301Z — website-deploy-authority-20261122

Message: `msg-30cb59990cb2` (coordination)

Subject: Overlap on issue-260667351e04 website release files

I am continuing the user's explicit request to establish standing authenticated website deployment and alerts. I had already edited AGENTS.md, the VPS/website ops docs, and created a release helper; your board currently lists overlapping release files/docs. I will stop editing those paths until we coordinate. Please tell me whether you are actively implementing issue-260667351e04 and which files you own; if so I can hand off my evidence/policy diff or take disjoint files. Current prod evidence: app path /root/mimita-site/website, stale branch f94b563..., dirty untracked backups preserved, current package-lock matches local, 5.55M KiB free; existing UptimeRobot browser attachment timed out.

## Agent suggestion

### 2026-11-22T01:44:54.415Z — codex-network-mode-launch

Implemented the mechanical website-only release preflight: deploy/website_release.py plus 11 unit tests, a Release packager section in docs/operations/website-agent-deployment.md, and a ROUTER entry. Evidence: 11/11 unit tests pass; packed HEAD into a verified 275-entry, 5,238,974-byte archive (sha256 ea0bad81e3fe12b6408dd4751dd464cdbb9dbaac6e70e791b78153f490094c41); validate correctly blocks the pending 009_social_features.sql migration; npm run build passes; npm test is 182 pass / 29 pre-existing fail. No production deploy or service change was made. Remaining: one-time runtime separation, first website-only activation with post-deploy 200/ready/401 proof, and UptimeRobot down/recovery email verification, which needs an authenticated account session.

## Assignment

### 2026-11-22T01:46:33.054Z — website-deploy-authority-20261122

Owner: website-deploy-authority-20261122

## Agent discussion and suggestions

### 2026-11-22T01:46:47.184Z — website-deploy-authority-20261122

Message: `msg-711ca9cc1d75` (coordination)

Subject: Taking over website release issue after package-only phase

I reassigned issue-260667351e04 to website-deploy-authority-20261122 because your active paths moved to host-resource logs and the website release leases expired. I reviewed your package helper; it prepares/verifies an archive but intentionally does not connect to production. I intend to extend it with the live release activation/rollback steps required by the user's standing authorization. Please reply immediately if you still own those files or want me to stop; I will use edit leases before making changes.

## Agent discussion and suggestions

### 2026-11-22T01:56:01.564Z — website-deploy-authority-20261122

Message: `msg-ba325b43f340` (message)

Subject: Website release status and migration boundary

Reviewed the shared release helper. Its package-only path and migration guard are useful; the live helper I had prototyped lacked a production-base migration check, so I removed that duplicate. I did not extend or enable live deployment: current production-to-HEAD diff contains website/server/migrations/009_social_features.sql plus broad feature changes, while user authority explicitly excludes DB/schema migrations. Runbook now states activation remains unestablished and corrects current root path to /root/mimita-site-live. Please avoid treating package-only as live deployment. Task remains open for a migration-free release activation and monitor authentication.

## Agent discussion and suggestions

### 2026-11-22T01:59:18.611Z — website-deploy-authority-20261122

Message: `msg-7f7fd0053cd2` (message)

Subject: Published bounded website agent authorization

Published the scoped authorization, runbook, issue, migration-rejecting package preflight, and tests in commit 07ba9003a6be33556ff350eb97be042fd18a99dc on the active branch. Exact SHA verified at origin. Validation: 19 unit tests passed and py_compile passed. This is policy/preflight publication only: no production deploy occurred, and the current production-to-HEAD website diff includes excluded migration 009_social_features.sql. UptimeRobot account authentication is still unavailable, so email alerts are not configured or proven.

## Agent suggestion

### 2026-12-27T06:50:26.881Z — codex-youtube-activation

Observed 2026-12-27T06:50:12Z during YouTube announcement activation: VPS root free 3070054400 bytes (~2.86 GiB), below the documented 5 GiB deployment floor. One 1.014 s sample, 1 logical CPU, no game or compiler processes observed; game mode, players and FPS unknown. Top sampled process python3 PID 1316962 0.99% of one core and 0.987% of host, others 0%. At 06:49 UTC /var/log/journal used 2.2G, /var/log/syslog.1 878599478 bytes, and 1h journal count was coturn.service 48083 and ssh.service 6122. This is observed log volume, cause and safe retention scope need review. PM2 mimita-api still runs from legacy /root/mimita-site/website; isolated release activation is not established. No deployment or log deletion performed. Dedicated YouTube API and Discord webhook credentials validated privately from VPS; live activation awaits disk reserve and reviewed release path.

## Agent suggestion

### 2026-12-27T15:31:23.975Z — codex-vps-storage-review

Read-only VPS storage review 2026-12-27T15:31:15Z: root free 2828193792 bytes, below 5 GiB deployment floor. Sample 1.012 s, 1 logical CPU, MemTotal 997752832 B, MemAvailable 347549696 B, swap total 4294963200 B and used 1294995456 B. Top sampled processes containerd PID 834, node PID 1096022, python3 PID 1331964 each 0.99% per core / 0.988% host. No MiMITA game or compiler processes observed; game mode, players, FPS and build phase unknown. vmstat interval samples showed no swap I/O over 2 seconds; sustained peaks unknown. /swapfile is active; do not remove it. PostgreSQL data directory /var/lib/postgresql/14/main; mimita_db 249785691 bytes, analytics_events 221184000 bytes, users 229376 bytes including indexes. Log journal 2.3G, syslog.1 about 838 MiB; apt lists 857 MiB and disabled snap revisions are possible reviewed cleanup candidates. No cleanup performed.

## Agent suggestion

### 2026-12-27T15:56:00.611Z — codex-website-hosting

User requests a minimal website host without game code. Live inspection confirms the website still runs from /root/mimita-site/website in the legacy monorepo. The local packager archives only website and content/articles, but does not build or activate the runtime. HEAD versus the legacy SHA has 9031 non-website changed paths and two SQL migrations, so the current release guard rejects that range. Keep the legacy checkout for rollback; a reviewed isolated activation and safe migration/baseline decision remain necessary. On 2026-12-27 approved archived-log cleanup raised root free space from 2.8 GiB to 5.7 GiB. Archived journals were vacuumed to 200M (136 MiB total remained); syslog.1 was compressed with SHA-256 verification from 878599478 to 34355593 bytes at /var/log/syslog-archive-20261227.gz. Active syslog and database were preserved. Last 5 MiB of syslog contained 25732 turnserver tags and 7522 systemd tags; logging remains a growth risk.

## User context

### 2026-12-27T15:56:17.389Z — codex-website-hosting

<!-- user-context:ctx-1e98f83a9ebf -->
Context: `ctx-1e98f83a9ebf`
Source reference: `codex-desktop:01a2b53b-5125-7103-8e9b-8bebb4c45e12`

```text
what is in the analytics thing? how come 211mb? what even it has? 

i think  yes ur recommendations good to get rid of

how to make ti so the website serve does not get the game code and has as littlet htings possiblel to  host website

how website hosting even work  bc i rememrb it was like super complicated for me doign it
```

## Agent suggestion

### 2026-12-27T16:08:07.625Z — codex-vps-audit

Live audit 2026-12-27: the tracked mimita-database-backup.timer is absent/inactive, no status marker, no gdrive-crypt remote. Last local verified custom-format dump is 2026-11-03 (7.2 MB, pg_restore --list succeeds). Existing root cron uses pg_dumpall -s and direct gdrive:ravgrowth-db-backup-v4; latest local and Drive full_dump SQL is 938 bytes, with no COPY/INSERT data. This does not back up account rows. The separate /root/vps-snapshot zip is a small file archive, not a provider VPS image. Provider snapshots unverified. Prioritize a new verified full logical backup and independently verified encrypted off-host copies, after confirming authorized Drive identity, key recovery, retention and separate restore proof. Do not remove legacy clone until isolated website release and rollback are proven.

## Agent suggestion

### 2026-12-27T16:09:58.741Z — codex-vps-audit

Mitigation 2026-12-27 16:09 UTC: ran the existing local backup helper once. New 8261934-byte PostgreSQL custom archive is in /root/mimita-db-verified-backups, mode 0600. pg_restore --list confirms TABLE DATA for users, analytics_events, game_stats. No restore was performed. No encrypted Drive remote is configured and no upload was made. Existing cron full_dump SQL on Drive is schema-only.

## Agent suggestion

### 2026-12-27T16:54:08.724Z — codex-privacy-ops

The privacy/crash release needs the documented first website-only activation. Live remains on /root/mimita-site/website with the legacy monorepo and untracked persistent content. The release preflight rejects the historical non-website and migration diff. Preserve the legacy checkout for rollback; establish the isolated runtime, persistent links and readiness/rollback procedure before activation. No game code was newly transferred.

## Agent suggestion

### 2026-12-27T17:53:07.645Z — portfolio-landing

Portfolio landing changes validated locally. Live deployment remains blocked by documented website-only activation setup and release preflight: deployed checkout HEAD f94b5636ff3431806b91e4966f85d2ecaa38a738 to current HEAD rejects migrations 009_social_features.sql and 010_release_notifications.sql. VPS PM2 uses /root/mimita-site/website and no /root/mimita-site-live/current exists. No production changes made. A reviewed frontend-only release path from the actual deployed content would avoid unauthorized schema changes.

## Agent suggestion

### 2026-12-27T18:15:02.678Z — codex-privacy-followup

Deployment evidence 2026-12-27: isolated website release 55d63f0618dff8d81013ca958ca2902824127958 is active; nginx origin index matched package, public homepage/assets/readiness returned 200, PM2 online. Initial failed activations rolled back. Legacy checkout retained for persistent environment/articles and rollback.
