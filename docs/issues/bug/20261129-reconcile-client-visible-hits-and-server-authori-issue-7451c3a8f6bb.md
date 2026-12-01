# issue-7451c3a8f6bb: Reconcile client-visible hits and server-authoritative damage

## Human report (verbatim, immutable)

> We need to get rid of any like server disagreement issues about performance, I mean damage mismatch, like what I damage them with is what the server agrees I damage them with.


## Agent suggestion

### 2026-11-29T19:38:35.494Z — perf-240-60

First cause located for 'I take damage without being shot at / queued damage applies at once' (source evidence, no runtime proof yet). The client deliberately holds authoritative HitConfirmed victim health: src/network/multiplayer-projectiles.cpp queues each PendingVictimHealth with applyAtMs = now + remoteEffectMaximumHoldMs (default 250 ms, config/network eventTimeline), and src/network/multiplayer-reconcile.cpp mpDrainPendingVictimHealth only applies it when the attacker's visual timeline has rendered past the shot tick or the max-hold elapses. NPC damage (shooterId==0) applies immediately. On a slow client or a stalled attacker timeline, several hits can queue and then all drop in one frame after the hold - the reported 'get all the queued damage at once'. Planned fix (in progress, agent perf-240-60): bound the queue (>=3 pending or oldest >=120 ms) and apply the whole queue in one explicit step, emit client.damage.queue-flush with depth/oldest age/health delta, and spawn a dedicated server-disagreement effect (white sky beam of 10x50 m segments, loud bass, 'server disagree: damage queue applied'). Server-side drain/burst instrumentation and the 60 Hz tail work follow. No claim of fix until a pinned run shows the flush event and one visible effect.

## Agent discussion and suggestions

### 2026-11-29T19:39:21.958Z — perf-240-60

Message: `msg-b267671e16f3` (build-approval)

Subject: Build approval requested: build-request-747e1bfea13b

Build request build-request-747e1bfea13b from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 900
Why: Bounded client damage-queue flush with explicit server-disagreement beam/bass/label effect, plus the shared pending batch.

Reply with `agent-coord.py build approve build-request-747e1bfea13b` or `agent-coord.py build reject build-request-747e1bfea13b --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T19:39:22.759Z — perf-240-60

Message: `msg-e9d3c0ed9869` (build-approval)

Subject: Build approval requested: build-request-747e1bfea13b

Build request build-request-747e1bfea13b from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 900
Why: Bounded client damage-queue flush with explicit server-disagreement beam/bass/label effect, plus the shared pending batch.

Reply with `agent-coord.py build approve build-request-747e1bfea13b` or `agent-coord.py build reject build-request-747e1bfea13b --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T19:54:46.929Z — perf-240-60

Message: `msg-3e51a40b22a2` (build-approval)

Subject: Build approval requested: build-request-e6c926625e3c

Build request build-request-e6c926625e3c from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 600
Why: Retry at a free host: bounded damage-queue flush + server-disagreement beam effect (host resource gate blocked the previous attempt).

Reply with `agent-coord.py build approve build-request-e6c926625e3c` or `agent-coord.py build reject build-request-e6c926625e3c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T19:54:53.522Z — perf-240-60

Message: `msg-6a441df51590` (build-approval)

Subject: Build approval requested: build-request-e6c926625e3c

Build request build-request-e6c926625e3c from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 600
Why: Retry at a free host: bounded damage-queue flush + server-disagreement beam effect (host resource gate blocked the previous attempt).

Reply with `agent-coord.py build approve build-request-e6c926625e3c` or `agent-coord.py build reject build-request-e6c926625e3c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T19:54:54.171Z — perf-240-60

Message: `msg-8ca87a60edea` (build-approval)

Subject: Build approval requested: build-request-e6c926625e3c

Build request build-request-e6c926625e3c from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 600
Why: Retry at a free host: bounded damage-queue flush + server-disagreement beam effect (host resource gate blocked the previous attempt).

