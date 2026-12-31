# issue-c658bdbc80f1: Connect MiMITA friends, game presence and opt-in release pings

## Human report (verbatim, immutable)

> yes, seamless end user updates  and also social coneciton like disocrd integration into mimita and  friends on mimita matbe?


## Agent suggestion

### 2026-12-24T17:44:01.000Z — codex-update-social

Local phase adds website-only friend activity, account-persisted Stable/Unstable in-site release notices, and tests against in-memory PostgreSQL. Three focused tests pass and website build passes. Discord OAuth linking, per-user Discord pings, authenticated game presence, and play deep links remain open. Migration 010 has not been deployed.

## Agent suggestion

### 2026-12-27T02:11:55.941Z — codex-discord-planning

User requests in codex-discord-20261227:3 and :4 add Discord Rich Presence, discoverability, possible in-game friends, and exploration of centralized storage efficiency and ethical monetization. User also wants opt-in role streamer notifications for both Twitch and YouTube (context :1 and :2). Reuse accepted website friendships where applicable; authenticated short-lived gameplay presence needs separate design. Keep streamer registration voluntary and assess YouTube live detection and quotas. Discord server discovery and game activity recognition are distinct. No central architecture or monetization choice has been approved.

## User context

### 2026-12-27T15:41:26.925Z — social-flow-assessment

<!-- user-context:ctx-b8331e9747c9 -->
Context: `ctx-b8331e9747c9`
Source reference: `codex-social-flow-01a2b827-user-1`

```text
1. start server in game = if u have role, get noitifcation that a new server online so u can play

2) open mimita = auto check for latest version, press AS LITTLE Buttons as possible to get new version

3) mimta as game plauing in status  or claim game on discord

4) idk what else

How much of this we have right nwo? how to do all this so that its like social connection stuff
```

## Agent suggestion

### 2026-12-27T15:41:56.415Z — social-flow-assessment

Source audit for ctx-b8331e9747c9: coordinator-server/server.js announces ICE room starts via configured webhook, with no role mention in payload; in-game server-browser detects new listings. engine-tick.cpp constructs a JOIN callback but pushes without passing it, so K/click action is not attached to this notice. Launcher stage1 checks and stages verified releases automatically, but config/distribution/trusted-keys.json and launcher/trusted_keys.generated.h contain no production trusted keys; production managed path requires trust. Website friends reflect website activity; authenticated gameplay and Discord linking remain open. Discord Social SDK Rich Presence needs a registered application and connected client. Recommend opt-in role announcements, actionable in-game join, signed release rollout, then optional presence and friend invites. Source inspection only; deployment and live behavior unverified.

## User context

### 2026-12-27T15:56:17.882Z — social-flow-followup

<!-- user-context:ctx-930663f29297 -->
Context: `ctx-930663f29297`
Source reference: `codex-social-flow-followup-user-1`

```text
so what should we do first 

also for contetnt like

bc i do the streams for it, replay clip, edit and post thru  the scripts here  

but taht is separate, this is more like

discord focused

how to do that? 

mimita gets discord presence sdk

and

in mimita = u casn see like

these people from discord are online like ur discord friedns are online

and ur mimita friends actual friends online

but that storage?  usage

but no its just a  field, user ID 1 friends with user ID 2

so the end user sees

1. mimita discord = get a role = i get notified whenever someoen makes a game or wants to play
2. someoen in mimtia = get notificaiton whenevr a new server starts = press J to join = test this and prove it works over and over  thru bad connection things too 
3. plauing mimita actively and update detected = check github unstable branch or whatever branch they picekd, stable or unstable, unstable is what i push things to , e.g. unstable = a new unstable version is here! i think auto download if its enabled, else go to settings disable it  but we need to maek the gui thru lua i think .

that update things idk the flow

do we ahve that workign
```

## User context

### 2026-12-27T19:43:07.347Z — codex-discord-presence

<!-- user-context:ctx-039ba9f28e9f -->
Context: `ctx-039ba9f28e9f`
Source reference: `codex-discord-presence-user-20261227`

```text
so waht do we  do with magic want act as if whaetever we ewant to do is gona wowrk

discord integraton can we do that now?

so i start mimta serevr = it alread 
its in discord righ now
but put roles so thatu get a ping when  it starts

or 
discord presence i tihnk thats super cool
we shoudl do that i tink first

but need to get like 1000 ppl in server? to count as  a game to claim 
what do we do next
```

