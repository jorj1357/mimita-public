# MiMITA stream highlights

Run this from the repository root.

```powershell
python content/videoeditorcmd/main_stream.py init
python content/videoeditorcmd/main_stream.py watch
```

Open the printed local review address. Keep the command running while streaming
or after a stream ends. Stop it with Ctrl+C. Configuration lives at
`%LOCALAPPDATA%/MiMITA/stream-highlights/config.json`. The same folder contains
the SQLite ledger, downloaded VODs and exported clips. The first scan considers
matching files from the last 24 hours. Change `patterns`, `folders` and
`max_age_hours` to control discovery. Replay copies ending in `_8mb` are
skipped when the original exists.
The watcher reloads the configuration between scans.

On Windows, the current user's **MiMITA Stream Highlights** scheduled task
can run the watcher at logon. Do not start a second watcher on port 8765.
Manage it from the repository root with

```powershell
& .\content\videoeditorcmd\automation\stream-watcher-task.ps1
& .\content\videoeditorcmd\automation\stream-watcher-task.ps1 -Install
& .\content\videoeditorcmd\automation\stream-watcher-task.ps1 -Remove
```

Removing the task preserves the ledger and exports. Task logs are in
`%LOCALAPPDATA%/MiMITA/stream-highlights/watch-task.log`.

## Capture the whole stream