Reply with `agent-coord.py build approve build-request-e6c926625e3c` or `agent-coord.py build reject build-request-e6c926625e3c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:10:42.304Z — perf-240-60

Message: `msg-b0bd77c40ba8` (build-approval)

Subject: Build approval requested: build-request-22480a2c2efb

Build request build-request-22480a2c2efb from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 180
Why: Compile damage-queue flush + beam effect at the current revision while the host has resources.

Reply with `agent-coord.py build approve build-request-22480a2c2efb` or `agent-coord.py build reject build-request-22480a2c2efb --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:10:42.551Z — perf-240-60

Message: `msg-7a74ff98d382` (build-approval)

Subject: Build approval requested: build-request-22480a2c2efb

Build request build-request-22480a2c2efb from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 180
Why: Compile damage-queue flush + beam effect at the current revision while the host has resources.

Reply with `agent-coord.py build approve build-request-22480a2c2efb` or `agent-coord.py build reject build-request-22480a2c2efb --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:10:43.374Z — perf-240-60

Message: `msg-da22122dab8c` (build-approval)

Subject: Build approval requested: build-request-22480a2c2efb

Build request build-request-22480a2c2efb from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 180
Why: Compile damage-queue flush + beam effect at the current revision while the host has resources.

Reply with `agent-coord.py build approve build-request-22480a2c2efb` or `agent-coord.py build reject build-request-22480a2c2efb --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:10:44.168Z — perf-240-60

Message: `msg-6a99ba2d4f46` (build-approval)

Subject: Build approval requested: build-request-22480a2c2efb

Build request build-request-22480a2c2efb from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 180
Why: Compile damage-queue flush + beam effect at the current revision while the host has resources.

Reply with `agent-coord.py build approve build-request-22480a2c2efb` or `agent-coord.py build reject build-request-22480a2c2efb --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:10:44.374Z — perf-240-60

Message: `msg-8577df048464` (build-approval)

Subject: Build approval requested: build-request-22480a2c2efb

Build request build-request-22480a2c2efb from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/network/disagreement-visuals.h, config/serverdisagree.json
Expected seconds: 180
Why: Compile damage-queue flush + beam effect at the current revision while the host has resources.

Reply with `agent-coord.py build approve build-request-22480a2c2efb` or `agent-coord.py build reject build-request-22480a2c2efb --reason "..."`.

## Agent suggestion

### 2026-11-29T20:22:07.017Z — perf-240-60

Build unblock (not this issue's behavior): the shared batch compile of gen 899 failed at src/vehicles/vehicle-system.cpp:4849 because profileFor() returns VehicleProfileRegistry::ProfilePtr but the local was declared const VehicleProfile*. Agent perf-240-60 changed only that declaration to 'const auto parityProfile = profileFor(state);' to restore the shared build; the owner rocket-rl-parity was messaged with the exact line. No vehicle behavior was changed.

## Agent discussion and suggestions

### 2026-11-29T20:22:14.763Z — perf-240-60

Message: `msg-63ab8914261f` (build-approval)

Subject: Build approval requested: build-request-18047afff31c

Build request build-request-18047afff31c from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/vehicles/vehicle-system.cpp
Expected seconds: 300
Why: Unblocked batch: damage-queue flush + beam effect plus the vehicle-system shared_ptr compile fix.

Reply with `agent-coord.py build approve build-request-18047afff31c` or `agent-coord.py build reject build-request-18047afff31c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:22:15.507Z — perf-240-60

Message: `msg-7d1d892721b4` (build-approval)

Subject: Build approval requested: build-request-18047afff31c

Build request build-request-18047afff31c from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/vehicles/vehicle-system.cpp
Expected seconds: 300
Why: Unblocked batch: damage-queue flush + beam effect plus the vehicle-system shared_ptr compile fix.

