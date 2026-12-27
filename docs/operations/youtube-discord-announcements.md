# Operate YouTube Discord announcements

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
