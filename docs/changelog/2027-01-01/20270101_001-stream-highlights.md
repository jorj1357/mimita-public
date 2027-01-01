# Stream highlights and multistream setup

- Session ID: work-efd493e0d857
- Owner: mimita-stream-automation
- Issue: issue-7806d96938fd
- Status: local implementation verified, external publishing pending

## Changes

Add local recording and owned VOD discovery, highlight ranking, ClipForge
rendering, a review page, a SQLite ledger, and a Metricool scheduling adapter.
Keep approved music explicit and unattended scheduling disabled by default.
Link the stream specification from the video editor specification.

Install Aitum Multistream 1.1.0 in the user's OBS plugin directory and enable
recording when streaming. OBS loaded the plugin. Twitch output creation still
requires the user to enter their stream key directly in OBS.

## Decision record

The existing ClipForge renderer can produce the requested layout and branding.
A separate editor was rejected because it would duplicate that renderer.
The chosen option extends ClipForge with a local review and scheduling ledger.
Why this option: it preserves the existing editing workflow and makes uncertain
submissions and music authorization visible.
Falsifiable check: an owned recording produces a reviewable square export,
and a confirmed Metricool submission produces a single linked planner entry.
The second part remains unverified without authorized API access.
The durable rule and decisions are in
[Stream highlights](../../specs/creator-tools/stream-highlights.md).

## Evidence

- Seven focused tests passed. Local review form submissions persisted settings
  in an isolated temporary configuration.
- A real replay produced a 20.3-second 1080×1080 H.264/AAC export at
  `%LOCALAPPDATA%/MiMITA/stream-highlights/exports/72037b1f70394c10df90.mp4`.
  Sample frames were inspected. No additional music was included.
- The local watcher and review routes were running on port 8765 at verification.
- OBS logged Aitum Multistream 1.1.0 loaded. No broadcast was started.
- Metricool authorization and hosting were unavailable. No posts were sent.
  TikTok and Instagram LIVE access and actual publication remain unverified.

## Files

The new implementation is under `content/videoeditorcmd` and the specification
is `docs/specs/creator-tools/stream-highlights.md`. The linked issue records
the user requests and follow-up evidence.
