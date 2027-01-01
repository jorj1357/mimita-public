# Social Discord events

## Scope and owners

Announce confirmed MiMITA social publications to Discord. ClipForge owns local
clip selection and Metricool status; the website owns Discord delivery.
Existing YouTube upload/live workers and the release publisher retain their
own announcements. Do not enable two owners for the same publication.
Platform-native posts or live events need a trusted producer with verified
platform access. An RTMP connection alone does not prove a broadcast is live.

## R-SOCIAL-DISCORD-01

An opt-in website endpoint accepts signed events from a trusted producer.
Accept only allowlisted platform URL hosts and supported event kinds. Verify
the HMAC over timestamp and raw JSON within five minutes. Persist an event
before acknowledging it. Retry pending Discord deliveries after restart and
record confirmed message IDs. One website worker owns each state file.
Never log secrets or webhook URLs. A crash after Discord accepts a message
and before the state save can duplicate delivery.

Good events include social.event.accepted and social.event.sent. Bad events
include social.event.failed. The falsifier is a repeated event producing a
second message during healthy operation, or a scheduled-only clip being
announced as published. Separate existing release announcements remain owned
by the release publisher.

## Decision log

2027-01-01, context codex-social-events-20270101-user-1. Reuse the website
for Discord delivery and ClipForge's verified publication status. The creator
wants daily clips and announcements across platforms. Platform-native events
require a separate authorized producer and are not inferred from schedules.
