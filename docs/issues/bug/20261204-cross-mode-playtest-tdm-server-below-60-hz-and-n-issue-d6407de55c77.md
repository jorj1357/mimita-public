# issue-d6407de55c77: Cross-mode playtest: TDM server below 60 Hz and NPC behavior regressions

## Human report (verbatim, immutable)

> The cart isn't there. Like the cart is still jittering. It's not like a perfectly smooth movement of the cart. So it needs, it needs to like, we need to focus super hard on perfect smoothness of all these things, like investigating why NPCs are, number one, why the server isn't at 60 hertz performance? Like I don't know what, I'm not really sure what could be, what could be going on aside from maybe the new NPC navigation, but the navigation didn't really, we're seeing right now the NPCs that on Namita pipes map, they're not really going for the cart at all. They're just kind of, they just spawn like where the cart, where the map ends, like where the cart is supposed to end up at the end of the map. But they're supposed to be rushing towards the cart. And then I can go into probably fun Counter-Strike mode and test NPC behavior there on Dust 2 Siberian. And we're gonna wait for the server to load. I also haven't restarted my computer in I think like maybe a day or two. So I don't know how much that relates. I know it relates somewhat because after I restart my computer, some issues like random performance issues, they just go away. Also arm jittering and animation jittering is still like a problem. Like the physical, like my own character body. I don't know why it's, like you can tell each position that it's at. It's not like a smooth just going from here to there. Like even the weapon itself, it's smooth. Like it used to be a separation between the weapon being not smooth and the body. Like the weapon was smooth, but the body wasn't. Now it's both of them. So I mean, at least there's a change there, but it needs to be like 100% smooth. And Fun Counter-Strike, the issue is Counter-Strike NPC, the Counter-Terrorist NPCs are supposed to go to either site, like immediately, like half and half so that you can see, okay, I don't know where the terrorists are gonna go, but since we're both split across both the sites, like five of us are at A, five of us are at B, someone's gonna see the NPCs somewhere. Like they're gonna see the enemies and then they're gonna be able to, they're gonna be able to go defend. Like right now, like I don't know, like it's plant, they're planting the bomb right now and it's visible. If it's visible to me, I think it should be visible to everybody in the, like all, every NPC. But we have like commits with working behavior and stuff. So we just need to look at the, like probably Git history about how it works and stuff so that we can get like the working version of NPCs in the current version. And then we need, once we get it working, we need to figure out what we're doing that makes it stop working and then stop doing that. Because I don't know what, like every time we edit something to do with NPCs, it's like server performance goes down to like five or ten hertz. And then you need like a whole separate task of figuring out why that happened. And then like fixing it. And maybe we think we might have like dead code or like a lot of, a lot of code that's just like sitting there. It just says like to do delete or to do get rid of it. It's deprecated, stuff like that. I don't know. Okay, that was fun Counter-Strike review. NPCs need better behavior there. And then probably team deathmatch as like a baseline on the same Dust 2 map. Server's loading is really slow. Like we're on establishing connection. Once it gets to six seconds, then it just times out. Like I don't, like I wish it would, I wish it would stick around for like, like 60 seconds. Because it might take a longer time to start the server. But I also think it's a problem on our end that the server takes so long to start in the first place. So we need to figure out why the server takes so long to start and then like make it not do that. But now we're in team deathmatch five versus five. The chainsaw boss monster, that monster, like their body, it's like you can only, you can't damage them with the revolver, I think. So I don't know what's wrong, like what kind of triangle like checks are going on. But I think we could do with better, like if your, if your actual avatar is bigger, then you'll have a, then you have a bigger hitbox. Like instead of, also I think the NPCs are using a different weapon set than me. Like they have the, they have the projectile rifle and like the big shotgun. And the big shotgun does like a hundred times the damage of the normal shotgun. So I, it's like it's not really fair. I don't know how they got a different weapon set than me. And we, I think we could do with like easier methods of changing the difficulty of a given NPC or like all NPCs in a game because the elite NPCs, it is nice to have them be really difficult, but it's also really, it's difficult. So like you're gonna, it's gonna end up being somewhat like a real game. So if a real game is difficult like this, like if this is as good as NPCs are gonna get, then, or this is as good as a player could be, then I think we need to do some tweaking to make the game fun, like even if you're dying over and over. Like some kind of weapon, like probably like melee or if you die like three times in a row, you can give them like a special tip or something. Or NPCs could just have like more inaccuracy in their aim. I'm not really sure. But definitely performance, like I can just feel the, yeah I'm at 56, 69, 67, 61 average frames per second. And I like, I closed everything else. We're not really under, I think we're not under resource pressure. Oh, well we're at 93% CPU usage and 96% memory usage. So, and a lot of those are Bun tasks by OpenCode. It's just like a bunch of little, I don't know what those are. I asked it, why does that stuff happen? And it said like, I don't know, just don't close them. And then it just, it just keeps happening. So I don't really know why that's an issue. I think it's because we have that agent wake thing. Like it'll just wake up a new agent. But I can't even see the chat with the agent. So I don't know where it is or if it's even doing anything or if it is doing something, what is it doing? So we need to investigate that. And performance, I think is partly because resource pressure and because I haven't restarted the computer. But we could always do with better performance. Server Hertz isn't 60 hertz like fixed. It's like 45, 46, 33, 42. And I still don't have that actual thing. And NPCs in team deathmatch are supposed to be rushing like directly to each other. I think they should know where each other are like all the time and they should all move as one unit. So you should get fights that are like, it's like, it's like five versus five constantly. Same with payload. Like payload, I think defenders and attackers should constantly be going directly to wherever the cart is all the time. Like they should move as fast as they possibly can. And combine all the different movement techniques because we made it so they can bunny hop and rocket jump and stuff. We need to make it so, and maybe decide on what is good enough for a new release because I don't know. I want to make it so at least every new release has like, it's just a little, it's better than the last one and more consistent, more fun, more of a game, more of a nice package all in one product instead of like a thing you got to figure out the configuration files and stuff. Like if you want to edit something, it's simple and it's probably in the game itself. So that might relate to the code editor or terminal or something, like making a more interactive, more powerful terminal. Like any JSON file that you would edit, make it so you can edit those in the game and it counts. Like it writes to the actual file so that it's like settings. Like if you edit settings in the game, then you'll, you're editing the actual JSON file for nice pre-packaged, nice experience to just give them and then they can just have fun with it. There's no like setup and stuff needed. Okay