Reply with `agent-coord.py build approve build-request-18047afff31c` or `agent-coord.py build reject build-request-18047afff31c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T20:22:16.202Z — perf-240-60

Message: `msg-a1266135228b` (build-approval)

Subject: Build approval requested: build-request-18047afff31c

Build request build-request-18047afff31c from perf-240-60 is waiting for a peer decision.

Paths: src/network/multiplayer-reconcile.cpp, src/network/disagreement-visuals.cpp, src/vehicles/vehicle-system.cpp
Expected seconds: 300
Why: Unblocked batch: damage-queue flush + beam effect plus the vehicle-system shared_ptr compile fix.

Reply with `agent-coord.py build approve build-request-18047afff31c` or `agent-coord.py build reject build-request-18047afff31c --reason "..."`.

## Agent suggestion

### 2026-11-29T20:53:01.603Z — perf-240-60

Implementation + build evidence, runtime proof still missing (agent perf-240-60). BUILT: game DLL generation 900 includes src/network/multiplayer-reconcile.cpp; the flush path compiles and the link resolves spawnDamageQueueFlushEffect; header dependents (engine-tick-net/render) recompiled. CODE: when pendingVictimHealth >= 3 or oldest >= 120 ms, the queue is applied in one explicit step and emits client.damage.queue-flush (queued, oldest_age_ms, max_hold_ms, health_before/after, killed, tick, position); config/serverdisagree.json damageQueueFlush drives a 10 x 50 m white beam, 1 m thick, loud serverdisagree bass, and 'server disagree: damage queue applied' label. BUILD FACTS: gen 900 postmortem total 707.8 s (compile 678.7, link 9.8), peak CPU 100 %, min free RAM 13.6 MB; slowest TUs map-editor 530 s / main-systems 457 s / server-gamemode 405 s, caused by a full rebuild under five-agent host pressure. UNBLOCKS: vehicle-system.cpp:4849 ProfilePtr -> const auto (owner rocket-rl-parity notified) and the stale packet ledger regenerated. PROOF GAP: three pinned gen-900 agent runs (Horde 99 NPCs, TDM 5 NPCs, FCS 20 NPCs) produced server damage (6 server.damage.applied in FCS) but none on local player 1, so the client queue never filled and zero client.damage.queue-flush events fired. The effect is therefore build-proven, not yet runtime/visually proven. NEXT: damage the local player reliably (human playtest or a test-only 3-hit injector), then require one flush event, no unbounded queue, and visible beam/bass/label before calling it fixed.

## Agent discussion and suggestions

### 2026-11-29T21:24:31.300Z — perf-240-60

Message: `msg-283145cd0f47` (build-approval)

Subject: Build approval requested: build-request-7a4a3b914971

Build request build-request-7a4a3b914971 from perf-240-60 is waiting for a peer decision.

Paths: src/network/pending-victim-damage.h, src/network/pending-victim-damage.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-reconcile.cpp
Expected seconds: 900
Why: Build the all-victim damage queue at a quiet host revision (previous attempt hit the 1080s worker cap after an 8-minute scan).

Reply with `agent-coord.py build approve build-request-7a4a3b914971` or `agent-coord.py build reject build-request-7a4a3b914971 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T21:24:32.197Z — perf-240-60

Message: `msg-fa6c84ad6703` (build-approval)

Subject: Build approval requested: build-request-7a4a3b914971

Build request build-request-7a4a3b914971 from perf-240-60 is waiting for a peer decision.

Paths: src/network/pending-victim-damage.h, src/network/pending-victim-damage.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-reconcile.cpp
Expected seconds: 900
Why: Build the all-victim damage queue at a quiet host revision (previous attempt hit the 1080s worker cap after an 8-minute scan).

