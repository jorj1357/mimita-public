# YouTube live Discord alerts

Rule R-YOUTUBE-DISCORD-LIVE-01. Issue issue-ef25bc489af1.

Added an opt-in live-broadcast worker to the website API. It verifies the
channel, public visibility, live state and actual start before posting a
role-limited Discord embed. Search attempts and confirmed IDs persist across
restarts. Upload announcements retain their independent configuration.

## Decision record

Problem and evidence: The existing worker polls uploads. The MiMITA Discord
content-announcements channel already has Carl-bot upload messages and a
MiMITA YouTube webhook. Production website environment lacks the YouTube
worker configuration.

Alternatives considered

- Rely on uploads alone, rejected because an upload does not prove a stream started.
- Search every five minutes, rejected because the default search quota is 100 calls per day.
- Use a separate bot account, rejected because an existing channel webhook can deliver the alert.

Chosen option: Search every twenty minutes, verify with videos.list and reuse
the existing webhook. Retry pending deliveries on the five-minute worker tick.

Why: This keeps search usage bounded and avoids announcing upcoming or ended broadcasts.

Falsifiable check: A confirmed public live broadcast sends once across restarts;
private, ended, upcoming and wrong-channel videos do not send.

## Validation

Focused Node tests passed for upload and live workers, including restart
deduplication, retry and invalid state. Node syntax checks passed. Discord UI
inspection confirmed the existing channel and webhook name. Production
credentials, deployment and real live delivery remain unverified. No messages
were sent and no production configuration was changed.

## Review

The specification and behavior review identified the upload-only gap. The
specification and operations guide now describe live detection and activation.
Human acceptance requires a real broadcast and an opted-in Discord viewer.

## Changed lines

- `website/server/youtube-live-alerts.js:1` added `// R-YOUTUBE-DISCORD-LIVE-01`.

- `website/server/youtube-live-alerts.js:10` added `export function liveAlertConfig(env) {`.

- `website/server/youtube-live-alerts.js:19` added `export function liveVideos(items, channelId, now = Date.now()) {`.

- `website/server/youtube-live-alerts.js:70` added `export function createYoutubeLiveAlerts(config, { fetchImpl = fetch, log = console.log, now = Date.now } = {}) {`.

- `website/server/youtube-live-alerts.js:153` added `export function startYoutubeLiveAlerts(env = process.env) {`.

- `website/server/youtube-live-alerts.test.js:24` added `test("live configuration and verified public broadcast only", () => {`.

- `website/server/youtube-live-alerts.test.js:40` added `test("search throttle persists across restarts and failed delivery retries once", async () => {`.

- `website/server/server.js:2` added `import { startYoutubeLiveAlerts } from "./youtube-live-alerts.js"`.

- `website/server/server.js:1658` added `startYoutubeLiveAlerts()`.

- `docs/specs/website/youtube-discord-announcements.md:94` added `### R-YOUTUBE-DISCORD-LIVE-01`.

- `docs/operations/youtube-discord-announcements.md:3` added `## Live broadcasts`.

New worker and test files had no prior text. The server import and start
call, spec rule and operations section were added to existing files.

## Deployment follow-up

Published website commit 7ecf340763961c2d243b4c212a4245b58a666372.
The verified package SHA-256 was
45af6920ef7f50e9142bc5036a60ac7ca09e2ff6e1ffd67c9067b18cd133e8e2.
The API restarted successfully and local readiness, public readiness, and the
public home page returned 200. The previous release remains available for
rollback. Alerts remain disabled and credentials are absent.

With user approval, removed two rebuildable APT cache files and vacuumed
archived journals older than one day. Free space rose from 5,228,204,032 to
5,905,342,464 bytes, above the 5 GiB deployment floor.

The six focused tests and website build passed. The full test suite failed
on an existing VIP test whose entitlement expires on 2026-09-01. The
release package skipped its combined checks after those separate results.

The first private-entry helper failed on PowerShell 5 command quoting before
saving. The corrected helper passed a dummy validation. A browser accessibility
snapshot unexpectedly exposed the existing Google API key. Do not use it.
Rotate it before activation. No key value is recorded here. Live Discord
delivery remains unverified.
