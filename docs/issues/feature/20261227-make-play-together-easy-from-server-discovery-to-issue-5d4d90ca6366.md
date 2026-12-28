# issue-5d4d90ca6366: Make play together easy from server discovery to K join

## Human report (verbatim, immutable)

> play together = make this a issue for another agent to look at and total get good, research for the issue to ma ke it so connection and plauing togetehr is simple ez for end user
> and use K bc we have that as it already


## Agent suggestion

### 2026-12-27T16:04:07.660Z — social-issue-handoff

Research plan: first exercise real discovery after initial snapshot, then display, K/click action, transport handshake and authoritative roster. Reuse the existing notification and coordinator owners; correlate room and session IDs across both journals. Existing network.server-announcement.queued is source evidence only. Propose displayed, join_requested, join_result and server-confirmed events only where missing. Test K priority against update prompt, chat and text fields. Use isolated dev-loop clients and local coordinator/webhook to avoid public spam. Run repeated healthy/50 ms/150 ms/loss+jitter/reorder/blackout cases, with separate coordinator outage tests. Mutation checks remove the attached action, swap room code, duplicate a notice or skip server confirmation; acceptance must fail. Preserve run/build IDs, latency, outcomes and journal paths. Related handshake issues issue-91d829eed477 and issue-84b3d602c5ba; social account work issue-c658bdbc80f1.

## Research finding (current_code)

### 2026-12-27T16:05:29.898Z — social-issue-handoff

Finding: `finding-fac4b9597d75` (observed)

Join callback is built but not attached to the public server notice.

Data: {
  "call_chain": "serverBrowserTakeAnnouncements -> construct action -> pushImportant without action",
  "collected_utc": "2026-12-27T16:05:29.721Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "b118e65364b484175388291568c642dc52153046aaab1274caa9e071ea073030",
  "function": "engine tick",
  "line": 501,
  "line_sha256": "c28f2cea7db580f7bba438e5be440e94d5dc482f9b99cf2c470aaaccbeab6ee5",
  "line_text": "action.type = NotificationSystem::ActionType::Callback;",
  "path": "src/engine/engine-tick.cpp"
}

## Research finding (event)

### 2026-12-27T16:05:30.700Z — social-issue-handoff

Finding: `finding-fee945c7f5a2` (hypothesized)

Prove display and actual join with correlated client and server events. Proposed names require owner review.

Data: {
  "bad": [
    "missing action",
    "wrong room",
    "duplicate notice",
    "no terminal outcome"
  ],
  "existing": "network.server-announcement.queued",
  "identity": [
    "run_id",
    "build_id",
    "room code",
    "session id"
  ],
  "proposed": [
    "notice displayed with room code and action available",
    "K or click accepted with same room code",
    "connection result with reason and latency",
    "server roster confirms matching player and room"
  ]
}

## Research finding (test)

### 2026-12-27T16:05:31.928Z — social-issue-handoff

Finding: `finding-52ba006b3f69` (hypothesized)

Repeat actual visible K and click paths with impairment; mutation must make proof fail.

Data: {
  "collected_utc": "2026-12-27T16:05:31.568Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "cfb72d2c6b858fd67b84bf999bb8a7e761c68980a7440b00f311be70cee590ad",
  "limitation": "Direct loopback join does not exercise browser notification",
  "line": 1,
  "line_sha256": "021fb596db81e6d02bf3d2586ee3981fe519f275c0ac9ca76bbcf2ebb4097d96",
  "line_text": "{",
  "mutations": [
    "drop callback",
    "swap room code",
    "duplicate notice",
    "omit server confirmation"
  ],
  "path": "devscripts/dev-profiles/server-join-regression.json"
}

## User context

### 2026-12-27T16:19:05.079Z — opencode

<!-- user-context:ctx-ccad8e0d014d -->
Context: `ctx-ccad8e0d014d`
Source reference: `ses_d47b39c03ffeskF81HBuhmKFQw:msg_2b84c63f8001tJ38y3DMv0OVK1`

```text
Research and expand issue-5d4d90ca6366 until another agent can implement it without guessing.

END GOAL
I open MiMITA and play normally.
Someone starts a server.
I get a notification showing who started it, mode, map and player count.
I press K or click JOIN.
I'm playing on their server ASAP, with the fewest possible interactions.

Joining through the notification should be as fast as leaving my current game and joining through the server browser. Reuse the existing join path.

Read AGENTS.md, docs/ROUTER.md and the relevant specs first. Follow the repository's coordination and issue research workflow.

YOUR TASK
Research and expand the issue. Do not implement gameplay changes yet.

1. Trace the entire existing path from server startup to coordinator registration, discovery, notification rendering, K input, connection, handshake, map loading and server-confirmed player entry.
2. Identify exact files, functions, existing events and missing steps.
3. Find unnecessary waits, duplicate connections, redundant downloads or repeated loading. Measure where possible.
4. Compare implementation options and explain the recommended approach.
5. Cover stale servers, full servers, passwords, private servers, incompatible builds, disconnects and cancellation.
6. Preserve chat/editor input and avoid K conflicts with update prompts.
7. Include optional Discord role announcements using the existing coordinator owner.

EVENT PROOF
Define good and bad events for every meaningful stage. Reuse existing events first. Specify exact proposed fields, correlation IDs, owners and expected values.

Prove through events.jsonl that:
- The server became joinable.
- The client discovered it.
- The notification actually displayed with a working action.
- K or click selected the correct server.
- Connection began immediately.
- The correct server accepted the player.
- The player reached playable state.
- Failures produce clear actionable feedback.

Record discovery latency, K-to-connect latency and K-to-playable latency in milliseconds. Compare against normal browser joining. Separate map download/load time from connection time.

TEST PLAN
Specify repeated real-client tests using the root dev-loop, pinned builds and isolated runs. Include healthy connections, 50/150 ms latency, jitter, loss, reorder, blackout, reconnect and coordinator outages.

Include mutation testing that intentionally breaks the callback, room selection, deduplication or server acceptance proof. Verify the tests fail for each mutation.

Deliver a complete cold-agent issue with ordered tasks, dependencies, exact owners, event contracts, measurable acceptance criteria, test commands, risks, unknowns and required proof artifacts.

Do not mark it complete from source inspection or a successful build. Preserve existing issue history and distinguish observed evidence from proposed behavior.
```

## Research finding (interpretation)

### 2026-12-27T16:29:04.981Z — plan-5d4d90ca

Finding: `finding-d67a282725a6` (hypothesized)

Proposed contract: one visible joinable-server notice per newly listed room; K or JOIN selects that exact notice once; the selection enters the existing pending-connect and coordinator/ICE join path without duplicate negotiation; success is only counted after server registration, map readiness, authoritative spawn and first post-spawn snapshot. The notice is a convenience over the existing server-browser join, not a second transport or join implementation.

Data: {
  "requirement": "notification shows who started it, mode, map, player count; K or click JOIN; fewest interactions",
  "scope": "reuse existing MultiplayerConnectInfo pending queue, coordinator/ICE, mpTick/processPacket and server processServerPacket",
  "success": "server-confirmed entry and playable state"
}

## Research finding (user_experience)

### 2026-12-27T16:29:05.269Z — plan-5d4d90ca

Finding: `finding-5af10b9fbe8e` (hypothesized)

Proposed flow: while playing or in menus the client keeps its initial server-list baseline. When a new public room is listed, a concise instant-text notice shows host, server name, mode, map, players/max, lock state and JOIN (K). K or click consumes the notice once, starts the same queue as browser JOIN, shows connection/map progress and a Cancel action, then replaces the HUD with the target server only after authoritative spawn/snapshot. Terminal failures show one specific reason and Retry/Dismiss/Find server actions. K must do nothing while Terminal, chat, focused GUI text, map editor text, password popup or pause menu owns input. Update prompt K-dismiss yields to an actually displayed join notice.

Data: {
  "inputs": [
    "K",
    "JOIN click",
    "Cancel click"
  ],
  "preserved_inputs": [
    "chat",
    "terminal",
    "GUI text fields",
    "map editor text",
    "password popup",
    "pause menu"
  ],
  "update_prompt": "join wins only when a join notice is visibly actionable; otherwise update prompt keeps J/K"
}

## Research finding (related_issue)

### 2026-12-27T16:29:05.526Z — plan-5d4d90ca

Finding: `finding-006b74cc9429` (observed)

Existing related issues remain: issue-91d829eed477 handshake stalls, issue-84b3d602c5ba server creation crash, issue-c658bdbc80f1 authenticated friends/Discord linking. Relevant specs: networking.md R-NET-JOIN-01 and R-NET-JOIN-STARTUP-01, network-event-contract.md, bad-connection-simulation.md, server-notifications.md, planning-ultra-mode.md. Do not duplicate those issues; this issue owns discovery-to-join notice/action and its proof.

Data: {
  "related": [
    "issue-91d829eed477",
    "issue-84b3d602c5ba",
    "issue-c658bdbc80f1"
  ],
  "spec_paths": [
    "docs/specs/networking/networking.md",
    "docs/specs/networking/network-event-contract.md",
    "docs/specs/networking/bad-connection-simulation.md",
    "docs/specs/networking/server-notifications.md"
  ]
}

## Research finding (missing_capability)

### 2026-12-27T16:29:06.024Z — plan-5d4d90ca

Finding: `finding-b363ae84e25f` (observed)

Missing: stable notice_id and join_request_id correlation; action attached to the public notice with semantic join action id; rendered/displayed and K/click activation events plus rejection reasons; input-priority guards around K; one reusable queue function for browser and notice including own-server direct route/password; notice withdrawal on stale/full/own room; coordinator ready gate before listing/Discord; early version/full metadata checks; explicit playable transition event and timing breakdown; unified terminal failure event with reason_code/actions; server player.registered actual emit; cancellation cleanup; server re-registration after coordinator restart; coordinator role-mention opt-in with allowed_mentions and exactly-once local-mock proof.

Data: {
  "missing_checks": [
    "full at begin-join",
    "protocol version compatibility",
    "own-room suppression",
    "stale notice withdrawal",
    "server re-register after coordinator loss"
  ],
  "missing_events": [
    "server joinable/listed readiness proof",
    "notice displayed",
    "notice activation accepted/rejected",
    "client join.playable",
    "client join.failed terminal with actions",
    "server player.registered actual emit",
    "map fetch/load split fields"
  ]
}

## Research finding (hypothesis)

### 2026-12-27T16:29:06.372Z — plan-5d4d90ca

Finding: `finding-8b24646b4d2a` (hypothesized)

Recommended approach: keep the existing single join transport and packet path. Add one join-request queue owner used by browser and notice; give each announcement/notice an immutable identity; attach an explicit join action to NotificationSystem; resolve K after text/modal owners but before update-prompt dismissal; preload the listed map from notice metadata only after starting the join request and cancel on mismatch; skip the non-authoritative pre-begin-join lookup for fresh listing joins; treat coordinator terminal reasons and server reject codes as immediate outcomes rather than generic retries. This should make K/click latency equal to browser join because both enter the same queue and worker, while removing the current broken action and extra lookup wait.