Your existing OBS profile is set to YouTube and records to your Videos folder.
In OBS, enable automatic recording when streaming in Settings → General.
Use a hardware encoder or the same quality as the stream if recording adds
too much load. OBS explains the recording settings in its
[recording guide](https://obsproject.com/kb/standard-recording-output-guide/).

For simultaneous YouTube and Twitch output, [Aitum Multistream](https://obsproject.com/forum/resources/aitum-multistream.1991/)
1.1.0 is installed on this machine. OBS loaded it successfully. Open Docks →
Aitum Multistream → settings → Main Canvas → Add Output → Twitch. Enter
your Twitch stream key directly in OBS, then create the output and save.
Keep stream keys private. The YouTube output remains the built-in OBS stream.
Start the Twitch output from the Aitum dock when you are ready to broadcast.
Follow the [Twitch simulcasting guidelines](https://help.twitch.tv/s/article/simulcasting-guidelines?language=en_US).
Automatic recording when streaming has been enabled in OBS. Local recording
is sufficient for highlight discovery.

### TikTok and Instagram Live

Aitum Multistream is GPL-2.0 and has no required subscription. Add a TikTok
output when TikTok provides your account with an RTMP server and stream key.
The plugin cannot grant LIVE or stream-key access. Instagram Live Producer
provides a stream URL and key for eligible accounts. Add an Other Service
output using those values. Instagram may require starting the broadcast in
Live Producer after the preview appears.

Instagram currently requires a public account with at least 1,000 followers
to start a Live. See [Instagram's guidance](https://srt.facebook.com/help/instagram/292478487812558/).
For vertical layouts, consider the separate open-source
[Aitum Vertical](https://obsproject.com/forum/resources/aitum-vertical.1715/)
or its combined Stream Suite. Configure a vertical scene before sending it.
Each direct destination uses upload bandwidth. Extra encodes can add GPU/CPU
load. Metricool's API plan and any hosting costs are separate.

Use **Manage stream feeds** on the review page to add your owned VOD feeds.
You can also add them to `feeds` in the local config.
Use entries of the following form with your actual channel URLs.

```json
[
  {"platform": "youtube", "url": "https://www.youtube.com/@YOUR_HANDLE/streams"},
  {"platform": "twitch", "url": "https://www.twitch.tv/YOUR_HANDLE/videos"}
]
```

The bundled `.yt-venv` supplies yt-dlp when present. Otherwise install
`yt-dlp` in your Python environment or set `ytdlp_python` to its Python
executable. Feeds are checked every 15 minutes by default. Configure one
platform per broadcast to avoid duplicate footage from simulcasts. Private
or unavailable VODs require appropriate access. Local files and remote VODs
are tracked separately.

## Review and editing

The scanner considers the complete recording. It combines audio activity,
sampled scene changes and local Whisper speech cues to propose ranges.
The existing cached Whisper checkpoint is used when available. Install
`openai-whisper` and set `whisper_model` to a local checkpoint if needed.
The tool never downloads a checkpoint automatically. Without a model,
the ledger records that selection used activity cues. Selection quality
requires review.

For semantic or visual ranking, configure a local Ollama model under
`ollama_model`. Set `ollama_vision` to true with a vision-capable model to
include three sampled frames per candidate. This can take substantial time.
The default endpoint is `http://127.0.0.1:11434`. No cloud model is called.

Exports use 1080×1080 stretch and ClipForge's MiMITA intro/outro logo.
Open **Manage approved music** and select only tracks you have rights to use.
The renderer chooses randomly from those tracks at 0.25 gain. With no
approved tracks it adds no music. Original stream audio remains present, so
review it for copyright issues too. In the review
page, enter optional scrolling text, change the post title, or select no
music. Save and render again after changing the text or music. Approve a
preview before scheduling. The original recording remains unchanged.

## Metricool

The default configuration never posts automatically. Use **Metricool settings**
on the review page to choose networks and media hosting. Configure the intended
brand in the local config before scheduling. Metricool's
[API guide](https://help.metricool.com/basic-guide-for-api-integration-r97af)
describes its Advanced/Custom plan requirement and account identifiers.
Set the environment variables named in the config on the machine running
the command. For the scheduled task, enter values privately using

```powershell
& .\content\videoeditorcmd\automation\stream-watcher-task.ps1 -ConfigureSecrets
Stop-ScheduledTask -TaskName 'MiMITA Stream Highlights'
Start-ScheduledTask -TaskName 'MiMITA Stream Highlights'
```

The prompts hide input and Windows encrypts saved values for the current
user on this machine. Enter keeps existing values. Never put tokens in the
repository or chat. Terminal environment changes do not reach a running task.

`media_put_base` must be an HTTPS endpoint accepting PUT of a video at
`BASE/filename.mp4`. `media_public_base` must serve those files through
stable public HTTPS URLs that Metricool can retrieve. The optional
`MIMITA_MEDIA_TOKEN` is sent as a bearer token to the configured upload
endpoint. Use hosting you control and intend to expose these exports on.
For YouTube set `network_data.youtube.madeForKids` to the correct boolean.
For TikTok set `network_data.tiktok.privacyOption` to the intended value.
Select networks in `metricool.networks`, for example
`["instagram", "tiktok", "youtube"]`.

The review page schedules an approved clip at the UTC time you enter.
To enable unattended scheduling, set `auto_schedule` to true after
configuring the brand, hosting and networks. The daily target defaults to
seven clips per UTC day. Slots are spread across the day and excess approved
clips roll forward. The delay is in minutes. A shortage of good footage leaves
slots empty. One clip sent to three networks counts as one clip.
Check the review page and Metricool for results. A timeout
after submission leaves the clip uncertain and never retries it automatically.
Check the planner and use `link-post` with the confirmed post ID to reconcile.
Publication is recorded only when network status and public links confirm it.
For Discord announcements, configure the signed event bridge described in
`docs/operations/social-discord-events.md`. Instagram and TikTok confirmations
are forwarded by default. YouTube already has its own announcement worker.
TikTok's publishing guidelines discourage branding and watermarks, so review
the MiMITA intro/outro before using it on TikTok.

## Commands and evidence

```powershell
python content/videoeditorcmd/main_stream.py scan
python content/videoeditorcmd/main_stream.py scan --file "C:\Users\guita\Videos\Replay 2026-12-23 18-01-11_8mb.mp4"
python content/videoeditorcmd/main_stream.py serve
python content/videoeditorcmd/main_stream.py list
python content/videoeditorcmd/main_stream.py ledger
python content/videoeditorcmd/main_stream.py retry CLIP_OR_SOURCE_ID
python content/videoeditorcmd/main_stream.py refresh CLIP_ID
```

`ledger` outputs sources, candidates, decisions, errors and events as JSON
for AI tools. SQLite is stored in `ledger.sqlite3` for direct inspection.
`scan --no-render` discovers and analyzes without exporting. Use
`--config PATH` before the command to select a different configuration.
The review server binds only to 127.0.0.1. It is intended for the local user.
