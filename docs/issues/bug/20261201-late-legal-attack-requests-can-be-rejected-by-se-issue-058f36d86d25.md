# issue-058f36d86d25: Late legal attack requests can be rejected by server cooldown while tick processing falls behind

## Human report (verbatim, immutable)

> "and how to get no cooldown issue liek if server is slower than 60hz then cooldown doesnt happen&#x20;
> like how do wedo that so like
> it just adds to tthe evnet queue
> do we have a packet event queue? like processing packet 500 right now but slower so its just gonna process them all over time like&#x20
> i shot and thats packet 550 but its like 20hz&#x20
> 
> i want to make code edits and fix but not sur ehwat the rpoblem evenis"


## Agent suggestion

### 2026-12-01T02:23:00.808Z — cooldown-queue-investigation

Evidence-backed hypothesis: the attack packet contract already contains clientSimulationTick, requestId, and basedOnInputSequence; the server currently calls handleAttackRequest immediately while draining transport events, and cooldown validation uses the current server processing tick. Therefore under stalled server ticks, multiple distinct shots can share one processing tick and be judged on the wrong timeline. The client pendingAttackRequests map is only retry/ack state, not a server action queue; dedup result cache does not preserve legal late actions. Proposal: map and validate each request's action tick, enqueue a bounded copy of each unique request, resolve queued requests in validated action-time/sequence order inside authoritative sim opportunities, compare cooldown against action tick, cap work and history age, and log receive/action/process ticks plus queue delay/depth/Hz and explicit expiry. Preserve fire cadence and never apply damage outside the tick. Separate finding: server.cpp limits catch-up and drops tick debt, so queueing preserves discrete inputs but does not restore 60 Hz throughput or wall-clock cooldown duration. Before implementation, verify tick mapping and current simulation phase call sites; add a pinned event-level overloaded-run proof.

## Review (supported)

### 2026-12-01T02:29:32.234Z — cooldown-queue-investigation

Reviewer: cooldown-queue-investigation

Direct live evidence (run 20261201_021044, build dfe2f954..., client journal events-0001.jsonl and server journal events.jsonl): client local request 351 used rocket_launcher at 2026-12-01T02:27:01.402Z; server accepted it at tick 8498 at 02:27:01.474Z and set next_allowed_fire_tick=8543. Client request 356 was sent at 02:27:04.973Z; server rejected it at tick 8521 at 02:27:05.023Z with network.combat.cooldown_reject, while 22 ticks remained. The configured rocket_launcher fire_delay is 0.75 s (=45 ticks at 60 Hz). Wall time between request attempts was 3.57 s, while the server advanced only 23 ticks (~6.4 ticks/s), so a tick-based 0.75 s cooldown stretched to about 7 s at this throughput. This confirms the visible wall-clock cooldown delay under slow server ticking. It does not prove the request was legal in simulation-time: current contract is tick-based. Also, AttackRequestPacket.clientSimulationTick is currently stamped from mpFireRenderTick (last rendered server-world tick), not an independent client action clock. Therefore an event queue alone cannot decide whether 3.57 wall seconds should expire a simulation-time cooldown. Need a product decision: keep cooldown in simulation time and queue/order legal action events, or make cooldown duration wall-clock based under overload (with a trustworthy clock/anti-cheat mapping). The issue stays open pending that choice; no code behavior changed.

## Agent suggestion

### 2026-12-01T02:43:28.687Z — cooldown-queue-design

The latest user clarification resolves wall time: cooldown is simulation-time based, and the user is considering a persistent 60 Hz client tick plus a server action queue. One behavior choice remains before code: when client action time advances 45 ticks while a 0.33x server world advances only 15 ticks, should the second shot be legal based on 45 validated client-action ticks and wait in the queue for authoritative processing, or remain illegal until 45 authoritative server simulation ticks pass? The existing attack packet's clientSimulationTick is the rendered server-world tick used for rewind, while its basedOnInputSequence currently references movementSequence; neither is already a separate validated client action clock. Keep these separate. Recommend a client-action tick field validated against accepted input sequence/history, queue unique requests in action-time order, and apply each only in authoritative simulation. Queueing cannot recover dropped server tick debt or raise throughput. Evidence: live run 20261201_021044 req351 accepted at server tick8498, req356 rejected at tick8521 after 3.57 wall seconds; 23 server ticks advanced and 22 cooldown ticks remained. Context ctx-68391de4cf18.

## Agent suggestion

### 2026-12-01T03:04:30.481Z — network-hit-cooldown-spec

Decision confirmed in user context ctx-beeb76e8616c: weapon cooldown legality follows validated persistent 60 Hz clientActionTick. At 45 client ticks with 15 server-world ticks, the shot is ready and queues for authoritative processing. Keep it separate from clientSimulationTick used for rewind; validate monotonic rate against accepted input sequence and server ingress time; deduplicate by request ID; backlog alone never produces cooldown rejection. Preserve bounded queue/backpressure and explicit terminal failure reasons. Live run 20261201_021044 supports this behavior.

## Agent suggestion

### 2026-12-01T03:10:05.557Z — network-hit-cooldown-spec