Data: {
  "discriminating_check": "Same pinned server/client/map/build: measure activation->connect.requested <=50 ms and K/click-to-playable <= browser-to-playable +100 ms; with callback mutated away, displayed/activation/connect events disappear and test fails.",
  "expected": "no second coordinator/ICE connection for one notice; no own-room notification; no hidden notice K activation"
}

## Research finding (alternative)

### 2026-12-27T16:29:06.656Z — plan-5d4d90ca

Finding: `finding-804e575efd1e` (hypothesized)

Alternatives rejected for this slice: (A) add a second UDP/direct join path for notices: rejected because remote servers still require coordinator/ICE and it would duplicate join ownership. (B) keep the current engine-tick callback and only pass the action: rejected because K guard, dedupe, own-server fast path, password and feedback remain duplicated/wrong. (C) globally reserve K in InputRouter before chat/editor: rejected because typing K must remain text. (D) 1-second list polling or per-client push socket: rejected for first slice due unmeasured coordinator load; retain 3 s poll and measure discovery p95, then consider a bounded long-poll only if discovery exceeds 3500 ms. (E) reject on build_id/run_id mismatch: rejected by networking.md; only protocol/schema/map compatibility may block.

Data: {
  "chosen": "existing pending connect + coordinator/ICE worker; shared queue; scoped semantic hotkey; keep 3 s polling first"
}

## Research finding (event)

### 2026-12-27T16:29:06.933Z — plan-5d4d90ca

Finding: `finding-0a46175f69df` (hypothesized)

Event contract: reuse network.server.local-gameplay-ready, server.startup.stage, network.room.registered, network.server-announcement.queued, network.client.connect.requested/preflight/pending-connect-dispatched, network.connect.stage, network.client.join.request_sent/accepted/rejected, network.client.map.sync.start/loaded/ready_sent, network.client.spawn.applied, network.client.snapshot.applied, network.server.join.received/validated/accepted/rejected, network.server.map.ready_received, network.server.spawn.assigned and network.session.health. Propose adding network.server.joinable (or ready-gated room.registered), network.server-announcement.withdrawn, ui.server-notice.displayed, ui.server-notice.activated, ui.server-notice.activation-rejected, network.client.join.playable, network.client.join.failed and actual network.server.player.registered. Correlation: notice_id client-local per listing generation; join_request_id client-local per activation; existing connection_id/attempt_id; join_token_fingerprint sha256 prefix on both client/server join events; server run_id/build_id and room_code/map/player_id. Metrics: discovery=queued-server_joinable; K-to-connect=connect.requested-activated; K-to-playable=join.playable-activated; segments for transport, handshake, map fetch/load, spawn and snapshot.

Data: {
  "existing": [
    "network.server.local-gameplay-ready",
    "network.server-ice-startup.stage",
    "network.room.registered",
    "network.server-announcement.queued",
    "network.client.connect.requested",
    "network.client.connect.preflight",
    "network.client.pending-connect-dispatched",
    "network.client.join.request_sent",
    "network.client.join.accepted",
    "network.client.join.rejected",
    "network.client.map.sync.start",
    "network.client.map.loaded",
    "network.client.map.ready_sent",
    "network.client.spawn.applied",
    "network.server.join.received",
    "network.server.join.validated",
    "network.server.join.accepted",
    "network.server.join.rejected",
    "network.server.map.ready_received",
    "network.server.spawn.assigned"
  ],
  "paths": [
    "src/network/server-browser.cpp:138-148",
    "src/engine/engine-tick.cpp:500-513",
    "src/notifications/notifications.cpp:626-635,1029-1049",
    "src/network/multiplayer-tick.cpp:2102-2225,2247-2294",
    "src/network/server-packets.cpp:2670-2699,3340-3416"
  ],
  "proposed": [
    "network.server.joinable",
    "network.server-announcement.withdrawn",
    "ui.server-notice.displayed",
    "ui.server-notice.activated",
    "ui.server-notice.activation-rejected",
    "network.client.join.playable",
    "network.client.join.failed",
    "network.server.player.registered (actually emitted)"
  ]
}

## Research finding (external_reference)

### 2026-12-27T16:29:07.211Z — plan-5d4d90ca

Finding: `finding-b7e8b8f10352` (observed)

No external gameplay reference is required; all owners and contracts are repository-local. Discord role mention delivery is a coordinator HTTP webhook call and its allowed_mentions field must be verified against Discord webhook API behavior in a local mock; no production webhook call is part of proof.

Data: {
  "not_needed_reason": "local coordinator/game owners and specs cover the behavior; production Discord delivery is outside Gate 1"
}

## Research finding (implementation)

### 2026-12-27T16:29:07.492Z — plan-5d4d90ca

Finding: `finding-08190668faef` (hypothesized)

Ordered implementation: 1) spec/event contract and tests first; 2) server readiness gating plus coordinator full/version/ready metadata and server player.registered actual emit; 3) shared join queue + notice identity + action attachment + input priority/dedupe/cancel; 4) stale/full/password/private/version/disconnect failure mapping and cleanup; 5) timing/playable instrumentation and map preload/overlap + skip redundant lookup; 6) Discord role opt-in after ready with local mock exactly-once; 7) isolated real-client notification profile and mutation tests; 8) measure and persist reports. Do not change runtime identity mismatch into a gate.

Data: {
  "owners": [
    "coordinator-server/server.js",
    "src/network/server-ice.cpp",
    "src/network/server-browser.cpp",
    "src/notifications/notifications.cpp",
    "src/input/input-commands.cpp",
    "src/engine/engine-tick.cpp",
    "src/engine/engine-tick-state.cpp",
    "src/engine/engine-tick-net.cpp",
    "src/gui/gui-main.cpp",
    "src/network/multiplayer-packets.cpp",
    "src/network/multiplayer-tick.cpp",
    "src/network/server-packets.cpp",
    "devscripts/dev_loop/parallel_test_runs.py"
  ]
}

## Research finding (test)

### 2026-12-27T16:29:07.780Z — plan-5d4d90ca

Finding: `finding-573c50824e23` (hypothesized)

Test plan: extend the existing root dev-loop isolated runner with a server-notice-join profile that starts watcher client first, waits for its initial list-snapshot marker, starts a second pinned server in a separate isolated run under a local coordinator URL, then injects real K through agent.input key k tap and real JOIN click through agent.gui_button on the notice widget id. Run >=10 healthy trials per path (K, click, browser baseline) plus 50/150 ms latency, jitter, loss, reorder, blackout, reconnect and coordinator outage (separate because badconn excludes control traffic). Add local coordinator readiness/full/version/password/expiry/Discord-mock cases. Mutation set: drop callback, swap room code, duplicate notice, omit server acceptance/player.registered emit, remove K text guard, put update prompt ahead of join, bypass stale/full check, omit playable event; each must fail its named assertion and be restored.

Data: {
  "missing_observability": [
    "no display/activation event today",
    "no join.playable event today",
    "no server player.registered emit today",
    "badconn presets 11-16 documented but absent from config/networkingconfig.json"
  ],
  "paths": [
    "devscripts/dev-loop.py",
    "devscripts/dev_loop/parallel_test_runs.py",
    "devscripts/network_trace.py",
    "config/networkingconfig.json",
    "devscripts/dev-profiles/server-notice-join.json (new)"
  ],
  "proof": "paired client/server events.jsonl pinned build/generation/run IDs, persisted measure-events report, mutation diff and failing assertion per mutation"
}

## Research finding (current_code)

### 2026-12-27T16:29:14.516Z — plan-5d4d90ca

Finding: `finding-7bbe944004c3` (observed)

Trace observed on 2026-12-27: dedicated server emits network.server.local-gameplay-ready, starts coordinator/ICE registration, then network.room.registered. Client server-browser refresh worker fetches coordinator /list every 3000 ms, announces only codes absent after the initial snapshot, and pushes announcements before ping probes. engine-tick takes announcements and builds a JOIN callback but calls pushImportant(title,message,0) without the action, so neither click nor K can invoke it. K handling calls activateLatestJoinAction before terminal/chat/text/editor guards and after the guarded update-prompt handler. NotificationSystem has no display/action events and selects by callback label JOIN without an identity. Pending connect loads map then starts ICE after Welcome; callback omits the known map and never uses the browser own-server direct shortcut. Coordinator /ice/host publishes before listener publication; /ice/begin-join checks existence/expiry/SDP but not full/version; server capacity check rejects full later; network.server.player.registered is referenced as next_expected but never emitted.

Data: {
  "call_chain": "server.cpp startRegistrationAttempt -> server-ice.cpp initServerIceListener -> server.js /ice/host -> server.cpp publish+network.room.registered -> server-browser.cpp refreshWorker -> engine-tick.cpp pushImportant(no action) -> input-commands.cpp K -> notifications.cpp activateLatestJoinAction -> engine-tick-state.cpp pending connect -> multiplayer-packets.cpp iceConnectWorker -> multiplayer-tick.cpp processPacket -> server-packets.cpp processServerPacket -> join accepted -> engine-tick-net.cpp map ready -> server-packets.cpp map ready/spawn -> client spawn.applied",
  "collected_utc": "2026-12-27T16:29:14.444Z",
  "commit": "4f04f81a4bf5f797a9b998c0992c434fdf8ae728",
  "dirty": false,
  "file_sha256": "b118e65364b484175388291568c642dc52153046aaab1274caa9e071ea073030",
  "files": [
    "src/network/server-browser.cpp:98-170",
    "src/engine/engine-tick.cpp:484-513",
    "src/input/input-commands.cpp:95-153",
    "src/notifications/notifications.cpp:484-552,626-635,1029-1049",
    "src/engine/engine-tick-state.cpp:413-605",
    "src/network/multiplayer-packets.cpp:1191-1644",
    "src/network/multiplayer-tick.cpp:1793-2294",
    "src/network/server-ice.cpp:257-367,494-509",
    "src/network/server.cpp:1333-1496",
    "src/network/server-packets.cpp:2319-2489,2600-2719,3316-3455",
    "src/engine/engine-tick-net.cpp:840-1069",
    "coordinator-server/server.js:261-309,400-491,494-680"
  ],
  "function": "engine tick public server notice",
  "line": 513,
  "line_sha256": "efabf18b9ee6fd2afc31af726d6c615094924457033701677008615a8906fe73",
  "line_text": "NotificationSystem::instance().pushImportant(\"PUBLIC SERVER\", message, 0);",
  "path": "src/engine/engine-tick.cpp"
}

## Agent suggestion

### 2026-12-27T16:29:49.845Z — plan-5d4d90ca

PLANNING PACKET 1/4 - OBSERVED TRACE, LATENCY, GAPS (research only; no implementation done)

State: 2026-12-27 UTC, HEAD 4f04f81a4bf5f797a9b998c0992c434fdf8ae728. Shared tree has unrelated dirty files; no gameplay change was made.