## User context

### 2026-12-28T03:01:22.428Z — discord-social-integration

<!-- user-context:ctx-ff9f5242c8b0 -->
Context: `ctx-ff9f5242c8b0`
Source reference: `codex-discord-social-01a2b827-user`

```text
we shoudl get  status and join game and discord frineds right now
```

## Agent suggestion

### 2026-12-28T03:03:01.191Z — discord-social-integration

Decision ctx-ff9f5242c8b0: implement Discord status, Join Game and authorized friends together. Target contract is docs/specs/social/discord-integration.md. Official Discord application ID and C++ Social SDK archive are pending user setup via Developer Portal. No SDK integration or live proof claimed. Reuse existing join queue and website friendships; keep private room data and tokens out of logs.

## Attempt

### 2026-12-28T15:34:36.560Z — discord-social-integration

Source: build (build-request-4af852618e72:requested)
Hypothesis: Integrate official Discord desktop presence SDK R-DISCORD-PRESENCE-01
Result: unknown
Files: src/social/discord-presence.cpp, src/social/discord-presence.h, src/engine/whole-game-entry.cpp, external/discord-social-sdk/include/cdiscord.h
Build: build-request-4af852618e72 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-28T15:36:05.207Z — discord-social-integration

Presence build attempt game-dll-20261228T153448671135Z-68c6ca failed because the frozen build snapshot excludes external/discord-social-sdk/include/cdiscord.h. Postmortem .dev/build-timings/game-dll-20261228T153448671135Z-68c6ca.json. Move the single SDK ABI header into the snapshotted src/social tree and retry only the affected translation units.

## Attempt

### 2026-12-28T15:36:26.290Z — discord-social-integration

Source: build (build-request-97332d4787a2:requested)
Hypothesis: Retry presence build with SDK ABI inside source snapshot
Result: unknown
Files: src/social/discord-presence.cpp, src/social/discord-sdk-c.h
Build: build-request-97332d4787a2 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-28T15:40:39.136Z — discord-social-integration

Implemented the desktop presence adapter, SDK installer and release inventory integration for app 1587117401999278202. The official 1.11.25943 archive passed SHA-256 verification. A local packaging fixture rejects a missing runtime and includes the SDK notices. Rebuild is queued after fixing the snapshot header path. Remaining: live Discord profile proof; confidential OAuth exchange and explicit Link Discord UI; SDK grouped friends and unlink/revocation; scoped expiring join reference resolved via queueServerJoin with admission checks; two-account and cold-launch proof. Keep tokens and join secrets out of journals. No connected identity or successful join is claimed.

## Attempt

### 2026-12-28T15:44:27.522Z — discord-social-integration

Source: build (build-request-2ca86fff6a14:requested)
Hypothesis: Verify SDK loading from dev-loop immutable artifacts using explicit sidecar path
Result: unknown
Files: src/social/discord-presence.cpp, src/engine/whole-game-entry.cpp
Build: build-request-2ca86fff6a14 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-28T15:53:33.547Z — discord-social-integration

SDK presence implementation is published in game generation 1692 (build attempt game-dll-20261228T154434607561Z-91d92a). Run 20261228_154839 recorded sdk_loaded and presence.updated success; persisted evidence docs/evidence/discord/20261228-presence.json. This proves SDK submission only. The test stopped after server tick stalls; visual profile and clearing remain unverified. Separate post-build launch verifier failed on truncated dashboard RPC JSON. OAuth linking, Discord friends and Join Game remain unimplemented; spec describes backend secret/redirect setup and scoped join reference through existing admission queue.

## Agent suggestion

### 2026-12-28T16:19:51.860Z — discord-play-together-planning

Scoped follow-up issue-d93a6284563b covers the requested end-to-end Discord play-together experience and live online counts. Reuse existing presence and join work; this follow-up does not close the broader issue.

## Agent suggestion

### 2026-12-30T19:04:01.570Z — social-integration-plan

Context ctx-bf59c405bbac: User asks to extend content alerts to shorts across YouTube, TikTok and Instagram, live streams and opt-in other creators. Existing YouTube upload worker handles public uploads only. Propose provider-specific detection with shared deduplication and delivery, creator consent and role opt-in. Verify real delivery and platform access before claiming coverage.
