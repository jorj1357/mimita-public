# Custom YouTube Discord announcement embeds

- Session ID: session-6f973e5aef21
- Owner: codex-youtube-embeds
- Date: 2026-12-27 UTC
- Status: Local implementation validated, activation pending

# Decision record

## R-YOUTUBE-DISCORD-01

- Problem and observed evidence: The existing Carl-bot message contains a link. The public Atom URL returned an empty static feed during investigation.
- Option 1: Continue with Carl-bot placeholders. Rejected because they do not supply the requested title and publication time.
- Option 2: Poll the YouTube Data API from the existing website service and send a dedicated Discord webhook embed. Chosen.
- Why this option: The API supplies publication metadata, and a small persistent ID file avoids a database migration.
- Falsifiable check: A new public upload produces one confirmed message with its title, thumbnail, local Discord timestamp and UTC ISO time; a restart produces no repeat.
- Rollback: Disable the worker and restore the Carl-bot notification.
- Durable decision: docs/specs/website/youtube-discord-announcements.md

# Specification review

docs/skills/spec-behavior-review-v1.md was applied. The link-only notification
lacked the requested metadata. R-YOUTUBE-DISCORD-01 owns the new worker.
Live delivery and human notification acceptance remain unverified.

# Exact changes

The following new files had no prior text. Their complete contents are additions.

## `docs/specs/website/youtube-discord-announcements.md` lines 1–98

Selected verbatim additions:

```text
# YouTube Discord announcements

## Purpose and scope

```

## `website/server/youtube-announcements.js` lines 1–199

Selected verbatim additions:

```text
// Owner spec: docs/specs/website/youtube-discord-announcements.md#r-youtube-discord-01
import { readFile, writeFile, rename, unlink } from "node:fs/promises"
import { isAbsolute } from "node:path"
import { randomUUID } from "node:crypto"
```

## `website/server/youtube-announcements.test.js` lines 1–88

Selected verbatim additions:

```text
import test from "node:test"
import assert from "node:assert/strict"
import { mkdtemp, readFile, rm, writeFile } from "node:fs/promises"
import { tmpdir } from "node:os"
```

## `docs/operations/youtube-discord-announcements.md` lines 1–52

Selected verbatim additions:

```text
# Operate YouTube Discord announcements

The website API runs one optional worker. It checks the MiMITA uploads
playlist every five minutes and sends a custom embed to a dedicated Discord
```


## `website/server/server.js`

Line 1, previously absent, added

```js
import { startYoutubeAnnouncements } from "./youtube-announcements.js"
```

Line 1653, previously absent, added

```js
    startYoutubeAnnouncements()
```

Existing unrelated bug-mirror changes were preserved.

# Validation

- `node --test website/server/youtube-announcements.test.js` passed 4 tests.
- Node syntax checks passed for the worker and server.
- `npm test` failed across the website suite. The admin test showed
  PostgreSQL connection refused on localhost:5432. Other unrelated assertions
  also failed. The focused worker tests passed.
- No production webhook or YouTube API key was configured locally. No real
  Discord message was sent. The worker defaults to disabled.
