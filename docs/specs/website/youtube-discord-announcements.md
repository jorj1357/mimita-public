# YouTube Discord announcements

## Purpose and scope

Announce new public MiMITA YouTube uploads in the opted-in Discord content
channel. This owns website-side delivery and formatting. It does not manage
Discord roles, Carl-bot, video uploads, or crash reports.

## Evidence contract

R-YOUTUBE-DISCORD-01 owns the behavior. Good events are
`youtube.announcements.baseline` (existing IDs recorded without sending) and
`youtube.announcements.sent` (video ID and UTC publication time after Discord
confirms delivery). Bad events are `youtube.announcements.failed` with a stage
and a sanitized status. One new video should yield one confirmed message, with
the title, thumbnail, local Discord timestamp and explicit UTC ISO 8601 time.
A duplicate or missing delivery after a healthy poll falsifies the rule.

## Current state and reuse map

Carl-bot posts a link and role mention in the content channel. The website
starts in `website/server/server.js:start`. The existing
`website/server/bug-report-mirror.js:mirrorBugReport` sends a different kind of
message to a separate webhook. Release announcements have a separate owner in
`devscripts/release_publish.py:DiscordWebhookSender`. Neither owns YouTube
metadata or its destination.

## Terms

A baseline records uploads present on first activation. A delivery record is
a video ID already included in the baseline or confirmed by Discord.

## Desired behavior and ordering

Use the configured channel's uploads playlist through the YouTube Data API.
Read public video titles, thumbnails and publication times. Poll every five
minutes. On first successful nonempty poll, record existing IDs without
announcing them. On later polls, send unseen videos oldest first. Mention only
the configured opt-in role. Discord renders the timestamp in each viewer's
local time. Include the UTC ISO 8601 time in the message as well. Keep the
small ID record on persistent server storage, outside the deployed checkout.
Record each ID only after Discord confirms delivery.

### R-YOUTUBE-DISCORD-01

Status: active
Applies: website YouTube announcement worker
Owner: website/server/youtube-announcements.js
Supersedes: -
Last reviewed: 2026-12-27
Numbers: poll interval 300000 ms, maximum 50 playlist items per poll
Good events: youtube.announcements.baseline, youtube.announcements.sent
Bad events: youtube.announcements.failed
Falsifier: a healthy poll duplicates a recorded video or omits a new public upload.

## Failure and recovery

Reject incomplete configuration and invalid webhook destinations. Preserve
state on API and delivery failures and retry on a later poll. Stop the current
batch on delivery failure to preserve ordering. A crash after Discord accepts
a message and before the ID is saved can duplicate it on retry. Run one
worker per state file. Do not log keys or webhook URLs.

## Performance and measurement

One playlist lookup on startup, then one playlist request per poll. Keep only
IDs and channel identity on disk. Use bounded HTTP timeouts and avoid
overlapping polls. Measure requests and sends in focused tests and production
event logs.

## Acceptance

Verify first-run baselining, restart deduplication, new upload ordering, failed
delivery retry, restricted mentions and exact timestamp formatting. A real
Discord message and role notification require a configured deployment and an
opted-in viewer. Disable the Carl-bot YouTube feed before enabling this worker
to prevent duplicate announcements.

## History and open decisions

The link-only Carl-bot notification lacks the requested custom embed.
No production delivery has yet been verified. The operator chooses the
webhook, API key and persistent state path at activation.

## Review and migration

Review the destination, role, API quota and writable state path. Configure
secrets privately, disable the Carl-bot feed, enable the worker, and inspect
the baseline and the next real upload. Roll back by disabling the worker
and restoring the Carl-bot feed.

## Decision log

2026-12-27, context codex-youtube-embeds-20261227:1. Use a server-owned embed
with the YouTube Data API and a dedicated Discord webhook. The user requested
the custom announcement. The public Atom endpoint returned a static empty
feed during investigation, so the authenticated API provides a more reliable
metadata path. Use a small persistent ID file to avoid a database migration.