## Agent discussion and suggestions

### 2026-12-04T15:05:29.999Z — codex-playtest-followup

Message: `msg-d8f2eb2b8ff0` (question)

Subject: Cross-agent ownership signal

I see uncommitted edits in src/network/server-npcs.cpp and src/npc/npc-navigator.cpp while the creator reports TDM/Payload/FCS navigation regressions and slow server startup. Are these paths owned by you, and which issue/build/run should this report link to? I will leave your files and processes untouched.

Sender: codex-playtest-followup
Paths: src/network/server-npcs.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-04T15:05:30.419Z — codex-playtest-followup

Message: `msg-5fc603ec3a34` (question)

Subject: Cross-agent ownership signal

I see uncommitted edits in src/network/server-npcs.cpp and src/npc/npc-navigator.cpp while the creator reports TDM/Payload/FCS navigation regressions and slow server startup. Are these paths owned by you, and which issue/build/run should this report link to? I will leave your files and processes untouched.

Sender: codex-playtest-followup
Paths: src/network/server-npcs.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-04T15:05:30.825Z — codex-playtest-followup

Message: `msg-cf2f80f12b83` (question)

Subject: Cross-agent ownership signal

I see uncommitted edits in src/network/server-npcs.cpp and src/npc/npc-navigator.cpp while the creator reports TDM/Payload/FCS navigation regressions and slow server startup. Are these paths owned by you, and which issue/build/run should this report link to? I will leave your files and processes untouched.

Sender: codex-playtest-followup
Paths: src/network/server-npcs.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-04T15:05:31.159Z — codex-playtest-followup

Message: `msg-f25b287f1ae0` (question)

Subject: Cross-agent ownership signal

I see uncommitted edits in src/network/server-npcs.cpp and src/npc/npc-navigator.cpp while the creator reports TDM/Payload/FCS navigation regressions and slow server startup. Are these paths owned by you, and which issue/build/run should this report link to? I will leave your files and processes untouched.

Sender: codex-playtest-followup
Paths: src/network/server-npcs.cpp

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Context

### 2026-12-04T15:09:10.575Z — codex-playtest-followup