Correction to my earlier evidence interpretation, based on src/terminal/weapon-commands.cpp:238-245 and multiplayer-tick.cpp:3775. The logged client_tick in weapon.attack.local_request is mpContext.tick, which increments once per mpTick update and is not the persistent 60 Hz client simulation tick. The fixed client action counter is MultiplayerContext.clientSimulationTick, while AttackRequestPacket.clientSimulationTick is separately stamped from the rendered server-world tick. Therefore the current run cannot prove whether request 586 was legal in client action time; it proves only that it was rejected by the server cooldown gate and shown as HIT REJECTED. Req 587 was rejected by that gate after the server advanced only one tick, but its validated action tick was not logged. This is strong backlog suspicion, not proof of false rejection until clientActionTick is recorded. The proposed spec must add a distinct packet action tick and correlated events before attributing legality.

## Agent suggestion

### 2026-12-03T19:19:17.421Z — shot-and-swarm

Implemented the wall-clock queued-fire slice in gen987 (build game-dll-20261203T185334678445Z-fba98d, 206.9s, 60 sources). ServerWeaponRuntime now owns lastFireMs/cadenceMs plus a depth-4 queued attack array; an early request is queued (250ms max age, deduped against client retries) and drained from the world tick through the same handleAttackRequest path, with request-time rewind and an informational ammo reservation/refund. Funnel records: weapon.attack.local_request/local_result (client), received/queued/fired/rejected (server), weapon.shot.hit, and 1Hz player.combat.window. Task-3 rewind/predicted-projectile ownership was already implemented and is reused. Live proof is partly blocked: run 20261203_191244 produced 42 local_request -> 42 server result -> 42 rejected{spawn_invalid} with exactly one terminal per request_id, because the client's spawn generation advanced 1->3 while the reliable spawn activations were lost (network.server.reliable-event.delivery-degraded attempts-exhausted). Focused on issue-d2a8614db704. A second build (request 7e4da01ed47d) adds the received event and a HUD tick-domain fix.

## Agent discussion and suggestions

### 2026-12-03T19:24:48.151Z — shot-and-swarm

Message: `msg-1fd13e95e11d` (build-approval)

Subject: Build approval requested: build-request-368233f593cf

Build request build-request-368233f593cf from shot-and-swarm is waiting for a peer decision.

Paths: src/network/server-attack.cpp, src/engine/engine-tick-ui-game-hud.cpp
Expected seconds: 120
Why: Retry shot funnel received record + queued HUD after unrelated gamepad-input compile failure

Reply with `agent-coord.py build approve build-request-368233f593cf` or `agent-coord.py build reject build-request-368233f593cf --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T19:24:48.342Z — shot-and-swarm

Message: `msg-c374dc26ba9e` (build-approval)

Subject: Build approval requested: build-request-368233f593cf

Build request build-request-368233f593cf from shot-and-swarm is waiting for a peer decision.

Paths: src/network/server-attack.cpp, src/engine/engine-tick-ui-game-hud.cpp
Expected seconds: 120
Why: Retry shot funnel received record + queued HUD after unrelated gamepad-input compile failure

Reply with `agent-coord.py build approve build-request-368233f593cf` or `agent-coord.py build reject build-request-368233f593cf --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T19:24:54.626Z — shot-and-swarm

Message: `msg-b861f3755bf4` (build-approval)

Subject: Build approval requested: build-request-368233f593cf

Build request build-request-368233f593cf from shot-and-swarm is waiting for a peer decision.

Paths: src/network/server-attack.cpp, src/engine/engine-tick-ui-game-hud.cpp
Expected seconds: 120
Why: Retry shot funnel received record + queued HUD after unrelated gamepad-input compile failure

Reply with `agent-coord.py build approve build-request-368233f593cf` or `agent-coord.py build reject build-request-368233f593cf --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T19:24:54.846Z — shot-and-swarm

Message: `msg-84ebd3eccd26` (build-approval)

Subject: Build approval requested: build-request-368233f593cf

Build request build-request-368233f593cf from shot-and-swarm is waiting for a peer decision.

Paths: src/network/server-attack.cpp, src/engine/engine-tick-ui-game-hud.cpp
Expected seconds: 120
Why: Retry shot funnel received record + queued HUD after unrelated gamepad-input compile failure

Reply with `agent-coord.py build approve build-request-368233f593cf` or `agent-coord.py build reject build-request-368233f593cf --reason "..."`.

## Agent suggestion

### 2026-12-03T22:41:25.296Z — shot-and-swarm-2

Shot-queue proof on gen1009, run 20261203_223415 (TDM/atdm, server+client): 25 shoot commands -> 25 weapon.attack.local_request -> 25 weapon.attack.received/result -> 24 weapon.attack.fired, 1 rejected aim_invalid, 0 cooldown/spawn_invalid/weapon_not_equipped. 5 of the fired shots were rocket_launcher (weapon_def_network_id 8) and produced 5 server.projectile.spawn records. 18 lives activated on both sides; 712 blood effects. The invariant report is green for spawn.activates, attack.first_accepted, respawn.activates_and_equips, reliable.spawn_acked, damage.presentation, server_alive, server_bind, server.tick_alive. The queue/cadence is now simulation-time based; no early rejection was observed. Remaining reds are launch.mode_started/room_code_visible (dev-loop, leased) and reliable.session_adopted (high; 3 rotation mismatches, spawn adoption still worked).