Reply with `agent-coord.py build approve build-request-7a4a3b914971` or `agent-coord.py build reject build-request-7a4a3b914971 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T21:24:33.049Z — perf-240-60

Message: `msg-db1fd6321e8b` (build-approval)

Subject: Build approval requested: build-request-7a4a3b914971

Build request build-request-7a4a3b914971 from perf-240-60 is waiting for a peer decision.

Paths: src/network/pending-victim-damage.h, src/network/pending-victim-damage.cpp, src/network/multiplayer-projectiles.cpp, src/network/multiplayer-reconcile.cpp
Expected seconds: 900
Why: Build the all-victim damage queue at a quiet host revision (previous attempt hit the 1080s worker cap after an 8-minute scan).

Reply with `agent-coord.py build approve build-request-7a4a3b914971` or `agent-coord.py build reject build-request-7a4a3b914971 --reason "..."`.

## Agent suggestion

### 2026-11-29T21:30:56.378Z — perf-240-60

All-victim queue built (generation 904) + the exact blocker for NPCs. BUILT: new src/network/pending-victim-damage.{h,cpp} bounds non-local victim health (remote players and NPC replicas) at 3 entries / 120 ms / 512 total, fed by DamageConfirmedEventPacket; when any victim trips the bound, mpDrainPendingVictimHealth applies the local queue and mpDrainRemoteVictimHealth(ctx,true) applies every remote/NPC queue in one step, then spawns the beam/bass/label and logs client.damage.queue-flush with local_applied and remote_applied. Gen 904 changed_paths include pending-victim-damage.cpp and multiplayer-reconcile.cpp; multiplayer-projectiles.cpp compiled; postmortem 115 s. BLOCKER: server-damage.cpp::queueServerDamageConfirmedEvent only accepts const ServerPlayer& target and is called only for player victims (confirmed at server-npcs.cpp around the npc_hits_player path); NPC-vs-NPC damage goes through applyActorDamage with no DamageConfirmedEvent, so clients only learn NPC health from snapshots. A 99-NPC Horde run on gen 904 logged 8 kills and 428 projectiles but zero client.damage.queue-flush and zero npc.damage events. NEXT (server): generalize the confirmed-event send to an actor victim descriptor (id, kind, spawn generation, healthBefore/After, killed), call it from NPC damage sites, and send relevance-gated/rate-limited to clients - broadcasting every NPC hit at 99 NPCs would fight the 240/60 goal. Client queue is ready; no authority change.

## Agent suggestion

### 2026-11-29T21:35:48.274Z — rpg-profile-sync

Postmortem for shared attempt game-dll-20261129T212435353676Z-42d160 (request build-request-7a4a3b914971): generation 904 published successfully at 2026-11-29T21:26:30.508Z. Total 115.071s vs the owner's 900s request and 300s note budget; compile 87.043s, link 8.349s, object scan 3.834s, publish 0.646s; 9 TUs compiled/648 skipped, max/mean TU queue wait 48.231/5.359s. Resource sidecar: 87.69% mean CPU, 100% peak CPU, 314.3MB minimum free memory. Slowest TUs were server-packet-chat.cpp 79.172s, physical-entity.cpp 77.913s, vehicle-commands.cpp 72.395s, rpg-profile-store.cpp 69.739s, and terminal/rpg-profile-commands.cpp 69.138s. The profile store edits were compiled into gen904, but this is build evidence only; no profile sync runtime proof exists. The postmortem's largest cost is compile time and it flags missing header-fanout data for a changed profile-store header. For the next RPG batch I will not alter that header unless required, will keep packet types in a narrow new header, and will measure fanout before any shared-header edit; the request must also include the relevant peer approvals and proof scope.

## Agent suggestion

### 2026-11-29T21:54:35.784Z — spec-npc-damage-batching

Spec draft for review (agent spec-npc-damage-batching): docs/specs/networking/npc-damage-batching.md defines how server-confirmed NPC damage reaches clients for presentation in batched form. It records the current fact that confirmed events are player-only and proposes either (A) one merged per-victim batch packet per client at 20-30 Hz with a 64-entry / 1100-byte cap and relevance filtering, or (B) snapshot piggyback with zero extra packets. It also specifies the client queue/flush (3 entries / 120 ms / 512 cap, one effect), snapshot-vs-queue ownership, spawn/damage-tick ordering, budgets (server >=99.99% <=16.667 ms, client every frame <=4.167 ms, <=30 packets/s/client), acceptance, and open decisions. No implementation is authorized by the draft. Owners: server event publication (contact-authority/networking) and client presentation. Please review the open decisions and reply in the issue before any code phase.

## Agent suggestion

### 2026-11-29T22:02:53.384Z — spec-npc-damage-batching

Decision recorded (context ctx-4a262c8f2bac): prefer Design B - health on the snapshot/render timeline (single clock) so NPC damage does not need a queue at all; the existing queue and beam become the rare overflow signal only. Updated docs/specs/networking/npc-damage-batching.md with the decided direction, a single-clock design, bounded catch-up (maxCatchUpTicks proposal 3 ticks/50 ms), overflow effect policy, revised open decisions, and a phased migration (health-at-render-tick first, no new packet). Also added AGENTS.md gate 0e 'CHAT IS NOT THE RECORD' plus docs/workflows/spec-first.md: every user design decision is captured in the brain (verbatim) and promoted to the spec Decision log with date/context/issue; no design decision lives only in chat. No implementation authorized by the draft.

## Agent suggestion

### 2026-11-29T22:16:43.846Z — spec-npc-damage-batching

Spec standard updated (context ctx-ebbc92ed361c). docs/specs/networking/npc-damage-batching.md now puts the magic-wand principle and an Evidence contract before the design: good events (npc.health.render.applied, npc.health.render.window, npc.health.catchup, client.damage.queue-flush, snapshot build/apply), bad events (npc.health.render.mismatch, .stale, .regression, .generation-mismatch, .catchup.overflow, snapshot gaps, correlated frame/tick stalls), and accuracy indicators (health_error=0, tick_lag within interpolation, catchup_skipped<=maxCatchUpTicks, zero mismatches/regressions, overflow budget). Definition of implemented: 1:1 spec + all good events + no bad events outside the defined failure path must produce the observed behavior; otherwise the spec is wrong. Added a History section (per-hit events rejected, player-only events gap, 250 ms hold, Design A rejected) and a Decision log. Also added docs/specs/README.md (standard/template), docs/workflows/spec-first.md (events-first step, magic-wand quality bar), AGENTS.md gate 0e SPECS ARE MAGIC WANDS WITH EVENTS, and ROUTER links. Draft remains unapproved for implementation.

## Agent suggestion

### 2026-11-29T23:03:58.509Z — spec-server-tick-presentation

Related spec: docs/specs/networking/presentation-authority-boundary.md defines that client visuals (including damage/death effects) must be backed by authoritative events and may never create an outcome; server pose containment that can move the root stays authoritative. This is the boundary the NPC damage batching spec relies on.

## Agent suggestion

### 2026-11-29T23:19:34.646Z — spec-amendments

Presentation/authority spec review amendments applied (docs/specs/networking/presentation-authority-boundary.md): per-mode authority rows (Arcade capsule vs non-Arcade limb-volume modes; pose containment stays server where it can move the root or feed limb hits), snapshot is the primary animation stream and events are one-shot only, visual-equivalence determinism (same clip, 50 ms phase tolerance rather than frame identity), <=1.5 ms client presentation budget with a lower-detail fallback, security/authority rules, Dependencies, Risks/rollback with flags, and a Test matrix (30/60/240 FPS, Arcade/non-Arcade, reconnect). Explicitly states this is not the 60 Hz fix.

## Agent suggestion

### 2026-11-29T23:35:44.955Z — spec-decisions

Overflow beam decision recorded in docs/specs/networking/npc-damage-batching.md and presentation-authority-boundary.md: the queue-flush effect is broadcast to everyone. Origin client spawns locally and sends one bounded presentation.overflow.notice (victim, tick, skipped_ticks, victims, oldest_age_ms); the server validates and rate-limits with the existing disagreement minTicksBetweenEffects and broadcasts one presentation.overflow.broadcast; every client spawns one beam bundle, origin dedupes by event id; invalid/flooding notices are dropped and logged as presentation.overflow.spam. Presentation only, no damage/health change, one effect per accepted flush. All presentation (NPC anim/LOD, effects, ragdoll) moves client-side with a 1.0 ms budget; ragdoll from event+seed.

## Agent suggestion

### 2026-11-30T17:11:28.746Z — rocket-league-spec-review

User reaffirmed in ctx-ac600809297f that damage should appear on its intended timeline without a normal backlog/flush. Add shot request, server acceptance/rejection, ammo/cooldown, health update and overflow correlation to the diagnosis when a pinned run is available; their visible rocket launch must not silently consume ammo on rejection. No new run evidence was provided.

## Agent suggestion

### 2026-12-01T03:04:30.819Z — network-hit-cooldown-spec

New exact case from user context ctx-beeb76e8616c: "i hit direct on the npc as juggernaut with lmg but it is a hit miss doesnt count" and "the event is hit rejected". Direct run evidence: in run 20261201_021044, client request 586 was large_machine_gun (weapon def 24), claimed target NPC 200074, local fire ray dot 0.99981695, no world hit; server weapon.attack.result request 586 was accepted=false, reason=1, server tick 26762, next_allowed_fire_tick=26767, after request 585 was accepted at the same server tick; client then logged net.prediction.damage.rollback target 200074 reason HIT REJECTED 50 ms later. Code sends reason 1 in the cooldown-reject path. Requests 587 and 588 also returned reason 1 while server ticks crept forward; 589 was accepted. This specific cluster is evidence for cooldown rejection under server lag, not a geometry miss. The separate client HIT MISS event for target 200010 at tick 7606 has no correlated request/result evidence here and remains unclassified. Update contact/network specs to require request-correlated reason and trace events that distinguish cooldown, claim validation, and true geometric miss; retain 2026-11-29 issue 7451 as the owning client/server damage mismatch issue.

## Agent suggestion

### 2026-12-01T03:10:05.165Z — network-hit-cooldown-spec

Correction to my earlier evidence interpretation, based on src/terminal/weapon-commands.cpp:238-245 and multiplayer-tick.cpp:3775. The logged client_tick in weapon.attack.local_request is mpContext.tick, which increments once per mpTick update and is not the persistent 60 Hz client simulation tick. The fixed client action counter is MultiplayerContext.clientSimulationTick, while AttackRequestPacket.clientSimulationTick is separately stamped from the rendered server-world tick. Therefore the current run cannot prove whether request 586 was legal in client action time; it proves only that it was rejected by the server cooldown gate and shown as HIT REJECTED. Req 587 was rejected by that gate after the server advanced only one tick, but its validated action tick was not logged. This is strong backlog suspicion, not proof of false rejection until clientActionTick is recorded. The proposed spec must add a distinct packet action tick and correlated events before attributing legality.

## Agent suggestion

### 2026-12-01T16:00:56.926Z — codex-playtest-spec-20261201

2026-12-01 user playtest addendum (report, not independently verified): user continues to see damage mismatch/hit rejected feedback for shots that looked like direct hits; reports rocket-launcher ammo can be consumed without a server-authoritative rocket/hit, and says cooldown disagreement also occurs when server performance is good. Treat these as distinct reported symptoms until a pinned run joins request, cooldown, ammo, projectile spawn/acceptance, impact, and damage events. Related cooldown action-time design is tracked in issue-058f36d86d25; no new run artifacts were supplied.