OBSERVED PATH (source + existing events)
1. Server start: server.cpp runServer logs network.server.local-gameplay-ready (UDP loop ready), starts background initServerIceListener, gathers TURN/ICE, then network.room.registered after publishServerIceListener. Existing events: network.server.local-gameplay-ready, network.server-ice-startup.stage(turn_credentials,candidate_gather,coordinator_room_registration), network.room.registered.
2. Coordinator: server.js /api/coordinator/ice/host creates an in-memory ICE room and immediately calls announceDiscordServerLive; /list returns every non-expired room; /ice/begin-join checks room exists/not expired/valid SDP only; /ice/host-poll is the host heartbeat and serves pending SDP requests; /ice/validate-join redeems the one-time token; /ice/done deletes the room.
3. Discovery: server-browser.cpp refreshWorker fetches /list every 3000 ms (REFRESH_INTERVAL_MS), suppresses announcements until the initial snapshot, announces newly seen codes before UDP ping probes, then pings. Announcement event: network.server-announcement.queued. Known codes only accumulate; own room is not filtered; no withdrawal event.
4. Notification rendering: engine-tick.cpp builds a Callback Action labeled JOIN and then calls pushImportant("PUBLIC SERVER", message, 0) WITHOUT the action. The notification therefore has no button and no callback. NotificationSystem::render already supports Callback actions and click buttons, and activateLatestJoinAction scans by label == "JOIN". pushImportant uses default 300 ticks (5 s) after a 1 char/tick typewriter; the long message takes seconds to reveal.
5. K input: input-commands.cpp guards update-prompt K with !Terminal && !chat && !focusedGui && !MapEditor text, then calls activateLatestJoinAction unconditionally before Terminal/chat/GUI-text/map-editor handling. Thus K can activate a stored action while typing and can conflict with UpdateClient::handlePromptKey's K=Dismiss. activateLatestJoinAction does not prune expired/hidden entries and has no notice identity.
6. Join request: notice callback (if attached) only sets MultiplayerConnectInfo{roomCode,serverName,passwordProtected}; it drops announcement map and never uses the browser own-server direct shortcut. engine-tick-state.cpp consumes pending connect: opens PasswordPopup if protected, optionally preloads mapName, then mpInit(direct) or mpIceConnectStart(room). Browser join in gui-main.cpp separately duplicates this logic and has 127.0.0.1 direct route for own external/listen server.
7. ICE worker (multiplayer-packets.cpp): first does diagnostic coordinatorIceLookup, fetches TURN credentials every attempt, gathers candidates, begin-join, polls host answer every 100 ms while host polls at the configured 500 ms cadence; retries all failures up to 5 times with 2/4/8/16 s backoff, even terminal room-not-found/expired/full/version errors; final failure collapses to prose and optional lookup.
8. Handshake/entry: mpTick sends JoinRequest with token; server-packets.cpp checks capacity (reason 1), token via coordinator (reason 2), password (reason 5), registers player, sends JoinAccept, assigns safe spawn; emits network.server.join.received/validated/accepted and logJoinStage. It references network.server.player.registered only as next_expected and never emits that event. Client applies JoinAccept, requires map, sends ClientMapReady, server emits map.ready_received and spawn.assigned, client emits spawn.applied, then authoritative snapshots. No event marks the first playable state.

OBSERVED MEASUREMENTS (same pinned executable 2026-12-27T06:05:07.267768Z...cb0d3a91, game generation 1644)
- Server 20261227_161242/server-01: local-gameplay-ready 16:12:42.361Z -> network.room.registered 16:12:42.678Z = 317 ms (startup.stage room_register elapsed_ms 317.003).
- Client 20261227_161230/client-01: that server room 245XBL4 registered 16:12:42.678Z -> network.server-announcement.queued 16:12:45.169Z = 2491 ms discovery latency. This is inside the source 3000 ms refresh bound. Announcement carried host/map/mode but ping was still unknown because probes run after queueing.
- Direct/own loopback spawn.applied - connect.requested: 20261227_161242 = 251 ms (44.511->44.762Z); 20261227_161525 = 433 ms (28.784->29.217Z; map_load stage 51 ms); 20261227_161230 = 2274 ms (36.851->39.125Z, longer reload). These are NOT browser ICE and NOT notification joins.
- No network.ice-room-lookup event was found in logs by rg; no notification displayed/activated/playable event exists, so K-to-connect and K-to-playable are UNKNOWN until implementation + real runs. Do not report the direct loopback numbers as browser or K proof.

UNNECESSARY WAITS / DUPLICATES / REPEATED WORK FOUND
- Notice action is dropped; no action can work at all today.
- Discovery waits 0-3 s (observed 2491 ms); long message is typewritten before readable and vanishes after ~5 s default; join notices need instant, concise text and longer withdrawal-based lifetime.
- Fresh-listing join repeats a coordinator lookup that begin-join immediately makes authoritative; skip it for listing-sourced joins only.
- TURN credentials are fetched on every ICE client join and server registration although credentials carry expires_at; cache until safely before expiry (single-flight) or keep fetch if expiry risk is not worth it.
- Host answer waits for host-poll cadence (configured ~500 ms). A bounded host long-poll is the clean later optimization if measurements show it dominates; do not add 100 ms polling load blindly.
- Announced map is dropped, so local map load happens sequentially after JoinAccept instead of overlapping ICE negotiation. Pass map metadata; start join first, preload the listed local map only if it loads successfully, and cancel on load failure. Server-required map identity still wins and still triggers reload if different.
- Own server notice is not suppressed, and notice join would take ICE instead of the browser's existing own-server 127.0.0.1 shortcut.
- Wrong password currently tears down and restarts the whole ICE join; prompt before ICE using listing password_protected, and only restart after the user submits a new password (server closes the rejected transport, so restart is unavoidable then).
- Terminal coordinator errors retry with exponential backoff. room-not-found/room-expired/full/incompatible-version must terminate immediately with specific feedback.
- Coordinator publishes room at /ice/host before server listener is published; a notice can appear for a room not yet polling. Mark rooms ready only after listener publication; announce Discord only on ready.
- Server player.registered is never emitted even though join.accepted points to it; playable state and map fetch/load split are unobserved.
- Coordinator outage after registration: server keeps registrationPublished=true and does not visibly re-register after coordinator loss. Treat recovery explicitly (re-register on host-poll room-not-found/expired, new room code, old notice withdrawn) or document as out-of-scope failure only; do not silently expect old code to work.

NOTE ON ASSETS: map code currently calls loadWorldFromGLB from local assets and has no separate map download event. Measure/report map sync as map_fetch_ms (0/not applicable unless a real download path exists) + map_load_ms; never label load time as download time.

## Agent suggestion

### 2026-12-27T16:30:09.850Z — plan-5d4d90ca

PLANNING PACKET 2/4 - RECOMMENDED DESIGN, OPTIONS, EDGE CASES

RECOMMENDATION
Keep one join transport and one join path. Fix the notice as a thin selector over the existing pending-connect/coordinator-ICE/server-handshake path; do not add a second join implementation. Put identities and events at the existing owners so a cold test can follow notice -> action -> queue -> connection -> server registration -> map -> spawn -> playable.

SINGLE JOIN REQUEST OWNER
- Extend MultiplayerConnectInfo in src/gui/gui-main.h with mapName (already exists), noticeId, joinRequestId, source ("notice_key","notice_click","browser","room_code","command"), serverName, passwordProtected, password, directAddress, shouldConnect.
- Add one queue function next to setPendingMultiplayerConnect in src/gui/gui-main.cpp/.h, e.g. queueServerJoin(const ServerJoinTarget&, JoinRequestSource). Only this function may write gPendingConnect for a user selection. Move the existing browser branch in gui-main.cpp (own external/listen server -> 127.0.0.1:port, password popup, roomCode, serverName) into it. online-menu/browser join, room-code join, and the notice callback all call it. engine-tick-state.cpp remains the only consumer that calls mpInit or mpIceConnectStart.
- At queue time: generate join_request_id (run-scoped counter), reject duplicate if same join_request_id already accepted/dispatched, and if this is an explicit new selection while another join is pending, cancel the old attempt first (emit cancelled) so there is at most one pending connect and one ICE job. If already connected to the same room, reject activation with "already_connected" and do not reconnect.
- Copy notice/list metadata into the pending request: map, server name, passwordProtected. Keep the server's Welcome/JoinAccept required map authoritative.
- Pass joinRequestId/noticeId/source into mpContext (add fields) and all connect/join/map/spawn/playable/failure events. Add joinTokenFingerprint = first 12 hex of SHA-256(joinToken) on client and server join events; never log raw tokens. Correlate server acceptance via room_code + join_token_fingerprint + assigned player_id.

NOTICE OWNER AND ACTION IDENTITY
- server-browser.cpp owns listing generations. Give every newly listed room a stable notice_id (run-scoped "sn:<counter>", not just room code). Suppress initial snapshot (existing), own room code (compare gOwnRoomCode), LOCAL-only rooms, and rooms already full/incompatible if they are not actionable. Update known set to the current listing (intersection), so a room that leaves and later returns gets a new notice_id. Queue one announcement per listing generation only. Keep ping out of the notice text until known; do not claim a ping from a not-yet-run probe.
- On each successful list response, withdraw notices whose room disappeared/expired/full if they are still waiting. Emit network.server-announcement.withdrawn with notice_id/reason. A withdrawn notice can never be activated.
- NotificationSystem::Action gets an explicit semantic action_id (for join: "join_server"), hotkey ("K"), and notice_id (or the action carries an opaque payload). Do not identify join actions by label text. NotificationSystem exposes hasVisibleAction(action_id,hotkey) and activateVisibleAction(...) and emits the activation event itself for both click and K; the engine-tick callback only calls queueServerJoin.
- Add a unique widget ID per notice action (for example notification_join_<notice_id>) so agent.gui_button can click the real button and tests can prove the correct row. Current action buttons have no unique identity.
- Join notice: instant text (no typewriter), concise multi-line body: "<host> started <name>" + Mode/Map/Players/lock. Use a 30 s or withdraw-on-stale lifetime, not the 5 s default. Keep it visible through connection/map progress as a separate progress notice with a Cancel button (click, no new global hotkey). On accepted action, remove the join offer so double click/K cannot enqueue twice.

K / CLICK / TEXT PRIORITY
Required keyboard order in InputCommandSystem::keyCallback:
1) PauseMenu and PasswordPopup return first (existing).
2) Terminal, open chat, focused GUI text input, or MapEditor text input route to their owner; K is text and must NEVER join or dismiss update.
3) If a join notice is visibly actionable (rendered action, not expired, not withdrawn) and key==K: activate that exact action once and return.
4) UpdateClient::handlePromptKey (J accept, K dismiss) runs only when no join action consumed K.
5) Existing auth/sign-in/server-info/online-menu handlers.
While a join action owns K, UpdateClient's prompt hint must not advertise "K: Dismiss"; either omit that hint or state that K joins the server. J still downloads/accepts. When the notice is withdrawn/expired, update prompt regains K immediately. This resolves the conflict deterministically and preserves chat/editor typing.
NotificationSystem must treat hidden/muted/disabled notices as non-actionable: no stored backdoor action when show_in_game=false in gameplay, notifications disabled, or entry expired. Prune before activation and require recency of an actual render.

