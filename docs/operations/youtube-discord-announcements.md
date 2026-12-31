# Operate YouTube Discord announcements

## Live broadcasts

The independent live worker uses the existing YouTube API key and Discord
webhook configuration described below. It leaves upload announcements
disabled unless their own flag is enabled. Configure the following privately
in the website API environment.

```text
MIMITA_YOUTUBE_LIVE_ALERTS_ENABLED=true
MIMITA_YOUTUBE_API_KEY=<restricted Google YouTube Data API v3 key>
MIMITA_YOUTUBE_DISCORD_WEBHOOK_URL=<existing MiMITA YouTube webhook URL>
MIMITA_DISCORD_STREAMER_ROLE_ID=1586620478766846103
MIMITA_YOUTUBE_CHANNEL_ID=UC5oN_NI8lQ7dHSvby6TPcPw
MIMITA_YOUTUBE_LIVE_STATE_PATH=/var/lib/mimita/youtube-live.json
```

Create the state directory with write access for the API service account.
Use a persistent path outside the release checkout and one worker per file.
Restrict the API key to YouTube Data API v3 and the server's outbound IP
where practical. Never put the key or webhook URL in source control or logs.

The worker searches for live broadcasts every twenty minutes and confirms
actual start, public visibility and channel identity with videos.list. A
pending delivery is retried on the five-minute tick while the stream is live.
The first search can announce an already-live stream. Search is throttled
across restarts to stay within the default daily search allocation. Detection
can take up to a search interval plus API and delivery delay.

Look for `youtube.live.search`, `youtube.live.sent` and
`youtube.live.failed` in API logs. Check the actual Discord message and
role notification with an opted-in member during a real broadcast. A
successful webhook response cannot prove a device received a push notification.
Disable `MIMITA_YOUTUBE_LIVE_ALERTS_ENABLED` and restart the API to roll back.
Preserve the state file to retain deduplication. A crash between Discord
acceptance and state persistence can cause a duplicate on retry.

The website API runs one optional worker. It checks the MiMITA uploads
playlist every five minutes and sends a custom embed to a dedicated Discord
webhook. The embed includes the video title, thumbnail, link, viewer-local
Discord timestamp and UTC ISO 8601 publication time.

## Configure

1. In Discord, open the content-announcements channel settings, then
   Integrations and Webhooks. Create a webhook for that channel. Keep its
   URL secret. Verify that the Streamer Alerts role can be mentioned by the
   webhook. Discord notification preferences also affect push delivery.
2. Enable YouTube Data API v3 in Google Cloud and create an API key restricted
   to that API and, where practical, the server's outbound IP. Keep it secret.
3. Set these variables privately in the website API environment.

   ```text
   MIMITA_YOUTUBE_ANNOUNCEMENTS_ENABLED=true
   MIMITA_YOUTUBE_API_KEY=<Google API key>
   MIMITA_YOUTUBE_DISCORD_WEBHOOK_URL=<Discord channel webhook URL>
   MIMITA_DISCORD_STREAMER_ROLE_ID=1586620478766846103
   MIMITA_YOUTUBE_CHANNEL_ID=UC5oN_NI8lQ7dHSvby6TPcPw
   MIMITA_YOUTUBE_STATE_PATH=/var/lib/mimita/youtube-announcements.json
   ```

   The state directory must exist, be writable by the API service account and
   persist across deployments. Use one API worker per state file. Do not put
   the file in the deployed checkout. The file contains channel and video IDs
   only. Keep secrets out of Git, logs and chat.

4. Disable the YouTube notification in Carl-bot before enabling this worker.
   Restart the website API through the normal reviewed deployment process.
   The first successful nonempty poll records existing uploads and sends
   nothing. Look for `youtube.announcements.baseline` in the API logs.
5. Publish a new public video. Within a poll interval, check for
   `youtube.announcements.sent` and inspect the Discord message using an
   opted-in account. Check the title, thumbnail, role notification and local
   time against UTC. A sent event confirms Discord accepted the message, not
   that every member received a push notification.

## Troubleshooting

A `youtube.announcements.failed` event includes the stage and HTTP status
when available. Check API key restrictions and quota, webhook validity, and
state directory permissions. Failures retry on the next poll. A corrupt state
file stops delivery until an operator restores it. Preserve it when diagnosing
duplicates. More than 50 uploads during downtime can exceed the playlist window.

To roll back, disable the worker and restore the Carl-bot notification.
The worker can rarely duplicate a message if it crashes after Discord accepts
it and before the ID is saved. Rotate any exposed webhook or API key.

## Private setup on Windows

Pause screen recording and sharing before opening credential controls. Avoid
opening the VPS environment file on screen. Use the masked PowerShell helper
in the local temporary directory, mimita-private-youtube-setup.ps1. Rotate
any Google API key exposed in a browser snapshot before entering a replacement.
Restrict the replacement to YouTube Data API v3 and the VPS outbound IP.
Copy the MiMITA YouTube webhook from the content-announcements channel.
The helper saves the two values privately and leaves alerts disabled until
the operator verifies configuration and enables them.
