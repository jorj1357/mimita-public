# issue-7806d96938fd: Automate MiMITA stream highlights into Metricool

## Human report (verbatim, immutable)

> need to auto get clips from streams and post them to mettricool like  idk how but i think somethign combo with AI 
> ai video editor bc u can  run commands and stuff nad go into the browser and click buttons for me  or uplaod or etc scheduleing etc 
> 
> i want to do that  for mimita content things  that wouldb e suepr helpful and huge


## Agent suggestion

### 2027-01-01T00:03:28.376Z — mimita-stream-clips

Observed: content/videoeditorcmd/main_heartbeat.py prompts for source and manually confirms browser publishing; existing RenderPlan and FFmpeg can be reused. Metricool getBrandSettings returned UNAUTHORIZED (oauth_client_changed). Proposed: ingest authorized VODs or OBS files, rank candidate moments with transcript plus visual signals, render vertical previews, then send approved clips to Metricool. Ask source and review versus automatic scheduling policy before implementing. Verify one source end-to-end and deduplicate by source and time range.

## User context

### 2027-01-01T00:10:10.012Z — mimita-stream-automation

<!-- user-context:ctx-84f9f2100280 -->
Context: `ctx-84f9f2100280`
Source reference: `codex-session-251144ea5fb9-user-1`

```text
i stream to uouutube but i want to do  stream => uoutube and twitch too 

and then i want to get those and clip funny moments

i do that like i do the replay hotkey and then it puts them in teh videos folder "C:\Users\guita\Videos\Replay 2026-12-23 18-01-11_8mb.mp4" stuff like this 

then u would just drag and drop into clip forge and do cmds like 

1:1, stretched, put a random music at 0.25x volume from the approved list of musics bc there is like random musics u might put or no music at all bc copyright, ask me wahtever text we could put on the screen for scrolling text if any, auto intro/outtro mimita.fun logo gif thing , export, put into metricool and schedule, track all this in idk some datbase taht is ez for ai to see and for me to see etc  i want toahve that flow

i wish itd be like  i just stream and u can find interesting parts of the stream automaticallt that arent just 30 sec or me clipping it
```

## Assignment

### 2027-01-01T00:10:10.271Z — mimita-stream-automation

Owner: mimita-stream-automation

## User context

### 2027-01-01T00:34:43.048Z — mimita-stream-automation

<!-- user-context:ctx-7544cbd8f069 -->
Context: `ctx-7544cbd8f069`
Source reference: `codex-session-251144ea5fb9-user-2`

```text
can we get like also tiktok streaming and instagarm live is that a thing
does this cost  ? things to run  the multi stream 
how can we do multi stream like open source if it costs
```

## Agent suggestion

### 2027-01-01T00:34:45.633Z — mimita-stream-automation

Implemented local stream watcher, review dashboard, explicit music allowlist and Metricool scheduling adapter. Real replay rendered and review routes verified. Metricool and social publication remain unverified until account configuration. OBS auto-record enabled and Aitum Multistream loaded; Twitch key and other platform eligibility remain user-controlled. Direct multistream is free software with bandwidth and encoding costs.

## User context

### 2027-01-01T00:53:08.658Z — mimita-social-events

<!-- user-context:ctx-7d2c77df9be0 -->
Context: `ctx-7d2c77df9be0`
Source reference: `codex-social-events-20270101-user-1`

```text
what now?  how to like test it

and mimita posts to tiktok or instagram or uoutube = in mimita discord an update is pushed
and updates for mimtia game si pusehd to discord too 

mimtia uploaded a tiktok  , instagram post/reel, uoutube short etc, uoutbe video  uoutube livestream, twtich livestream started, etc etc
watch stream on twitch or uoutube or tiktok or instagram mabye idk 
etc etc 

how to do that stuff  like  i stream 1 thing and then it turns itno  like multiple platforms and multiple clips and stuff

i want to do  like 
i want todo like 7 clips a day indefinitely and mkae that not liek a big deal or problem 
but ew dont have to i think 
but that wouldb e cool
```

## Context

### 2027-01-01T00:53:09.198Z — mimita-social-events

evidence: {'text': 'Local daily UTC slot queue, signed social event bridge and Twitch live worker implemented. Tests use mocked network; live delivery remains unverified.'}
context_id: ctx-7d2c77df9be0

## Agent suggestion

### 2027-01-01T00:53:10.034Z — mimita-social-events

Seven clips per UTC day are reserved when source footage exists. Instagram/TikTok confirmed publications can be forwarded to Discord, while existing YouTube and release workers retain ownership. Platform access and production configuration remain open.