DISCOVERY / SERVER READINESS / COORDINATOR
- Add protocol_version and content_schema to room metadata registered by server-ice.cpp and returned by /list, /ice/lookup, /ice/begin-join. Preflight can reject incompatible-version before ICE. Runtime run_id/build_id stay non-blocking per networking.md; only protocol/schema/map/authorization may block. Old clients omit version: coordinator may allow (unknown) for backward compatibility, but new clients must not send an incompatible begin-join.
- /ice/host creates room ready=false; /list omits unready rooms; /ice/begin-join returns room-not-ready. Add an explicit ready call (same host_session_id) after publishServerIceListener, or make first host-poll mark readiness; whichever is chosen, list visibility and network.server.joinable must happen only after the host can answer. Server emits network.server.joinable once after ready acknowledgement and keeps network.room.registered for room code identity.
- /ice/begin-join rejects full from authoritative-on-server room count as room-full (early UX only); server capacity check remains final authority and reason 1. Do not treat stale coordinator count as authoritative.
- Keep 3000 ms polling for this slice; compare measured discovery against 3500 ms bound. If it fails or coordinator load permits, a bounded long-poll (wait up to 5 s on list revision add/remove only, not player-count heartbeat) is the preferred follow-up over 1 s polling or a new push socket. Do not add it before measurement.
- Host-poll 500 ms cadence and the initial lookup/TURN fetch are measured candidates. Required low-risk removals: skip initial lookup for listing-sourced joins; cache TURN credentials until expiry margin if implementation is straightforward; pass map metadata and overlap local map load with ICE negotiation only after cancel-on-failure is in place. Do not overlap loading while an old session still owns the world.

EDGE CASES AND REQUIRED FEEDBACK
- Stale/ended: coordinator begin-join room-not-found/room-expired, or room disappears on refresh -> withdraw notice; if already pressed, terminate immediately (no 5x backoff), say "Server ended before you could join", actions Dismiss/Find server.
- Full: listing full -> non-actionable "Server full N/N"; race -> server reason 1 or coordinator room-full -> same message, disable notice; new notice only after a later listing shows space.
- Password/private: password_protected shows lock and opens exactly one PasswordPopup before ICE. Wrong server password (reason 5) reopens popup; no join until submit; Cancel closes. Unlisted/private rooms have no /list entry, so no public notice and no Discord; room-code invite remains the only route.
- Incompatible: protocol/schema mismatch -> "Server uses a different MiMITA network version", no ICE retry, Dismiss. Never block only because run_id/build_id differs.
- Missing/mismatched map: map load failure surfaces "Map <id> unavailable" with retry/dismiss and never sends map-ready; server required map overrides listing map.
- Coordinator outage: list failure does not invent notices; activation while coordinator unreachable uses existing timeout/retry budget, then terminal "Coordinator unavailable - check connection" with Retry/Dismiss. Outage during token validation may resolve on retry; after budget fail clearly. On coordinator restart the server re-registers and gets a new code; old notices expire; new listing produces a new notice.
- Disconnect after playable: reuse existing health/reconnect notifications; do not reuse the join notice. Disconnect before playable -> terminal join.failed with stage.
- Cancellation: Cancel on progress, or a new explicit selection, calls mpIceConnectCancel, clears pending if not dispatched, completes/cancels coordinator request when possible, and emits network.client.join.cancelled; no transport may install after cancel and no failure critical popup for user cancel.
- Duplicate click/K/same-frame, already connected same room, second server notice while joining: first activation consumes offer; duplicate -> activation-rejected already_consumed/already_joining; explicit newer selection cancels older first.

DISCORD (existing coordinator owner only)
- Keep host opt-in (discord_notification, existing checkbox/preset/flag) and trigger announceDiscordServerLive only on the ready transition, not /ice/host. Guard one announcement per room code/ready generation in coordinator memory; do not send on failed registration or unready room.
- Optional role mention: env MIMITA_DISCORD_SERVER_ROLE_ID; include "<@&ROLE_ID>" only when configured, with allowed_mentions {"roles":[role_id]} (never @everyone/here, never parse all). Validate role ID format; if missing, post without mention. Verify with a local mock HTTP receiver: one POST, ready room only, role present only with opt-in+env, no duplicate on repeated ready/poll, no webhook secret in logs. Production webhook delivery remains unproven by design.

## Agent suggestion

### 2026-12-27T16:30:26.555Z — plan-5d4d90ca

PLANNING PACKET 3/4 - EVENT PROOF CONTRACT (reuse first; exact proposed fields)

Common envelope already added by StructuredLogger: event, event_id, wall_time, run_id, pid, instance_id, level, source, line, func, fields, tick. NetworkEvents adds connection_id, attempt_id, player_id, role, transport, server_address, room_code, stage, result, reason_code, next_expected_event. Add to all join-path events: notice_id (empty if manual/browser), join_request_id, source, and on both client/server join events join_token_fingerprint (sha256 prefix, never raw token). Cross-process IDs: room_code + join_token_fingerprint + server-assigned player_id; same-machine wall_time is UTC correlation.

GOOD EVENTS (stage -> event owner -> required fields -> expected)
1. Server joinable: network.room.registered (existing, server.cpp) plus new network.server.joinable (server.cpp/server-ice.cpp; emit when ready acknowledged and host poller can answer). Fields: room_code, server_name, host_player, map, mode, players, max_players, password_protected, protocol_version, content_schema, registration_ms, local_ready_to_joinable_ms. Expected once per registration, non-empty map/mode, ready room visible in /list, matches server journal run_id/build_id.
2. Client discovered: network.server-announcement.queued (existing, server-browser.cpp). Fields: notice_id, room_code, server_name, host_player, map, mode, players, max_players, password_protected, list_revision, refresh_cycle_ms, coordinator_request_ms, source=coordinator-server-list. Expected exactly once per new listing generation after initial baseline, not own room, not initial snapshot. Also add network.server-browser.snapshot on first completed list (initial=true, room_count, revision) so tests can wait for the baseline without a timer.
3. Notice displayed with working action: new ui.server-notice.displayed (GUI, notifications.cpp) emitted once when the join notice is actually rendered with its action button. Fields: notice_id, room_code, action_id=join_server, hotkey=K, widget_id=notification_join_<notice_id>, clickable=true, action_rect{x,y,w,h}, in_gameplay, display_delay_ms=displayed-queued, message_bytes, players, max_players. Expected the room/host/mode/map/players text and action are on screen (screenshot optional evidence); no event if disabled/muted/hidden.
4. K/click selected correct server: new ui.server-notice.activated (notifications.cpp) for both sources, plus existing ui.button_input for click. Fields: notice_id, room_code, action_id, input_source=key|click, key=K when key, displayed=true, display_to_activation_ms, activation_seq. Expected one accepted activation; room_code equals displayed/listed; widget_id equals displayed widget for click. Rejected attempts: new ui.server-notice.activation-rejected with reason_code in {not_visible,text_input_owned,already_consumed,already_joining,already_connected,withdrawn,full,stale}, notice_id, key.
5. Connection began immediately: existing network.client.connect.requested (engine-tick-state.cpp), network.client.pending-connect-dispatched, network.connect.stage (multiplayer-packets.cpp). Add join_request_id, notice_id, source, server_name, map, dispatch_delay_ms=connect.requested-activation, protocol_version_compatible. Expected connect.requested within 50 ms of activated (<=3 frames), one per join_request_id, follow-on stages ice/transport with same IDs. network.client.connect.preflight must report incompatible_version before transport when metadata mismatches.
6. Correct server accepted player: existing network.client.join.request_sent, network.server.join.received, network.server.join.validated, network.server.join.accepted; new actual network.server.player.registered (server-packets.cpp, emit once after JoinAccept send); existing network.client.join.accepted. Required addition: join_token_fingerprint on all, join_request_id/notice_id on client events, assigned_player_id/player_id, map, room_code, spawned=false at registration. Expected server player_id equals client assigned_player_id; same fingerprint on both sides; server map equals client required_map_id; result accepted/ok. Server rejection: existing network.server.join.rejected + network.client.join.rejected with reject_reason_code (1 full, 2 token, 5 password, etc.).
7. Map readiness: existing network.client.map.sync.start, network.client.map.loaded (add fetch_ms=0 or real, load_ms, source=local|server), network.client.map.ready_sent, network.server.map.ready_received, network.client.requested-map-loaded / map-required. Expected map sync only after accepted; ready_sent only after loaded map matches server map; map_load_ms separate from transport/handshake.
8. Server-confirmed spawn: existing network.server.spawn.assigned, network.client.spawn.applied, client.actor.spawn_packet_applied. Add join_request_id/notice_id/connection_id/join_token_fingerprint where available. Expected spawn_generation>0, transform_epoch, player_id same as accepted; server spawned=true.
9. Player playable: new network.client.join.playable (client, emitted once by the existing readiness predicate owner when mpLocalGameplaySimulationReady is true AND first post-spawn authoritative snapshot applied). Fields: join_request_id, notice_id, connection_id, player_id, room_code, required_map_id, spawn_generation, map_ready_sent=true, authoritative_spawn_applied=true, first_snapshot_tick, timings_ms{pre_connect,transport,handshake,map_sync,map_fetch,map_load,spawn,playable_total}. Expected exactly once per join_request_id on successful joins; total equals wall_time difference from activated.
10. Clear failure feedback: existing network.client.transport.failed, network.ice-join-failed, network.client.connect.timed-out, network.client.join.rejected, network.session.health; new network.client.join.failed (client terminal outcome, once) and network.client.join.cancelled. join.failed fields: join_request_id, notice_id, stage, reason_code in {room_not_found,room_expired,server_full,password_required,wrong_password,incompatible_version,map_missing,coordinator_unreachable,transport_failed,timeout,server_closed,host_closed,rejected}, retryable, user_message, actions[{id,label}], elapsed_ms, room_code, player_id. Expected matching critical notification rendered (ui.notification.displayed with same notice/join_request id) and no retry after terminal reason. Cancellation emits cancelled and no failure popup.

BAD EVENTS / FAILURES (test must reject)
- Displayed/queued without clickable action; duplicate queued/displayed for same listing generation; notice for own room/initial snapshot/expired room; action rect missing/offscreen.
- K activation while Terminal/chat/GUI text/map editor owns input; update prompt dismissed by K while an actionable join notice is visible; hidden/expired/withdrawn notice activated.
- Activation room_code != displayed/listed room_code; click widget_id != displayed widget_id; two activations for one notice; two connect.requested/pending requests for one join_request_id; joining same room twice.
- connect.requested without preceding activation (or vice versa); dispatch_delay_ms > 50; protocol mismatch entering ICE instead of failing preflight.
- Server acceptance with no player.registered; player_id/fingerprint/room/map mismatch between client accepted and server registered/accepted; acceptance "ok" without map ready + spawn + playable; duplicate player session on duplicate JoinRequest (token reuse must map to same player).
- Terminal stale/full/version rejection followed by further retry/backoff and no immediate terminal feedback; failure with no user-visible action; cancel followed by transport install or success.
- Discord announce before ready, disabled/private room announce, duplicate role mention, @everyone/here, missing allowed_mentions, webhook secret in logs.

