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
