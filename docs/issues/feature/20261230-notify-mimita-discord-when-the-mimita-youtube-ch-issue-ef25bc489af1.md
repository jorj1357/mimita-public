# issue-ef25bc489af1: Notify MiMITA Discord when the MiMITA YouTube channel goes live

## Human report (verbatim, immutable)

> can u log into disocrd and make ti so mimtia discord bot  sends a notifiaciton when  mimita channel live on uoutube


## Agent suggestion

### 2026-12-30T23:45:11.079Z — youtube-live-alerts

Local implementation complete under R-YOUTUBE-DISCORD-LIVE-01. Added opt-in worker, API startup hook, operations guide and focused tests. Six upload/live tests passed, including restart deduplication, retry and invalid state. Discord UI confirmed #content-announcements and existing MiMITA YouTube webhook; no credential was read. Production website env has no YouTube keys or enable flag. No production changes or messages sent. Next: securely provision restricted YouTube Data API key and existing channel webhook, deploy with approval, verify a real public broadcast and opted-in role notification. Search runs every 20 minutes, pending retries every 5 minutes.

## User context

### 2026-12-31T01:05:11.988Z — youtube-live-deployment

<!-- user-context:ctx-2e94443f2a03 -->
Context: `ctx-2e94443f2a03`
Source reference: `youtube-live-keys-request-20261228`

```text
can u do it  like u get the keys ands tuff
```

## User context

### 2026-12-31T01:05:15.682Z — youtube-live-deployment

<!-- user-context:ctx-f7e29b55f7c4 -->
Context: `ctx-f7e29b55f7c4`
Source reference: `youtube-live-recording-warning-20261228`

```text
can u do like a warning before  u do that like assume screen being recorded  showing the keys
```

## Agent suggestion

### 2026-12-31T01:06:18.520Z — youtube-live-deployment

Deployed website release 7ecf340763961c2d243b4c212a4245b58a666372 with live alerts disabled. Local/public readiness and home returned 200. Six focused tests and website build passed; full suite has an unrelated expired VIP fixture. Approved cache and archived journal cleanup restored disk headroom. A Google key was unexpectedly visible in a browser accessibility snapshot; rotate before activation. Credentials remain absent, and live delivery is unproven.

## Agent suggestion

### 2026-12-31T01:06:28.020Z — youtube-live-deployment

Website release 7ecf340 deployed with live alerts disabled. Readiness and home returned 200. Focused tests and build passed; full suite has an expired VIP fixture. Approved cleanup restored disk headroom. A Google key was visible in a browser accessibility snapshot; rotate before activation. Credentials remain absent and live delivery is unproven.