LATENCY DEFINITIONS (milliseconds; compute from same-machine UTC wall_time; report median, p95, n per condition)
- discovery_latency_ms = network.server-announcement.queued.wall_time - network.server.joinable.wall_time. Breakdown: poll_wait_ms, coordinator_request_ms, queue_ms. Expected p95 <= 3500 ms for 3 s polling; record actual before considering long-poll.
- notice_display_delay_ms = ui.server-notice.displayed - queued.
- display_to_activation_ms = ui.server-notice.activated - displayed (human/input latency; reported, not gated).
- k_to_connect_ms (or click_to_connect_ms) = first network.client.connect.requested for join_request_id - ui.server-notice.activated. Gate <= 50 ms independent of network impairment.
- connection_ms = network.client.join.accepted - network.client.connect.requested.
- handshake_accept_ms = network.client.join.accepted - transport ready (network.connect.stage transport/ice ok); transport_ms separately from connect.requested to transport ready.
- map_fetch_ms + map_load_ms = network.client.map.ready_sent - join.accepted, split by map.loaded fields; connection time excludes this.
- spawn_to_playable_ms = network.client.join.playable - network.client.spawn.applied.
- k_to_playable_ms = network.client.join.playable - ui.server-notice.activated. Compare to browser_join_to_playable_ms = join.playable - browser activation event (add source=browser to the same activation/queue event family, e.g. ui.server-notice.activated not applicable; use network.client.connect.requested with source=browser and measure from browser button ui.button_input or queue call). Acceptance: K/click-to-playable <= browser-to-playable + 100 ms for the same server/map/build/impairment; no extra sequential lookup before connect for listing joins.

REQUIRED PROOF ARTIFACTS
- Paired server/client events.jsonl for every run with pinned artifact_id/build_id executable SHA, game generation/DLL SHA, run_id, instance/PID, journal paths.
- Persisted latency report (python devscripts/measure-events.py <run> --preset <name> --out <path>) and/or extended devscripts/network_trace.py output; quote numbers in issue/changelog because logs are pruned.
- Screenshot/video or displayed-event plus real click/K proof showing host/mode/map/players and JOIN action; note human visual acceptance separately.
- Mutation diff + failing assertion + failing run id for each mutation, then restored passing run id.

## Agent suggestion

### 2026-12-27T16:30:57.952Z — plan-5d4d90ca

PLANNING PACKET 4/4 - ORDERED TASKS, TESTS, MUTATIONS, ACCEPTANCE, RISKS

ORDERED TASKS (dependencies in parentheses; leave unowned until claimed)
T1 Spec + proof contract (none). Owners docs/specs/networking/networking.md, network-event-contract.md. Add the notice-to-join flow, Decision log (reuse existing join path; K priority; runtime identity non-gating; ready-gated listing/Discord), good/bad events and latency formulas. Acceptance: cold reader finds every event/owner below and no contradictory rule.
T2 Server joinable + coordinator metadata/readiness (T1). Files coordinator-server/server.js, coordinator-client.h/.cpp, server-ice.cpp, server.cpp, server-packets.cpp. Add ready state + ready call/first-poll, ready-gated /list, protocol_version/content_schema, early full check, actual network.server.player.registered emit, network.server.joinable; keep capacity/password/token authority server-side. Acceptance: no listed room before listener ready; full/version rejected before SDP where metadata proves it; full impossible via race still suffers server reason 1; server re-registers or explicitly fails after coordinator loss.
T3 One join queue + actionable notice + input priority (T1). Files gui-main.h/.cpp, online-menu.cpp, server-browser.h/.cpp, engine-tick.cpp, notifications.h/.cpp, input-commands.cpp, update-client.cpp. Add notice_id/join_request_id, concise instant notice, unique widget/action id, display/activation events, own-room suppression, current-code intersection, withdrawal, one queueServerJoin for browser/notice/room-code, K guard order and update-prompt hint. Acceptance: click and K both select the displayed room once; typing K in chat/terminal/editor never connects; no hidden/expired activation; browser and notice reach the same pending-connect event.
T4 Failure, cancel, dedupe, stale/full/password/private/disconnect/outage (T2,T3). Files multiplayer-packets.cpp, multiplayer-tick.cpp, engine-tick-state.cpp, server-ice.cpp, server.cpp, notifications.cpp. Add immediate terminal classification/no retry for room_not_found/expired/full/version; password popup before ICE and on reason 5; Cancel action and mpIceConnectCancel cleanup; one active join; explicit selection cancels old; failure/cancel events and actioned notification; server re-registration after coordinator restart. Acceptance: each case in Packet 2 produces correct reason and action; no duplicate player/session; no post-cancel transport install.
T5 Instrumentation + measured latency (T2,T3). Files multiplayer-context.h, multiplayer-packets.cpp, multiplayer-tick.cpp, engine-tick-state.cpp, engine-tick-net.cpp, server-packets.cpp, devscripts/network_trace.py. Thread join_request_id/notice_id, add join_token_fingerprint, network.client.join.playable from existing readiness predicate + first post-spawn snapshot, map fetch/load split, skip initial lookup for listing joins, copy announced map and safely overlap local map preload with ICE only with cancel-on-failure, optional TURN credential cache with expiry margin. Acceptance: every latency formula computable from paired journals; connection_ms excludes map time; K-to-connect <=50 ms; K/click-to-playable <= browser +100 ms.
T6 Discord role announcement (T2). File coordinator-server/server.js + local mock test. Move announce to ready transition, dedupe per room/ready generation, host opt-in respected, optional MIMITA_DISCORD_SERVER_ROLE_ID with allowed_mentions.roles only, no everyone/here, no production webhook in tests. Acceptance: mock sees exactly one ready-only announcement; role only when configured and host opted in; disabled/private/unready see zero.
T7 Isolated real-client fixture + presets (T4,T5,T6). Files devscripts/dev-loop.py, devscripts/dev_loop/parallel_test_runs.py, new devscripts/dev-profiles/server-notice-join.json, devscripts/network_trace.py, config/networkingconfig.json. Add one root-dev-loop isolated profile that starts watcher client first, waits for network.server-browser.snapshot initial=true, starts pinned target server later under local MIMITA_COORDINATOR_URL, and drives real K/click/browser inputs using existing agent.input/agent.gui_button. Add test badconn presets 17=50 ms steady, 18=150 ms steady, 19=jitter (base 80/jitter 40) and use existing 3 loss,4 reorder,5 combined,6/7/10 blackout; note spec 11-16 are absent from config and should not be claimed. Do not point tests at production coordinator or Discord.
T8 Proof run + mutation + human acceptance (T1-T7). Run matrix, persist reports, record every mutation failure, restore and pass, capture screenshot/visible proof. Only then Gate 1; Gate 2 human watches exact pinned build and accepts feel/latency. No closure from source/build alone.

TEST COMMANDS AFTER T7 EXISTS (root dev-loop only; one pinned build, local coordinator)
- Start local coordinator with COORDINATOR_PORT=<port> and MIMITA_COORDINATOR_URL=http://127.0.0.1:<port> inherited by test processes; no prod webhook; mock receiver for Discord.
- Isolated run: python devscripts/dev-loop.py --start-test-run --test-profile server-notice-join --test-launch-mode 83 --test-map rl_arena --test-headless --test-build-id <artifact> --test-game-generation <n>
- List/pin: python devscripts/dev-loop.py --list-test-runs ; read run.json for executable SHA, DLL generation/hash, server/client journals.
- K real input: python devscripts/dev-loop.py --run-id <run> --client client-01 --command "agent.input key k tap"
- Click real button: read notice_id/widget_id from ui.server-notice.displayed, then python devscripts/dev-loop.py --run-id <run> --client client-01 --command "agent.gui_button notification_join_<notice_id> click"
- Browser baseline: enter online menu/browser through existing agent.input/menu path, click scanned serverbrowser_join_<room_code> with agent.gui_button; require the same join_request_id event family and source=browser.
- Stop only owned run: python devscripts/dev-loop.py --stop-test-run <run>
- Persist evidence: python devscripts/measure-events.py <run> --preset <name> --out <path>; extend network_trace.py for notice/join IDs if needed.

TEST MATRIX (repeat real-client runs; healthy K/click/browser each n>=10; impaired each n>=3)
- Healthy: notice appears after baseline, K and click each enter target, server roster has both players, playable event once, latency comparison and screenshots.
- 50 ms and 150 ms steady latency, jitter, loss, reorder: K-to-connect stays <=50 ms because local dispatch is unaffected; playable may take longer; either succeeds within existing connect timeout or emits explicit terminal failure (no hang); no duplicate sessions; browser baseline under same preset.
- Blackout during handshake (preset 10/6) and after playable: during handshake success on retry or explicit failure; after playable existing reconnect recovers roster/player and healthy client remains playable.
- Coordinator outage before discovery, after display before K, during begin-join/host-answer, during token validation, after accepted, and restart: no phantom notice; precise coordinator_unreachable/room_expired feedback with Retry/Dismiss; no indefinite retry past budget; new registration/new notice after restart; old notice cannot join.
- Lifecycle: stale room (server leaves after notice), full room at list and race-full, password prompt/cancel/wrong/right, unlisted/private room no notice, incompatible protocol version, missing map, server closes during ICE, cancel during ICE, duplicate K+click same frame, second newer notice while joining, already connected same room.
- Update prompt: make update prompt active while join notice visible -> K joins, prompt hint not K-dismiss; after notice gone K dismisses update. Chat/terminal/GUI text/map editor: typing K joins nothing and inserts K.
- Discord local mock: ready+opt-in+role, ready+opt-in no role, disabled, unready, repeated poll, role missing invalid env, assert one POST and allowed_mentions exact.

MUTATIONS (each must make its named assertion FAIL; record diff, failing run, then restore and pass)
M1 Drop action argument/pass empty Action to pushImportant. Assertion: displayed action/click must exist and K/browser-equivalent activation must reach connect; test fails (no displayed/activation/connect).
M2 Swap room code in callback/notice. Assertion: activated room_code == displayed == server roster room; fails wrong-room.
M3 Emit duplicate announcement/display or enqueue twice. Assertion counts ==1 per notice/join_request_id and one player session; fails duplicate.
M4 Omit server player.registered or make it next_expected-only. Assertion requires actual server player.registered matching client accepted player/fingerprint; fails acceptance proof.
M5 Remove text/modal guard around K (put join before chat/editor). Assertion typing K in chat/editor causes zero activation/connect and text contains K; fails input preservation.
M6 Put update prompt before join (or leave K hint). Assertion with visible join notice K must join and prompt hint must not say K dismiss; fails conflict test.
M7 Bypass stale/full/version precheck and force retries on terminal reason. Assertion terminal <= one attempt, no connect/ICE for full/incompatible, clear reason; fails edge-case.
M8 Suppress map readiness/spawn/first post-spawn snapshot or playable event. Assertion playable requires all predicates and fails when any missing.
M9 Discord announce before ready, ignore opt-in, omit allowed_mentions, or send twice. Mock assertion fails exact payload/count.
M10 Wrong selection with two simultaneous notices (global latest room instead of notice_id). Assertion K on displayed notice A reaches A while B exists; fails room selection.

