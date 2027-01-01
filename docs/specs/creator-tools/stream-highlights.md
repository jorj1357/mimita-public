# Stream highlights

Audience: MiMITA creators and content-tool contributors.
Purpose: turn owned stream recordings and replay saves into reviewable, branded
shorts and track their Metricool scheduling. This does not broadcast streams.
OBS can supply a local recording while the creator streams to YouTube and Twitch.

## Existing owners

ClipForge owns render plans, FFmpeg composition, branding, text and saved music.
The stream command owns discovery, candidate selection and the local SQLite
ledger. Metricool owns actual scheduling and publication status.

## R-STREAM-HIGHLIGHTS-01

Discover finished local recordings and replay files in configured folders.
For configured owned YouTube or Twitch video feeds, discover finished VODs and
download them with the configured downloader. Keep source identity and timestamps.
Never process a file still being written. Deduplicate the same source and overlapping
candidate ranges. Analyze the entire recording without requiring a replay hotkey.
Use audio activity and available speech or visual model evidence to propose
contextual highlights. Explain the selection and distinguish heuristic scores from
model judgments. Do not promise that a candidate is funny.

Render selected ranges using ClipForge at 1080 square with stretch, the MiMITA
intro and outro, optional scrolling text supplied by the creator, and a random
existing approved-library track at 0.25 gain. Silent music is an explicit option;
never substitute an unlisted track. Persist the chosen track and render plan.
Missing branding or selected music blocks export with an actionable error.
The saved music library alone does not establish usage rights. The creator
explicitly approves track IDs in the review page. With no approved tracks,
exports omit added music. Scheduling rejects exports with unapproved music.

Expose sources, ranges, candidates, render state, text, music, errors, review
decisions and Metricool post identity in a local database and review page.
Allow editing text, choosing no music, rejecting, and rendering again. Scheduling
requires an explicit approval and configured brand, networks and future time.
Only mark scheduled after Metricool confirms the post with attached media.
On an ambiguous response reconcile against the planner before retrying.
Publication is confirmed separately using network status and public links.

When unattended scheduling is explicitly enabled, aim for up to seven clips
per UTC day by default. Spread slots through the day and retain excess
rendered clips for later days. Count reservations across restarts, including
uncertain submissions. Never invent clips to fill a quota. Confirmed network
publications may enter the Discord event outbox when configured.

Good events include source.discovered, candidate.selected, clip.rendered and
post.scheduled with source ID, range and output or post ID. Bad events include
source.incomplete, analysis.failed, render.failed and post.uncertain.
Each output must have a valid source range and a readable video. A repeated
scan must produce zero duplicate exports or scheduled posts. Missing model
evidence must be visible in the candidate explanation.

## Decision log

2027-01-01, issue-7806d96938fd and context ctx-84f9f2100280.
The creator wants full-stream discovery alongside replay hotkeys, square
stretched exports, approved music at 0.25, optional scrolling text, MiMITA
branding, Metricool scheduling and a shared human/AI history. Reuse ClipForge
and keep approval before scheduling until the creator configures automation.
A local ledger avoids a second editing format and preserves provenance.

2027-01-01, issue-7806d96938fd. The saved library has no recorded rights
approval. Require an explicit approved-track list and default to no added
music so a random selection cannot introduce unapproved music.

2027-01-01, issue-7806d96938fd. The creator also wants free, open-source
multistreaming to TikTok and Instagram alongside YouTube and Twitch.
Use OBS with Aitum Multistream and account-provided RTMP credentials.
Platform eligibility and vertical layouts remain controlled by each platform
and the OBS scene setup. Direct outputs consume upload bandwidth.

2027-01-01, context codex-social-events-20270101-user-1. Target seven clips
per day when enough good source footage exists. Use persistent UTC slots to
avoid bursts and duplicate scheduling. Announce verified publications through
the website's signed social event endpoint when configured.
