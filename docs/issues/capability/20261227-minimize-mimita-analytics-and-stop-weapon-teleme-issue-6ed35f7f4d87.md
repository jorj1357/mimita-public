# issue-6ed35f7f4d87: Minimize MiMITA analytics and stop weapon telemetry

## Human report (verbatim, immutable)

> i thin kwe dont need to track what weapon was used i think we should track lik enothing almost


## User context

### 2026-12-27T16:07:08.865Z — codex-vps-audit

<!-- user-context:ctx-b3917c7b30a1 -->
Context: `ctx-b3917c7b30a1`
Source reference: `codex-desktop:01a2b53b-5125-7103-8e9b-8bebb4c45e12:analytics-backups`

```text
what oes analytics track like exactly? i thin kwe dont need to track what weapon was used i think we should track lik enothing almost , not much that i  tihnk i could get 

it feels ick to have that data its not that big a deal 

whats turnserver? 
where is our database backups ? or vps backups? do we have that enabled and going to google drive and stufff?

how to get rid of the things that we ont need in the vps like total, like all gameplay code is not in the vps
```

## User context

### 2026-12-27T16:24:04.999Z — codex-privacy-ops

<!-- user-context:ctx-10a9cc7a3edd -->
Context: `ctx-10a9cc7a3edd`
Source reference: `codex-desktop:privacy-ops-20261227-1615`

```text
yes i think w can pause wepaon used, map loaded, session started, session start/edned, outfit editor opened, settings opened

Just keep liek acc creation page visits and crashes like what crashing
adn crashes go to mimita discord server not just the database

coturn can we pause the logs of it too? adn not even liek us it? then get rid of its logs and stuff

how to get it to work the googel drive thing like auto push the dabase to the contact@ravgrowth.com google account drive thing storage

i agree no game code

so what next?

and this is all to do like discord things like content notifiacitons? and othert stuff?
```

## Attempt

### 2026-12-27T16:31:05.592Z — codex-privacy-ops

Source: build (build-request-83ac4cdac058:requested)
Hypothesis: Verify minimal analytics and crash reports
Result: unknown
Files: src/analytics/analytics-events.cpp, src/analytics/analytics-events-impl.cpp, src/analytics/analytics-consent.cpp, src/analytics/analytics-manager.cpp, src/debug/crash-handler.cpp
Build: build-request-83ac4cdac058 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T16:39:25.406Z — codex-privacy-ops

Source: build (build-request-f24d88870628:requested)
Hypothesis: Require new consent for Discord crash delivery
Result: unknown
Files: src/analytics/analytics-config.cpp
Build: build-request-f24d88870628 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T16:53:43.039Z — codex-privacy-ops

Implemented local minimal analytics and consent-gated crash routing. DLL generation 1649 published successfully; postmortem .dev/build-timings/game-dll-20261227T165218610497Z-b79569.json (33.832s, 2 compiled, no errors). Website crash tests and frontend build pass. Live website activation is pending the documented isolated release path and secret staging. Private #crash-reports and MiMITA Crash Reports webhook created; moderator access verified. A full encrypted PostgreSQL archive was uploaded to the verified contact@ravgrowth.com Drive account and downloaded byte-for-byte; daily systemd timer enabled. Recovery keys stored in Windows Credential Manager and VPS rclone config. Coturn routine logging is configured for /dev/null using reviewed commit 8c057a72548c00d0e3204a48ff9ec932d5a49a92; restart skipped because an active relay socket was observed. Archived syslog Coturn lines were removed while retaining unrelated lines. Legacy monorepo and active mixed logs preserved. End-to-end crash delivery and isolated restore remain unproven.

## User context

### 2026-12-27T16:53:52.806Z — codex-privacy-ops

<!-- user-context:ctx-2e5765d709e4 -->
Context: `ctx-2e5765d709e4`
Source reference: `codex-desktop:privacy-ops-webhook-approval-20261227`

```text
Create private channel and webhook
```

## User context

### 2026-12-27T17:48:57.226Z — codex-privacy-followup

<!-- user-context:ctx-533d01ca7fe8 -->
Context: `ctx-533d01ca7fe8`
Source reference: `codex-desktop:privacy-followup-20261227`

```text
camn u do the next in progress things
```

## Agent suggestion

### 2026-12-27T18:15:03.528Z — codex-privacy-followup

Live proof 2026-12-27: labeled crash event returned 202 accepted=1 after Discord delivery; sampled weapon/map/session/settings events returned accepted=0, page visit accepted=1. Coturn quiet restart verified with listener on 3478 and no routine entries in subsequent sample. The webhook was staged root-only; its value was not recorded. Legacy checkout and historical analytics retained.

## User context

### 2026-12-27T18:15:14.417Z — codex-privacy-followup

<!-- user-context:ctx-3858bfd81319 -->
Context: `ctx-3858bfd81319`
Source reference: `codex-privacy-followup-webhook-message`

```text
[Discord webhook credential redacted] can u do that?
```