ACCEPTANCE CRITERIA (measurable)
- Every healthy K/click run: queued/displayed/activated once, connect.requested within 50 ms, correct server accepted/player.registered/playable exactly once with matching room/fingerprint/player/map; no own-room notice; no duplicate session.
- K/click-to-playable <= browser-to-playable +100 ms under same conditions; median/p95/n recorded; map fetch/load reported separately and excluded from connection total.
- Discovery latency measured and p95 <=3500 ms for current poll; if above, long-poll decision recorded (no unmeasured claim).
- Each edge case produces one terminal outcome with clear reason/action and bounded retry; cancellation produces no connect success.
- Mutation tests M1-M10 each fail for the intended assertion; normal tests pass after restore.
- Screenshot/visible event + human Gate 2 observation of the exact pinned run; claims separated into source, build, runtime, human.

RISKS / ROLLBACK / UNKNOWNS
Risks: input priority regressions (test chat/editor/update); coordinator list compatibility with older clients (version optional, ready default for old semantics); own-server direct route boundaries; map preload race/world ownership; TURN credential cache expiry/security; duplicate coordinator requests; Discord role ping spam; test coordinator accidentally using production env/webhook. Roll back by reverting the small owner patches; no schema-breaking packet change is required (metadata/events only).
Unknowns needing measurement, not guesses: real ICE/browser join latency baseline (absent from inspected logs); which latency stage dominates in healthy vs impaired runs; production coordinator list load if polling changes; whether host re-registration is acceptable product behavior; exact map download path (currently local load; no download event); human perceived usefulness of 30 s notice lifetime.
Do not retry: attach callback alone and call it fixed; move K ahead of text owners; reject on run_id/build_id; add a second join transport; use production coordinator/webhook in tests; treat loopback direct joins as browser/K proof; add sleeps/timer waits to tests; mark complete from build/source inspection.

## Research check

### 2026-12-27T16:31:07.265Z — plan-5d4d90ca

Checked 6 source finding(s): valid=3, stale=0, missing=0, moved=0.

## Research complete

### 2026-12-27T16:31:07.505Z — plan-5d4d90ca

Summary: Source trace and existing-run measurements recorded; four planned packets cover path, design, event contract, tasks/tests/mutations. No gameplay implementation or K-join runtime proof performed.

Structured findings: 14

## Research finding (implementation)

### 2026-12-27T16:31:38.087Z — plan-5d4d90ca

Finding: `finding-c185bbc2131f` (observed)

Cold-start pointer: the complete research handoff is appended in this issue document at docs/issues/feature/20261227-make-play-together-easy-from-server-discovery-to-issue-5d4d90ca6366.md (PLANNING PACKET 1/4 observed trace/latency/gaps, 2/4 recommended design/options/edge cases, 3/4 event proof contract, 4/4 ordered tasks/tests/mutations/acceptance/risks). Read those four packets before editing; the structured findings below are the short form. The packets are append-only and no gameplay implementation or K-join runtime proof has been performed.

Data: {
  "contains": [
    "PLANNING PACKET 1/4",
    "PLANNING PACKET 2/4",
    "PLANNING PACKET 3/4",
    "PLANNING PACKET 4/4"
  ],
  "line": 415,
  "note": "planning output in plan mode; no gameplay edits",
  "path": "docs/issues/feature/20261227-make-play-together-easy-from-server-discovery-to-issue-5d4d90ca6366.md"
}

## User context

### 2026-12-27T16:57:17.813Z — opencode

<!-- user-context:ctx-c3f93bd67c3c -->
Context: `ctx-c3f93bd67c3c`
Source reference: `ses_d47b39c03ffeskF81HBuhmKFQw:msg_2b86f62dd001PJZBCIBPM2Tc0Z`

```text
Implement all 8 tasks in issue-5d4d90ca6366, from specification through proven runtime behavior.

Read AGENTS.md, docs/ROUTER.md, the full issue, its structured research findings, all 8 tasks and dependencies. Follow the shared dev-loop build authority and coordination rules.

END USER GOAL

I open MiMITA and play normally.

Someone starts a public server.
I immediately see a notification with their name, server, map, mode and player count.
I press K or click JOIN.
I enter their server as quickly as possible.

The notification path should be at least as efficient as leaving my game and joining through the normal server browser.

IMPLEMENTATION ORDER

1. 5d4d90-t1-spec
   - Review and implement the agreed behavior and event proof contract.
   - Reuse existing networking and notification owners.

2. 5d4d90-t2-ready
   - Advertise servers only when actually ready to accept players.
   - Handle capacity, compatibility and room visibility correctly.
   - Prove server readiness and registration agree.

3. 5d4d90-t3-notice
   - Attach the working JOIN callback to the actual notification.
   - K and clicking JOIN must use the same existing connection path.
   - Preserve chat, terminal, editor and GUI text input.
   - Resolve K conflicts with update prompts.
   - Deduplicate notifications and support cancellation.

4. 5d4d90-t4-edge
   - Handle full, closed, stale, private, password-protected and incompatible servers.
   - Show specific actionable errors.
   - Avoid indefinite retries and leaving users stuck between games.

5. 5d4d90-t5-latency
   - Measure discovery-to-notification, K-to-connect and K-to-playable.
   - Compare against normal browser joining.
   - Remove unnecessary waits, redundant loading and duplicated connection work.
   - Separate network latency from map loading.

6. 5d4d90-t6-discord
   - Announce ready public servers through the existing Discord integration.
   - Support an opt-in Discord role.
   - Prevent duplicate announcements and unwanted mentions.
   - Use local webhook substitutes during testing.

7. 5d4d90-t7-fixture
   - Implement repeatable isolated real-client tests through the root dev-loop.
   - Exercise actual discovery, notification, K and click input, connection and server acceptance.
   - Keep existing user and agent runtimes untouched.

8. 5d4d90-t8-proof
   - Repeat healthy and impaired connection tests.
   - Run mutation checks and persist evidence.
   - Update the issue with actual results and remaining human acceptance.

EVENT PROOF

Reuse existing events wherever possible. Add bounded owner-level events where required.

Prove all of the following through matching client and server events.jsonl journals:

- Server becomes ready and joinable.
- Client discovers the correct server.
- Notification actually renders with a JOIN action.
- K or click selects that exact notification and room.
- Connection starts.
- Handshake completes.
- Server confirms player registration.
- Client reaches playable state.
- Failed joins report specific reasons.
- Duplicate announcements do not create duplicate joins.
- Discord announcement is delivered once when enabled.

Correlate with notice_id, join_request_id, room/session identity, build ID, run ID and timestamps.

Do not treat a queued notification or submitted connection command as successful gameplay.

BAD CONNECTION TESTING

Run repeated real-client tests with:
- Healthy local connection
- 50 ms latency
- 150 ms latency
- Packet loss
- Jitter and reorder
- Temporary blackout
- Reconnection
- Coordinator unavailable

The existing badconn simulator excludes coordinator traffic. Test coordinator failures separately.

Verify healthy clients remain unaffected.

MUTATION TESTING

Demonstrate that the proof detects:
- Missing JOIN callback
- Wrong room selected
- Duplicate notification
- Premature server advertisement
- Missing server confirmation
- Incorrect handling of full or incompatible rooms

Use isolated test mutations and never leave broken behavior in the shared tree.

BUILD AND RUNTIME

Use the approved root dev-loop build process and pinned isolated runs.

Inspect build postmortems after builds.

Record:
- Exact build and DLL generation
- Run IDs and process identities
- Client and server journal paths
- Expected and actual events
- Sample sizes and latency in milliseconds
- Mutation results
- First failing stage for any failures

Iterate until the real end-user flow works repeatedly.

COMPLETION

Do not stop after compilation or source inspection.

Complete the ordered tasks, update the spec and issue with evidence, validate the changelog, and report:

1. What the player can now do.
2. Exact files changed.
3. Before/after latency measurements.
4. Healthy and impaired test results.
5. Mutation results.
6. Journal paths proving each behavior.
7. Any remaining blockers or human acceptance needed.

Preserve unrelated edits and do not publish external Discord messages or production releases during testing.
```

## Assignment

### 2026-12-27T16:58:37.735Z — impl-5d4d90ca

Owner: impl-5d4d90ca

## Attempt

### 2026-12-27T16:59:06.336Z — impl-5d4d90ca

Source: build (build-request-e48c300f6026:requested)
Hypothesis: Implement issue-5d4d90ca6366 notice-to-K join t1-t8 (spec, ready gating, notice/action/K, edge cases, latency, Discord, fixture, proof)
Result: unknown
Files: src/network/server-browser.h, src/network/server-browser.cpp, src/network/coordinator-client.h, src/network/coordinator-client.cpp, src/network/server-ice.cpp, src/network/server.cpp, src/network/server-packets.cpp, src/network/multiplayer-context.h, src/network/multiplayer-tick.cpp, src/network/multiplayer-packets.cpp, src/engine/engine-tick.cpp, src/engine/engine-tick-state.cpp, src/engine/engine-tick-net.cpp, src/gui/gui-main.h, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/notifications/notifications.h, src/notifications/notifications.cpp, src/input/input-commands.cpp, coordinator-server/server.js
Build: build-request-e48c300f6026 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T17:16:43.971Z — impl-5d4d90ca

Source: build (build-request-2c5e227bb1f8:requested)
Hypothesis: Implement issue-5d4d90ca6366 notice-to-K join t1-t8 retry after namespace fix
Result: unknown
Files: src/network/server-browser.h, src/network/server-browser.cpp, src/network/coordinator-client.h, src/network/coordinator-client.cpp, src/network/server-ice.cpp, src/network/server.cpp, src/network/server-packets.cpp, src/network/multiplayer-context.h, src/network/multiplayer-tick.cpp, src/network/multiplayer-packets.cpp, src/engine/engine-tick.cpp, src/engine/engine-tick-state.cpp, src/engine/engine-tick-net.cpp, src/gui/gui-main.h, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/gui/menus/online-menu.h, src/host/host-coordinator-fallback.cpp, src/notifications/notifications.h, src/notifications/notifications.cpp, src/input/input-commands.cpp, coordinator-server/server.js
Build: build-request-2c5e227bb1f8 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T17:19:47.903Z — impl-5d4d90ca

Source: build (build-request-64b244247963:requested)
Hypothesis: Implement issue-5d4d90ca6366 notice-to-K join t1-t8 retry after Action aggregate fix
Result: unknown
Files: src/network/server-browser.h, src/network/server-browser.cpp, src/network/coordinator-client.h, src/network/coordinator-client.cpp, src/network/server-ice.cpp, src/network/server.cpp, src/network/server-packets.cpp, src/network/multiplayer-context.h, src/network/multiplayer-tick.cpp, src/network/multiplayer-packets.cpp, src/engine/engine-tick.cpp, src/engine/engine-tick-state.cpp, src/engine/engine-tick-net.cpp, src/gui/gui-main.h, src/gui/gui-main.cpp, src/gui/menus/online-menu.cpp, src/gui/menus/online-menu.h, src/host/host-coordinator-fallback.cpp, src/notifications/notifications.h, src/notifications/notifications.cpp, src/input/input-commands.cpp, coordinator-server/server.js
Build: build-request-64b244247963 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T17:29:02.684Z — impl-5d4d90ca