evidence: {'build_status': 'published_stale', 'bun_processes_in_sample': 0, 'host_logical_cpus': 12, 'host_physical_memory_bytes': 16802918400, 'journal_gap': 'no journal for user-reported TDM server; no exact tick/FPS values independently confirmed', 'observed_host_memory_used_pct': 94.9, 'observed_processes': [{'cpu_machine_pct_5s': 7.06, 'journal': 'unavailable', 'launch_mode': 'team_deathmatch', 'launch_npcs_arg': 1, 'map': 'dust2cyberiav4', 'pid': 16928, 'role': 'unverified TDM server'}, {'build_id': '2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f', 'cpu_machine_pct_5s': 11.38, 'journal': 'logs/2026-12-04/20261204_143456/client-01/events.jsonl', 'pid': 17596, 'role': 'client in agent-owned NPC Dev RL run 20261204_143456'}, {'cpu_machine_pct_5s': 1.56, 'journal': 'logs/2026-12-04/20261204_143456/server-01/events.jsonl', 'pid': 23584, 'role': 'server in agent-owned NPC Dev RL run 20261204_143456'}, {'cpu_machine_pct_5s': 3.07, 'pid': 17680, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 2.99, 'pid': 3664, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 1.67, 'pid': 33788, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 1.59, 'pid': 33652, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 1.38, 'pid': 22388, 'role': 'OpenCode process; exact task unknown'}], 'observed_total_cpu_pct_5s': 82.5, 'pending_batch': True, 'sample_utc': '2026-12-04T14:55Z', 'source': 'user report plus read-only process inventory; no matching runtime journal for TDM PID 16928', 'user_reported_fps': [56, 69, 67, 61], 'user_reported_host_cpu_pct': 93, 'user_reported_memory_pct': 96, 'user_reported_tdm_server_hz': [45, 46, 33, 42]}

## Agent suggestion

### 2026-12-04T15:09:11.049Z — codex-playtest-followup

Read-only history comparison: user-labeled commit 64d53b22 is titled NPC JUGGERNAUTH HORDE working just bad server performance but wokring 100 npcs. Later commit 40340383 is explicitly titled untested npc techinques and surve the disastersss. Between those commits, src/network/server-npcs.cpp changed by 141 added lines and src/npc/npc-navigator.cpp by 366 added lines (400 insertions, 107 deletions total across both). The working tree currently also has uncommitted changes in both files; dev-loop status showed them in a pending batch while the latest published artifact was stale. This provides a candidate behavior baseline and a later change window, but it does not identify which subchange caused the Payload/FCS/TDM reports and the commit title is not runtime proof. A bounded owner review should compare these two revisions and then validate the same user-driven scenario on a pinned build.

## Context

### 2026-12-04T15:09:59.277Z — codex-playtest-followup

evidence: {'build_status': 'published_stale', 'bun_processes_in_sample': 0, 'host_logical_cpus': 12, 'host_physical_memory_bytes': 16802918400, 'journal_gap': 'no journal for user-reported TDM server; no exact tick/FPS values independently confirmed', 'observed_host_memory_used_pct': 94.9, 'observed_processes': [{'cpu_machine_pct_5s': 7.06, 'journal': 'unavailable', 'launch_mode': 'team_deathmatch', 'launch_npcs_arg': 1, 'map': 'dust2cyberiav4', 'pid': 16928, 'role': 'unverified TDM server'}, {'build_id': '2026-12-03T23:03:43.407242Z:7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f', 'cpu_machine_pct_5s': 11.38, 'journal': 'logs/2026-12-04/20261204_143456/client-01/events.jsonl', 'pid': 17596, 'role': 'client in agent-owned NPC Dev RL run 20261204_143456'}, {'cpu_machine_pct_5s': 1.56, 'journal': 'logs/2026-12-04/20261204_143456/server-01/events.jsonl', 'pid': 23584, 'role': 'server in agent-owned NPC Dev RL run 20261204_143456'}, {'cpu_machine_pct_5s': 3.07, 'pid': 17680, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 2.99, 'pid': 3664, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 1.67, 'pid': 33788, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 1.59, 'pid': 33652, 'role': 'OpenCode process; exact task unknown'}, {'cpu_machine_pct_5s': 1.38, 'pid': 22388, 'role': 'OpenCode process; exact task unknown'}], 'observed_total_cpu_pct_5s': None, 'pending_batch': True, 'sample_utc': '2026-12-04T14:55Z', 'source': 'user report plus read-only process inventory; no matching runtime journal for TDM PID 16928', 'user_reported_fps': [56, 69, 67, 61], 'user_reported_host_cpu_pct': 93, 'user_reported_memory_pct': 96, 'user_reported_tdm_server_hz': [45, 46, 33, 42], 'observed_total_cpu_pct_snapshot': 82.5, 'observed_total_cpu_sample_utc': '2026-12-04T14:59:57Z', 'observed_total_cpu_sample_window': 'last one-second Processor counter sample; not a five-second average', 'per_process_sample_utc': 'approximately 2026-12-04T14:55Z; exact endpoints were not retained', 'observed_host_memory_sample_utc': 'approximately 2026-12-04T14:55Z'}
