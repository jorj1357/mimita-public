# Daily clips and Discord social announcements

- Session ID: work-dafa9216d6f9
- Owner: mimita-social-events
- Issue: issue-7806d96938fd
- Context: ctx-7d2c77df9be0
- Status: local implementation verified, deployment and account setup pending
- Rules: R-SOCIAL-DISCORD-01 and R-STREAM-HIGHLIGHTS-01

## Changes

Reserve up to seven daily UTC clip slots across restarts when automatic
scheduling is enabled. Preserve uncertain reservations and retain excess
clips for later days. Forward confirmed Instagram and TikTok publications
through a signed website event endpoint with a persistent Discord outbox.
Add optional Twitch live detection using the configured channel and Helix.
Existing YouTube and game release publishers retain their own announcements.
Install the current user's Windows logon watcher task with a private,
Windows-encrypted credential prompt. The task is running locally.

## Decision record

The problem is coordinating clips and announcements without duplicating
published posts. A separate social publishing service was rejected because
ClipForge and Metricool already own rendering and scheduling. The chosen option
reuses the local ledger and website Discord delivery. Why this option:
it preserves the existing owners and keeps unconfirmed posts out of Discord.
Falsifiable check: eight reservations with a seven-per-day target span two
UTC days, and a repeated confirmed event produces one Discord delivery.
See the [social event spec](../../specs/website/social-discord-events.md).

## Review and evidence

Applied `docs/skills/spec-behavior-review-v1.md`. The existing YouTube and
release owners already handle their respective announcements. Native
Instagram and TikTok live discovery remains an open integration gap.

- Ten focused Python tests and ten Node tests passed.
- The HTTP test used a local server and simulated Discord responses.
- A real replay scan and the local settings page succeeded.
- No production deployment, social post, broadcast or Discord message was sent.
- Real Metricool status responses, Discord delivery, Twitch API access and
  platform eligibility require account configuration and human verification.

## Files

| Path | Change |
| --- | --- |
| `content/videoeditorcmd/automation/stream_highlights.py` | Ledger and queue integration |
| `content/videoeditorcmd/automation/stream_publish.py` | Daily slots and signed outbox |
| `content/videoeditorcmd/automation/stream_review.py` | Daily target control |
| `content/videoeditorcmd/stream-config.example.json` | Defaults |
| `content/videoeditorcmd/tests/test_stream_highlights.py` | Focused tests |
| `content/videoeditorcmd/README-stream-highlights.md` | Operating guidance |
| `content/videoeditorcmd/automation/stream-watcher-task.ps1` | Logon task and private credential setup |
| `website/server/social-discord-events.js` | Event receiver and delivery |
| `website/server/twitch-live-alerts.js` | Twitch detection |
| `website/server/server.js` | Website integration |
| `website/server/social-discord-events.test.js` | Receiver tests |
| `website/server/twitch-live-alerts.test.js` | Twitch tests |
| `docs/specs/website/social-discord-events.md` | Social event rule |
| `docs/specs/creator-tools/stream-highlights.md` | Queue rule |
| `docs/operations/social-discord-events.md` | Setup and test guide |