Source: build (build-request-6c785835848a:requested)
Hypothesis: Final issue-5d4d90ca6366 batch: game DLL rejection feedback plus cold EXE for server readiness/ready endpoint
Result: unknown
Files: src/network/coordinator-client.h, src/network/coordinator-client.cpp, src/network/server-ice.cpp, src/network/server.cpp, src/host/host-coordinator-fallback.cpp, src/network/multiplayer-tick.cpp, src/network/server-packets.cpp, src/engine/engine-tick.cpp, src/engine/engine-tick-state.cpp, src/notifications/notifications.cpp, src/gui/gui-main.cpp, coordinator-server/server.js
Build: build-request-6c785835848a generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:29:16.625Z — opencode

<!-- user-context:ctx-351e7c1a9e57 -->
Context: `ctx-351e7c1a9e57`
Source reference: `ses_d47735482ffeaHgT6ayAdw7sV5:msg_2b88cab84002dX2rc2K4KBLYJT`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe the root dev-loop batch build triggered for approved build request `build-request-6c785835848a` (agent impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only: do not edit/trigger/approve/stop anything. Return concise: game generation and DLL path if published, cold EXE artifact/build id if published, any compile/link errors with file:line (up to 5), build attempt/postmortem paths, and status. Check `python devscripts/dev-loop.py --status --json` and build events/postmortems as needed.
```

## User context

### 2026-12-27T17:34:17.170Z — opencode

<!-- user-context:ctx-ed1e87f249e5 -->
Context: `ctx-ed1e87f249e5`
Source reference: `ses_d476ebf2affePEHEZTN3tTPvlg:msg_2b8914164001Kx7g83HUPW7dye`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe the root dev-loop game-DLL build for already-approved `build-request-6c785835848a` (agent impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only: never edit, trigger, approve, or stop anything. Return concise: status, attempt id, published game generation and DLL path, first compile/link errors with file:line (up to 5), postmortem path. If a build control rejection or no active build appears, wait briefly for the queued reconciliation and report exactly what happened.
```

## Attempt

### 2026-12-27T17:39:42.728Z — impl-5d4d90ca

Source: build (build-request-cc4346ca8e9e:requested)
Hypothesis: Fix issue-5d4d90ca6366 K join on game-input-module dispatch path
Result: unknown
Files: src/game/game-input-module.cpp, src/notifications/notifications.h, src/notifications/notifications.cpp
Build: build-request-cc4346ca8e9e generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:39:59.882Z — opencode

<!-- user-context:ctx-8b446dfb78bb -->
Context: `ctx-8b446dfb78bb`
Source reference: `ses_d476984c5ffeEhq3xGvIngHGUw:msg_2b8967bcd002dk0ej7vMJEHxmk`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved build request `build-request-cc4346ca8e9e` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only, do not edit/trigger/approve/stop. Return concise: status, attempt id, published game generation and DLL path, first errors if any, postmortem path.
```

## Attempt

### 2026-12-27T17:46:28.740Z — impl-5d4d90ca

Source: build (build-request-8d9c2929b2fd:requested)
Hypothesis: Fix issue-5d4d90ca6366 duplicate JoinAccept reset under latency
Result: unknown
Files: src/network/multiplayer-tick.cpp
Build: build-request-8d9c2929b2fd generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:46:43.012Z — opencode

<!-- user-context:ctx-8d9bd3ed8998 -->
Context: `ctx-8d9bd3ed8998`
Source reference: `ses_d47635db0ffeYPXhGFitMTJrtm:msg_2b89ca2d2002hvBN7qWUbG4ZfT`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved build request `build-request-8d9c2929b2fd` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return concise: status, attempt id, published game generation and DLL path, first errors if any, postmortem path.
```

## User context

### 2026-12-27T17:48:55.783Z — opencode

<!-- user-context:ctx-249c34322985 -->
Context: `ctx-249c34322985`
Source reference: `ses_d476156ccffecU1RQZouCBYYVX:msg_2b89ea93c001jUa3Jn8OTrj55N`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved build request `build-request-9b4eb8dd8997` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return concise: status, attempt id, published game generation and DLL path, first errors if any, postmortem path.
```

## User context

### 2026-12-27T17:52:24.267Z — opencode

<!-- user-context:ctx-2fcf7134265b -->
Context: `ctx-2fcf7134265b`
Source reference: `ses_d475e2a82ffejSl6qISikoLh85:msg_2b8a1d65c001QM0q0vW7s9AbA2`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe build request `build-request-40cdc913940f` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return concise: status, attempt id, published game generation and DLL path, first errors if any, postmortem path.
```

## Attempt

### 2026-12-27T17:56:30.082Z — impl-5d4d90ca

Source: build (build-request-796d59acb64a:requested)
Hypothesis: Publish issue-5d4d90ca6366 duplicate JoinAccept guard after shared snapshot build failed in unrelated replay TU
Result: unknown
Files: src/network/multiplayer-tick.cpp
Build: build-request-796d59acb64a generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T17:56:49.380Z — opencode

<!-- user-context:ctx-3dbe3b5a545f -->
Context: `ctx-3dbe3b5a545f`
Source reference: `ses_d475a1d2cffePImSwx2VZ73ncC:msg_2b8a5e35b002pvsyTnpD29RIND`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved request `build-request-796d59acb64a` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return status, attempt id, published generation/DLL, first errors, postmortem path.
```

## Attempt

### 2026-12-27T18:31:21.791Z — impl-5d4d90ca

Source: build (build-request-278b06621ec3:requested)
Hypothesis: Fix issue-5d4d90ca6366 snapshot-first playable event for impaired joins
Result: unknown
Files: src/network/multiplayer-tick.cpp
Build: build-request-278b06621ec3 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T18:50:07.932Z — opencode

<!-- user-context:ctx-8b31ed84c194 -->
Context: `ctx-8b31ed84c194`
Source reference: `ses_d47294ee2ffeA8d3j8AYHRwTra:msg_2b8d6b1280010I45VlNVbWBT5q`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved request `build-request-278b06621ec3` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return status, attempt id, published generation/DLL, first errors, postmortem path.
```

## Agent suggestion

### 2026-12-27T19:07:49.694Z — impl-5d4d90ca

IMPLEMENTATION + RUNTIME PROOF UPDATE 2026-12-27

Implemented the notice-to-K/click join flow over the shared pending-connect/coordinator-ICE path. Final game generation 1663 (DLL build/game/generation-1663/game-g1663.dll, sha256 05aafc90880a76b44ffb047c1aa83208800d7789359bb74499ec2b0cc6c8484b); existing EXE artifact 2026-12-27T06:05:07.267768Z. Changelog: docs/changelog/2026-12-27/20261227_1915-server-notice-join-k-path.md (validated). Durable evidence: docs/evidence/server-notice-join/summary.json, results JSONs and copied paired journals under docs/evidence/server-notice-join/journals/.

What works/proven (gen 1663 pinned isolated runs): notice queued/displayed with working JOIN action and widget id, K via agent.input and click via agent.gui_button select the exact displayed room/notice, connect.requested within 2-9 ms, correct server player.registered with matching token fingerprint/player_id, map ready, spawn/playable. Healthy K/click and profile runs 50 ms, 150 ms, jitter, loss, reorder pass. Coordinator outage after activation failed with reason coordinator_unreachable and message Coordinator unreachable. Coordinator local contract tests prove ready-not-listed, full early reject, incompatible-version reject, one ready-only Discord post with optional role allowed_mentions and dedupe.

Measured gen1663 n=7: discovery-to-display median 1732 ms (max 2734); display delay median 15 ms; K/click-to-connect median 5 ms (max 9); K/click-to-playable median 2888 ms (max 4165); pre-connect map load median 223 ms, map fetch 0; connection handshake excluding pre-connect map median 1511 ms. Gen1655 healthy repeats: K playable 1059/1388/1860 ms; click 1490/1567 ms. Browser and notice use the same queueServerJoin; separate browser-UI timing run remains unmeasured.

Mutations proven failing at intended assertion: drop_callback (no displayed action), swap_room (activation selected wrong room), duplicate_notice (duplicate displayed count=2), omit_player_registered (no server acceptance proof), omit_playable_event (no playable), coordinator premature_advertise/duplicate_discord/skip_full_check/skip_version_check. Results in docs/evidence/server-notice-join/.

Blockers/unknowns: cold EXE rebuild is blocked by unrelated World constructor/destructor link symbols, so server.cpp/server-ice.cpp new network.server.joinable + /ice/ready are source-only and runtime readiness used existing network.room.registered + observed coordinator /list readiness + new game DLL player.registered; no production Discord message sent; blackout/reconnect and browser-UI baseline timing remain unproven (hot badconn 10/profile did not show observable counters/health transitions). Human visual acceptance remains open. Issue should remain open until those are resolved.

## User context

### 2026-12-27T19:18:33.868Z — opencode

<!-- user-context:ctx-04629a8654ef -->
Context: `ctx-04629a8654ef`
Source reference: `ses_d47b39c03ffeskF81HBuhmKFQw:msg_2b8f0b674001BmUaNv5V7orotA`

```text
Finish the remaining blockers for issue-5d4d90ca6366.

Do not repeat already-passed tests.

1. Resolve the cold EXE build blocker through the root Dev Loop.
2. Prove server-ready gating with the rebuilt EXE.
3. Prove blackout/reconnect with actual badconn events.
4. Measure browser JOIN versus K JOIN latency.
5. Launch a visible isolated run so I can personally try K to join.

Preserve other agents' work and record exact evidence.
Leave human acceptance open for me.
```

## Attempt

### 2026-12-27T19:21:17.244Z — impl-5d4d90ca

Source: build (build-request-0d6501de20ca:requested)
Hypothesis: Build and publish cold EXE with World fallback for issue-5d4d90ca6366 readiness proof
Result: unknown
Files: src/host/host-world-fallback.cpp, src/network/server.cpp, src/network/server-ice.cpp, src/host/host-coordinator-fallback.cpp
Build: build-request-0d6501de20ca generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T19:21:36.122Z — opencode

<!-- user-context:ctx-3a7657bc204e -->
Context: `ctx-3a7657bc204e`
Source reference: `ses_d470c8169ffenO9eNzIbEIzmWN:msg_2b8f37f7a001eMYUhx90V5dRg9`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe the root dev-loop batch build queued for approved request `build-request-0d6501de20ca` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only: never edit, trigger, approve, or stop anything. Report concise: success/failure, cold EXE artifact/build id/source generation if published, game generation if published, first errors with file:line (up to 5), build attempt/postmortem paths, and current dev-loop status fields.
```

## Attempt

### 2026-12-27T19:24:21.017Z — impl-5d4d90ca

Source: build (build-request-be32138862b9:requested)
Hypothesis: Badconn client launch preset + cold EXE World fallback for issue-5d4d90ca6366
Result: unknown
Files: src/network/net_mode.h, src/network/net_mode.cpp, src/main.cpp, src/network/multiplayer-tick.cpp, src/host/host-world-fallback.cpp
Build: build-request-be32138862b9 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T19:27:07.986Z — impl-5d4d90ca

Source: build (build-request-81357a9ff7b4:requested)
Hypothesis: Cold EXE build retry with World fallback, ICE movement include, badconn client preset for issue-5d4d90ca6366
Result: unknown
Files: src/network/ice/ice-server.cpp, src/host/host-world-fallback.cpp, src/network/net_mode.h, src/network/net_mode.cpp, src/main.cpp, src/network/multiplayer-tick.cpp, src/network/server.cpp, src/network/server-ice.cpp, src/host/host-coordinator-fallback.cpp
Build: build-request-81357a9ff7b4 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T19:27:27.349Z — impl-5d4d90ca

Source: build (build-request-0d6501de20ca:rejected)
Hypothesis: build build-request-0d6501de20ca reached rejected
Result: fail
Build: build-request-0d6501de20ca generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-27T19:27:27.804Z — impl-5d4d90ca

Source: build (build-request-be32138862b9:rejected)
Hypothesis: build build-request-be32138862b9 reached rejected
Result: fail
Build: build-request-be32138862b9 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## User context

### 2026-12-27T19:27:39.597Z — opencode

<!-- user-context:ctx-45d4fd07d99b -->
Context: `ctx-45d4fd07d99b`
Source reference: `ses_d4706f43dffeAFeuaMGKb5xUtT:msg_2b8f90c8d001d4Wc8IrtZNdkUT`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe the root dev-loop batch build queued for approved request `build-request-81357a9ff7b4` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Report: cold EXE published or not (artifact/build id/source generation), game generation/DLL if published, first compile/link errors with file:line up to 5, postmortem/event paths, and current dev-loop status. Wait through the cold then game targets if one fails.
```

## Attempt

### 2026-12-27T19:39:23.718Z — impl-5d4d90ca

Source: build (build-request-81357a9ff7b4:rejected)
Hypothesis: build build-request-81357a9ff7b4 reached rejected
Result: fail
Build: build-request-81357a9ff7b4 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-27T19:39:25.319Z — impl-5d4d90ca

Source: build (build-request-997803880303:requested)
Hypothesis: Badconn preset activation proof for issue-5d4d90ca6366
Result: unknown
Files: src/network/multiplayer-tick.cpp
Build: build-request-997803880303 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T19:39:44.025Z — opencode

<!-- user-context:ctx-b5b81c954a7d -->
Context: `ctx-b5b81c954a7d`
Source reference: `ses_d46fbe784ffekAYiqWQHN8tw2r:msg_2b9041a200023UQjJuUQUSe4eV`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved request `build-request-997803880303` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return status, attempt id, published generation/DLL, first errors, postmortem path.
```

## Attempt

### 2026-12-27T20:03:32.663Z — impl-5d4d90ca

Source: build (build-request-a706fbd3fe9f:requested)
Hypothesis: Badconn event build retry for issue-5d4d90ca6366
Result: unknown
Files: src/network/multiplayer-tick.cpp
Build: build-request-a706fbd3fe9f generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T20:03:50.553Z — opencode

<!-- user-context:ctx-ea3b3b680828 -->
Context: `ctx-ea3b3b680828`
Source reference: `ses_d46e5d308ffeCRn4Kiho0TWqhc:msg_2b91a2d02001DEwc8ADbsvDQ37`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved request `build-request-a706fbd3fe9f` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return status, attempt id, published generation/DLL, first errors, postmortem path.
```

## Attempt

### 2026-12-27T20:16:28.799Z — impl-5d4d90ca

Source: build (build-request-5fe6f2eb0c07:requested)
Hypothesis: Fix badconn config JSONC parsing for issue-5d4d90ca6366 blackout/reconnect proof
Result: unknown
Files: src/network/badconn/badconn-config.cpp
Build: build-request-5fe6f2eb0c07 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T20:20:14.434Z — opencode

<!-- user-context:ctx-921d38b4dde3 -->
Context: `ctx-921d38b4dde3`
Source reference: `ses_d46d6dbd2ffe0YyonIY6EnrT1M:msg_2b929261b001Bwr6LqO2Ytt4vl`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved request `build-request-5fe6f2eb0c07` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return status, attempt id, published generation/DLL, first errors, postmortem path.
```

## Attempt

### 2026-12-27T20:26:29.047Z — impl-5d4d90ca

Source: build (build-request-9f0c4156350b:requested)
Hypothesis: Publish badconn JSONC parser and server.h forward decl for issue-5d4d90ca6366
Result: unknown
Files: src/network/badconn/badconn-config.cpp, src/network/server.h
Build: build-request-9f0c4156350b generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2026-12-27T20:26:49.157Z — opencode

<!-- user-context:ctx-58dfc9a6169e -->
Context: `ctx-58dfc9a6169e`
Source reference: `ses_d46d0cbdaffeC6r5oLr6uLbrI9:msg_2b92f3539001tv2sF0j3azmx8z`

```text
You are a subagent spawned by another session.
In C:\mimita-v9, observe approved build request `build-request-9f0c4156350b` (impl-5d4d90ca, issue-5d4d90ca6366) until terminal. Read-only. Return status, attempt id, published generation/DLL, first errors up to 5, postmortem path.
```

## Attempt

### 2026-12-27T20:37:19.591Z — impl-5d4d90ca

Source: build (build-request-3323e18fe16a:requested)
Hypothesis: Badconn parser retry with correct global WeaponDefinition declaration for issue-5d4d90ca6366
Result: unknown
Files: src/network/server.h, src/network/badconn/badconn-config.cpp
Build: build-request-3323e18fe16a generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-27T20:48:26.937Z — impl-5d4d90ca

Source: build (build-request-3323e18fe16a:rejected)
Hypothesis: build build-request-3323e18fe16a reached rejected
Result: fail
Build: build-request-3323e18fe16a generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-27T20:48:28.428Z — impl-5d4d90ca

Source: build (build-request-a7c7b616015f:requested)
Hypothesis: Publish badconn JSONC parser after WeaponExecution include fix for issue-5d4d90ca6366
Result: unknown
Files: src/network/server-physical-contact-actors.cpp, src/network/badconn/badconn-config.cpp
Build: build-request-a7c7b616015f generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-27T20:48:35.950Z — impl-5d4d90ca

Message: `msg-67ecd1d94139` (build-approval)

Subject: Build approval requested: build-request-a7c7b616015f

Build request build-request-a7c7b616015f from impl-5d4d90ca is waiting for a peer decision.

Paths: src/network/server-physical-contact-actors.cpp, src/network/badconn/badconn-config.cpp
Expected seconds: 180
Why: Publish badconn JSONC parser after WeaponExecution include fix for issue-5d4d90ca6366

Reply with `agent-coord.py build approve build-request-a7c7b616015f` or `agent-coord.py build reject build-request-a7c7b616015f --reason "..."`.

## Agent discussion and suggestions

### 2026-12-27T20:48:52.802Z — impl-5d4d90ca

Message: `msg-9caf748dc8f3` (build-approval)

Subject: Build approval requested: build-request-a7c7b616015f

Build request build-request-a7c7b616015f from impl-5d4d90ca is waiting for a peer decision.

Paths: src/network/server-physical-contact-actors.cpp, src/network/badconn/badconn-config.cpp
Expected seconds: 180
Why: Publish badconn JSONC parser after WeaponExecution include fix for issue-5d4d90ca6366

Reply with `agent-coord.py build approve build-request-a7c7b616015f` or `agent-coord.py build reject build-request-a7c7b616015f --reason "..."`.

## Agent discussion and suggestions

### 2026-12-27T20:49:10.285Z — impl-5d4d90ca

Message: `msg-e94ee30acdb3` (question)

Subject: lease on server-physical-contact-actors.cpp after minimal include fix

I added one include line (#include "combat/weapon-execution.h") to src/network/server-physical-contact-actors.cpp to restore the shared build after the header split removed WeaponExecution types. Please confirm/release the lease so build-request-a7c7b616015f can be approved; no other edits by me in your leased files.

## Agent discussion and suggestions

### 2026-12-27T20:49:43.808Z — impl-5d4d90ca

Message: `msg-6d276b6d6490` (question)

Subject: second ask: lease on server-physical-contact-actors.cpp (no response recorded)

Second ask: no response to my first request. I need build-request-a7c7b616015f approved to publish the badconn JSONC parser fix; my only edit under your lease is the one-line include of combat/weapon-execution.h restoring the shared build. Continuing under the no-response lease rule unless you object.

## Attempt

### 2026-12-27T20:49:52.942Z — impl-5d4d90ca

Source: build (build-request-a7c7b616015f:rejected)
Hypothesis: build build-request-a7c7b616015f reached rejected
Result: fail
Build: build-request-a7c7b616015f generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-27T20:49:54.216Z — impl-5d4d90ca

Source: build (build-request-eb3ec2b8106b:requested)
Hypothesis: Badconn JSONC parser for issue-5d4d90ca6366
Result: unknown
Files: src/network/badconn/badconn-config.cpp
Build: build-request-eb3ec2b8106b generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T21:22:52.618Z — impl-5d4d90ca

FOLLOW-UP PROOF UPDATE 2026-12-27 (cold EXE, readiness, browser timing, badconn, visible run)

Cold EXE blocker resolved through root batch build: artifact 2026-12-27T19:28:18.986367Z/build 2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec, game generation 1670 (also 1664/1666). Added resident weak World lifetime fallback (src/host/host-world-fallback.cpp), client --badconn-preset parsing/activation, JSONC badconn config parse, and minimal shared header include repairs. Changelog: docs/changelog/2026-12-27/20261227_2130-finish-cold-exe-badconn-browser.md.

Server-ready gating with rebuilt EXE PROVEN: run 20261227_193619 target room 7PL68J6 emitted network.server.joinable ready=true before coordinator /list observation; driven K join reached playable. Evidence docs/evidence/server-notice-join/ready_gating_rebuilt_exe.json + journals/ready_gating_rebuilt_exe.

Browser JOIN vs K JOIN measured (rebuilt EXE, gen1670): browser run 20261227_212004 selection->connect 22 ms, selection->playable 2111 ms; K run 20261227_212052 selection->connect 5 ms, selection->playable 2254 ms. Both correct room/player/playable and same shared queue; evidence browser_join_final.json, k_join_final.json.

Badconn: launch preset now actually activates with actual event network.badconn.preset-applied (loaded=true, applied=true, active=true, preset=10/21, preset_count=15), runs 20261227_211251/211729. Observed effects (playable delayed to ~6.2-6.6s) but NO health/reconnect transition in observation windows; blackout/reconnect health transition remains unproven and is NOT claimed.

Visible isolated run left online for human acceptance: watcher run 20261227_212133, target run 20261227_212143, room VEXTW2G, local coordinator http://127.0.0.1:60277; notice displayed and processes online. Evidence visible_open.json. Notice lifetime 30s; rerun helper for fresh notice.

Human acceptance remains open.
