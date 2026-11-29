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
