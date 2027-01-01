# Social Discord announcements

## What runs

- The existing YouTube upload and live workers announce the configured channel.
- The optional Twitch worker checks Helix every minute and announces each
  confirmed live stream ID once during healthy operation.
- ClipForge forwards confirmed Instagram and TikTok publications from
  Metricool to the website. Scheduled posts and unconfirmed TikTok posts do
  not trigger announcements.
- Game release announcements remain in the release publisher's Discord outbox.
  A Git push alone does not prove a public game release. See
  [release publishing](distribution/release-publishing.md).

Native Instagram/TikTok posts and live broadcasts made outside this pipeline
need an authorized platform integration or a trusted producer. They are not
automatically discovered by this bridge. Instagram and TikTok live access
depends on the account and platform. Do not infer live status from OBS output.

## Configure privately

On the website API service, configure

```text
MIMITA_SOCIAL_DISCORD_ENABLED=true
MIMITA_SOCIAL_EVENTS_SECRET=<shared random secret, at least 32 characters>
MIMITA_SOCIAL_DISCORD_WEBHOOK_URL=<Discord channel webhook>
MIMITA_SOCIAL_EVENTS_STATE_PATH=<absolute persistent writable JSON file path>
MIMITA_DISCORD_STREAMER_ROLE_ID=<optional opt-in role ID>
```

Create the state directory outside the deployed checkout. Run one website
instance per state file. Keep secrets in the service's secret manager.
Existing YouTube announcements use their own documented settings.
Disable overlapping workers before routing YouTube through this bridge.

For Twitch live detection also set

```text
MIMITA_TWITCH_LIVE_ALERTS_ENABLED=true
MIMITA_TWITCH_CLIENT_ID=<Twitch application client ID>
MIMITA_TWITCH_CLIENT_SECRET=<Twitch application secret>
MIMITA_TWITCH_CHANNEL_LOGIN=<your channel login>
```

On the machine running the ClipForge watcher, use the private
`stream-watcher-task.ps1 -ConfigureSecrets` prompts to set
`MIMITA_SOCIAL_EVENTS_URL` to the website's HTTPS `/api/social-events` URL
and `MIMITA_SOCIAL_EVENTS_SECRET` to the same secret. Restart the scheduled
task after changing values. The producer signs the timestamp and exact
JSON body. The website persists accepted events before replying. It retries
Discord delivery every minute and records confirmed message IDs. A crash
between Discord acceptance and the state save can duplicate a message.
Preserve the state file across deployments. Inspect `social.event.*` and
`twitch.live.failed` logs without exposing secrets.

## Test safely

From the repository root run

```powershell
node --test website/server/social-discord-events.test.js website/server/twitch-live-alerts.test.js
python -m unittest discover -s content/videoeditorcmd/tests -p test_stream_highlights.py
```

These tests use fake network responses and temporary files. They do not post.
For an actual delivery test use a private test Discord channel and a real
authorized publication or start the configured Twitch stream. Verify the
message, public link, and service logs. Enable production only through the
normal deployment process.

## Daily clips

Open the local review page, choose Metricool settings, configure your brand,
networks and media hosting, and set the daily target to seven. Set credentials
privately in the watcher environment. Enable automatic scheduling only when
you accept unattended publication. The watcher reserves UTC slots and keeps
excess clips for future days. A stream must provide enough suitable moments.
The target is seven distinct clips total, each potentially sent to several
networks. Platform limits, copyright and quality still apply.

TikTok's API can require review and impose posting limits. Its branding
guidelines restrict promotional logos and watermarks. Review platform-specific
versions before enabling unattended publication.
