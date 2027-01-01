2026 11 17 0949 jorj

Implementation table: [network-event-contract.md](network-event-contract.md).
The canonical trace tool is `devscripts/network_trace.py`.

"Total networking event contract
The goal is one followable chain: every state-changing step emits exactly one event with the stage, result, owner, correlation, timing, and next expected step. StructuredLogger already adds run_id, pid, instance_id, event_id, wall_time, source, line, and func; network events must never use line 0 or anonymous printf as their only evidence.

Common envelope
Every network event should carry:

correlation_id: conn:<connection_attempt_id>, reconnect:<attempt_id>, snap:<server_tick>, or swap:<generation>.
connection_id: stable for the session, unchanged across reconnect.
attempt_id: increments once per reconnect attempt, never per frame.
stage: requested, started, validated, sent, received, accepted, rejected, applied, expired, failed, skipped.
result: ok, retry, degraded, terminal, intentional_swap.
reason_code: stable machine name, not prose only.
role: client or server.
transport: udp, ice, or none.
local_endpoint, remote_endpoint.
player_id, server_slot_state, token_fingerprint (never the raw token).
generation, old_generation, build_id, config_revision.
client_tick, server_tick, snapshot_tick, sequence.
duration_ms, queue_depth, bytes, chunks.
last_heard_age_ms, snapshot_age_ms, stale_threshold_ms, hard_timeout_ms, grace_remaining_ms.
attempt, max_attempts, interval_ms, backoff_ms.
next_expected_event: the literal next event name in the chain, so a reader can follow it without guessing.
Lifecycle event names
Startup and config

network.config.loaded / network.config.reloaded: path, revision, changed keys, all timing values.
network.client.connect.requested: direct/room, address or room code, map, player name, password-protected flag.
network.client.connect.preflight: build/generation match, map present, config valid.
network.hotswap.suspend: old/new generation, connection ID, active socket, snapshot age at suspend.
network.hotswap.resume: swap duration, packets drained, first snapshot expected.
Transport

network.client.transport.open: UDP/ICE, local bind, socket/agent state.
network.client.ice.state: every ICE state change, candidate pair, local/remote candidate type, elapsed.
network.client.transport.ready: remote endpoint, selected path, setup duration.
network.client.transport.failed: stage, OS error, peer endpoint, retry eligibility.
network.client.transport.closed: normal/leave/timeout/reload, bytes transferred, queue depth.
## Session lifecycle

Join, map, spawn, death, respawn, inventory, equipped identity, and match-state
are owned by the session state machine in
[`session-lifecycle.md`](session-lifecycle.md). Spawn/death/respawn/equip use
the reliable ordered contract, not only the event-deduplicated envelope. A
session change is announced and adopted by the client; a spawn ACK timeout
re-publishes and then recovers instead of locking the player out of a life. A
legal post-respawn attack must never be rejected for stale spawn or equip
state.

Join and session

network.client.hello.sent
network.client.join.request_sent: attempt, bytes, join token present.
network.server.join.received: source endpoint, bytes, transport.
network.server.join.validated: name, map, password, build identity.
network.server.join.accepted / network.server.join.rejected: player ID or reason code.
network.server.player.registered: player ID, slot, name, map, team.
network.client.join.accepted / network.client.join.rejected: assigned player ID, map, spawn generation, build.
Map and spawn

network.client.map.sync.start, .loaded, .failed: map id, revision, bytes, duration.
network.client.map.ready_sent; network.server.map.ready_received.
network.server.spawn.assigned; network.client.spawn.applied.
Authoritative snapshots

network.server.snapshot.build: server tick, players/NPCs/projectiles, entity bytes, chunks, build duration.
network.server.snapshot.send: tick, sequence, chunks, bytes, send failures, queue depth.
network.client.snapshot.received: tick, sequence, chunk index/count, bytes, arrival gap, duplicate/reorder flag.
network.client.snapshot.applied: tick, entity counts, interpolation delay, correction mode, apply duration.
network.client.snapshot.gap: expected range, actual range, missed tick count, age, likely cause.
network.metrics.window: once per second on both sides: packets in/out, bytes, RTT, loss, snapshot Hz, tick Hz, queue depth, event rate.
packet.route stays as one-shot route census; it must not be the only packet evidence.
Health

network.client.health.transition: from/to, trigger (snapshot_gap, hard_timeout, transport_closed, hot_swap, server_reject), all ages, thresholds, grace, attempt, false_positive_suspected.
network.server.peer.health: stale, lost, recovered; silence duration, grace deadline, player slot state.
network.client.health.waiting: snapshot starvation before the hard timeout, with last tick and age.
network.client.snapshot.recovery: first authoritative snapshot after a gap/swap, age, reconnect suppressed or not.
Reconnect

network.client.reconnect.scheduled: reason, attempt ID, next attempt time, interval, grace deadline.
network.client.reconnect.attempt: attempt number, send result, elapsed, interval, backoff, grace remaining, transport, remote endpoint.
network.client.reconnect.accepted: player ID, map, spawn, token rotated.
network.client.reconnect.rejected: server reason, token state, slot state, response endpoint.
network.client.reconnect.terminal: only when grace expires or an explicit terminal server rejection arrives; include elapsed_ms, grace_deadline_ms, attempts_sent, attempts_expected.
network.server.reconnect.received, .lookup, .accepted, .rejected, .expired: player slot, token fingerprint, previous-token match, silence, grace deadline, players map size.
Disconnect

network.client.disconnect.requested / .sent.
network.server.disconnect.received / network.server.player.removed.
network.server.timeout.stale, .lost, .expired.
network.client.transport.closed.
Hot swap

game.generation.swap_begin, game.generation.candidate_loaded, game.generation.old_shutdown, game.generation.new_init, game.generation.first_tick, game.generation.first_snapshot, game.generation.swap_end: swap ID, old/new generation, phase duration, connection count, snapshot age.
network.hotswap.suspend / resume: client/server, active connections, packets drained, reconnect suppressed.
network.hotswap.health_rebased: old ages, new ages, reason intentional_swap.
Rate and cardinality rules
All transitions, errors, accepts, rejects, terminal states, and hot-swap phases: always emit.
Per-packet events only for gaps, duplicates, reorders, rejects, send failures, and sampled packets.
Aggregates once per second: network.metrics.window, packet rates, queue depth, RTT, loss, snapshot Hz.
Config-driven limits under networkingconfig.json: heartbeat rate, snapshot sample rate, packet sample rate, max event rate, max bytes per event, token fingerprint length.
Never let network diagnostics become the bottleneck; the existing journal rotation stays, but network events must be bounded.
"

2026 11 07 1957 jorj

"Subtracting RTT from an arrival timestamp is not enough to establish when an event actually occurred. RTT includes both directions, which need not have equal delay. A stronger system uses bounded, validated event times, historical state and server-side authority." from https://chatgpt.com/share/6aefc908-0dd8-83ea-82ab-a3d9c69d0d17

2026 10 20 1932

countdown
need to be lik epeioritt
and reliabel
dont simualte the  other npcs  bc its making the countdown lag 

i want to over time  fix this
bc a lot of npcs simulating make sthe countdown go fomr like 3, 2,  3, ... 2.... 1... 2... 1... go!.... go!!!... then it works
like it should jsut b e 3 2 1 go no reversal like need tomake it relaible idk how

## Countdown reliability contract — 2026-10-20

Every new match or round displays one monotonic `3 → 2 → 1 → GO` countdown.
The configured countdown duration (three seconds for standard matches) uses a
monotonic wall-clock deadline, so a server simulation stall does not lengthen
it. The server changes to GO on its first
available simulation tick after the deadline; clients advance the displayed
countdown from the authoritative remaining duration and never move it backward
when a delayed state packet arrives.

Pause simulation for every NPC in the world during COUNTDOWN. By default, keep
NPCs paused through GO and resume them in ACTIVE. A gamemode may set
`features.freeze_during_go` to `false`; in that mode, release player input,
NPC simulation, and team AI as soon as GO is shown. Keep networking and phase
processing running throughout the countdown.

2026 10 20 1800
SERVE DISAGREEMENT ISSUES THE THING WHERE ITS LIKE IT CHDKCS IF THER IS SMTH BETERWEN UR CURRENT POS AND THE  NEW POS UR AT AND THEN IT DOESNT LET U 
ITS LIKE
OMG idk how to explain

but ther
i am in a totall valid spot
but it sas serve disagreement
isssue
not good
that is not good

it should be 
jsut snap b  me back
idk what is the issieu 

Journal  : C:\mimita-v9\logs\2026-10-20\20261020_215351\events.jsonl

if ur inside of geometry just  go to the last valid position
number one dont go into geormtr in the frist place do like  sweep colisions
ifur gonan go intoit then dont do it 
but
if u are inside ofit
also dont do substeps we should change to not be substeps
butttttttt
we should do it like just check no matter the length
did u cross into somethign or
idk 

like position correction
if i go into someihntg
1. dont even allow that 
even if im going super fast
but 2.
if i am
just  g
like
switch back 
be at the last valid posiiton just do that 

## Geometry collision and server correction contract — 2026-10-20

Ordinary movement remains immediate and client-predicted, with gameplay
collision resolved on the shared fixed 60 Hz tick. Sweep the complete movement
for that tick regardless of distance; do not subdivide it into extra movement
ticks based on speed. At a blocking surface, remove only the movement and
velocity components directed into the surface. Preserve tangential movement
and velocity so the actor slides along the surface during the same tick.

Keep the most recent root position that the world collision solver verified
clear. If bounded collision recovery still leaves more than 0.1 m of unresolved
penetration, restore that position. The 0.1 m value is a fallback threshold;
it is not permission to move through geometry or a cap on movement distance.

When server world validation detects that a reported path crossed blocking
geometry, restore the last server-accepted position and replicate that correction
to the owning client regardless of correction distance. This collision path is
separate from `local_player_reconciliation.hard_snap_distance`, which remains
the policy for ordinary prediction drift during fast but otherwise valid
movement. Preserve velocity along the surface and remove only velocity directed
into the blocking surface.

Emit one server-disagreement event for every actual server position correction.
The owning client applies the authoritative corrected position even when the
ordinary hard-snap threshold is configured high. Duplicate transport delivery
of the same correction must not create duplicate effects.

## Live authored-map authority — 2026-11-07

The host/local client owns authored map editing for the current session. Its
save writes `config/maps/<mapId>.json`; the authoritative server polls that
file, rebuilds its headless collision and NPC world at the next fixed-tick safe
boundary, and applies the same authored blocks, chunk parts, and GLB object
overrides. A successful rebuild increments the server geometry revision and
publishes a chunked map-config snapshot to every connected client except an
integrated listen-server host that already shares this process's registry. In
a dedicated-server process the first joiner carries host administration rights
but owns no local project, so it receives the snapshot like every other client.
Clients apply the snapshot independently at their next safe frame boundary; no
client waits for another client. A brief geometry-transition correction is allowed and must be
labeled with the applied geometry revision rather than treated as an ordinary
movement failure.

Destructible state is preserved only when a stable GLB object id and its
triangle range still match. If an active destructible node no longer matches,
the server keeps the old authoritative world and reports the rejected rebuild
rather than silently rebinding destruction state to different geometry.

Non-host map authoring is a future extension, not current behavior. A non-host
client must not treat a local map-file write as authoritative. When implemented,
it will submit an authorized edit request containing the map id, base config
revision, edit payload, and client identity; the server will validate
permissions/revisions, apply the edit, rebuild, and broadcast the resulting
snapshot. Stale base revisions and conflicts must be surfaced, never silently
overwritten.

2026 10 08 1311 jorj todo - like some kinda 
milestone tracker? idk how?
i have a goal of  being able to ahve 100,000+ human plauers in 1 single server
all can talk to each other, voice caht, etc
all at once
and the performance for every single person is like 4ms frames or lower
consistnetly
across all devices all power levels all regions etc
its fun 
that is a super cool  engineering challenge and idk how to do that but i want to do that, and i want to track other things like tht, other engineering challenges 
e.g. hot reloadable .cpp code, so u can edit code live while someone is playing with u 

9 8 2026 0944 jojr todo - explain little quality of life things and discoverability and scaling of mimita engine like, design it like plague inc, like mimita.exe should safely and healthily intrinsically motivate to spread it. not beacuse people feel forced, or if u share a code u get 50 bux off, it should be so good and so fun that people feel compelled and driven to share this with others, not  just to get a reward. need to design from fundamentals and emergence, because, money is emergent from value. happiness is emergent from fulfillment and feeling like u are doing it right or have a purpose or you matter or youre in pursuit of a goal, at least for me happiness comes from that. so it can take many forms, mimita can , but i watn to enseure we do not focucs on the leaves e.g. money, attention, fame, quick buy now, get this get that, taht is too fast . focus on the roots , roots > trunk > branches > leaves, ensure that the foundation is so ridiculously strong and powerful and fundamental that anything on top of it  just is a cherry on top of it all 

9 8 2026 1028 est jorj - todo explain all console commands either in here or a centralized document liek C:\mimita-priv-v8\docs\specs\terminal\terminal.md

explain console commmands that a host should have, and how the server should be able to host all gamemodes all things u wnat it to have it should handle i t,

and be updateable live, hot reloadable live , so all players connected will get the mode change from  tdm to ffa as soon as u write that command
and extend the game to handle many diffrent modes, with super generalized powerful functions that work for npcs and players and all gamemodes etc, no special  single use case funcitons 
todo define that  general thing smoewhere better , mroe central like some arthictecture doc 

MiMITA full client/server networking specification
Date: July 18, 2026
Status: Target architecture after full client/server conversion
________________


1. End goal
There is NO!!!!!!!!!! separate local-play gameplay architecture.
There is only client/server gameplay.
Also everyone in the entire earth can play with anyone else, at any time, because of how awesome our networking is. 
USA to korea to germany to brazil to canada to russia to japan to nigeria to istanbul to saudi arabia to laos to malaysia to USA again. All live play all the time real time nothing is missing nothing is dropped it all just works. 
Worded better:
* Players in any supported country should be able to discover,
* connect to, and play with one another without manual network setup.
* * The game must remain responsive under realistic geographic latency,
* jitter, packet loss, reordering, NAT restrictions, and temporary
* connection interruption.
* * Local input must feel immediate through prediction.
* * Remote movement must remain readable through interpolation.
* * Important gameplay events must be delivered, acknowledged,
* deduplicated, or reconstructed.
* * Replaceable state may be dropped when newer state supersedes it.
* * The system must select the best available direct route, relay,
* authority location, and replication rate for the lobby.
* * The game cannot remove the physical latency caused by distance,
* but it must minimize, conceal, and fairly resolve its effects.
Every game session contains:
one authoritative server
one or more clients
Even when one person plays alone:
mimita.exe --server
        +
mimita.exe client
The server may run:
* On the same computer as the player.
* On another player’s computer.
* On a dedicated server.
* Through a relay when direct networking fails.
The gameplay architecture remains the same in every case.
There MUST BE NO be separate implementations for:
local gameplay
online gameplay
host gameplay
remote-client gameplay
dedicated-server gameplay
There is one gameplay simulation. ONLY ONE
The difference is only where the authoritative server process runs.

### Hot networking ownership (2026-11-09)

Networking behavior is hot. The host owns the OS socket/ICE primitive adapter,
map/asset loading mechanism, timers, process lifetime, and the fixed-tick
scheduler. The game generation owns packet wire structs, encode/decode/framing
policy, map-sync, reconnect, session health, snapshot policy, spawn-authority
decisions, and combat-validation policy. It receives bounded connection/session
events and returns decisions or actions; the resident host applies them through
versioned capabilities.

Reconnect must restore the authoritative map id. If an older peer omits it, the
client preserves its previous required map instead of clearing map-sync state.
A reconnect re-arms the map-ready handshake even when the map did not change so
the server can re-arm the authoritative transform epoch.

Transport primitive and host ABI changes remain cold boundaries. Packet
schemas, handlers, and networking behavior are hot under the 2026-11-14
single-authority contract below; adding a new one-off host call site is a
`HOT_RELOAD_BOUNDARY_VIOLATION`.

### Remove offline/local gameplay paths

A solo session is still a client connected to a local authoritative server
process. Do not add or preserve a parallel offline/local gameplay
implementation with different rules. When touching a system that still has a
local/offline compatibility path, prefer deleting it once the client/server
owner can express the same behavior. Local presentation-only replay and editor
paths are allowed, but they must not simulate gameplay or become a second source
of truth. This rule exists because parallel local paths confuse contributors and
AI agents about which owner is authoritative.
________________


2. Fundamental rule
The networking pattern is always:
client captures intent (i wanna shoot)
        ↓
client predicts immediate feedback (muzle flash, sound)
        ↓
client sends request or input command (hey server i want to shoot at pos X dir Z at tick Y
        ↓
server validates it (ok cool)
        ↓
server performs authoritative simulation (itll do this bc im the server and im authoritive)
        ↓
server sends confirmed state and events (heres what game looks like rigt now)
        ↓
clients reconcile their predictions (ok i was just 0.01 off thats cool)
The client owns what the player attempted to do.
The server owns what became real.
________________


3. The host is still a client
Starting a server does not make the host player authoritative.
The host computer runs two logical processes:
authoritative server process
visible game client
The visible client sends the same requests as every other client.
For example:
host presses shoot
    ↓
host client predicts the shot
    ↓
host client sends AttackRequest
    ↓
local server validates it
    ↓
server confirms and replicates it
The host normally has extremely low latency because the server is on the same computer.
However, the host is not allowed to bypass:
* Ammo validation.
* Cooldown validation.
* Movement validation.
* Damage authority.
* Death authority.
* Match authority.
* Projectile authority.
This prevents the architecture from becoming:
host code path
remote-client code path
There MUST be one path. 
There can ONLY BE  1 PATH……………………. 
________________

### 3.1 Server-session admin-command authority

The server owns admin-command access for the current session. The first
accepted human session is the host and starts with access enabled. Every other
human starts disabled. The server exposes:

- `admincmds 1|0` to enable or disable the sender’s own access;
- `player_list` to list connected human players with the host first;
- `admincmds_grant N` for the host to grant a current list entry; and
- `admincmds_revoke N` for the host to revoke a current list entry.

List numbers are live references to that call’s connected-human list, not stable
player IDs. NPCs are never listed and cannot receive grants. A grant enables the
recipient immediately and lasts only while that session/player record exists.
Granted players may turn their own access off and back on while the grant
remains. Revoking or disabling access clears ongoing privileged modes such as
flight; completed actions such as teleport remain applied. State is not saved
across server restarts.

**`R-ADMIN-AUTH-01` — server-owned admin password authority** (server command
handler)
- The host always has session access. `adminadmin <password>` may also elevate a
  non-host sender when the receiving server enables password authority.
- Authority precedence: `MIMITA_ADMIN_PASSWORD` (launch/env override) over
  `config/network/admin.json` (`enabled: true`, `password`). Default is disabled
  and no secret is committed to the repository. The existing
  `config/dev-superadmin.local.json` loopback dev gate remains for local
  dev-loop servers.
- When enabled it works from any connection; attempts are rate-limited per
  player (bounded window), the password is never logged or echoed, and the grant
  is bound to the session player record. A correct grant emits
  `admin.access.granted`; a rejection emits `admin.access.rejected` with a
  reason (`wrong_password`, `rate_limited`, `disabled`, `no_identity`).
- Bad: a universal hardcoded password, a grant that survives the session, the
  password in a journal/log/chat result, or a test command reachable without
  host/admin access.
- Evidence: `issue-f671d8d149fd`, user context `ctx-e762f4bc77fc`.

Every server host command is authorized by this session access state, not by a
client claim or a display name. A direct command packet from a player without
access is rejected by the server. The host client uses the same packet path
while connected; only a headless/unconnected server console may apply a host
command directly.


4. Simulation tick rate
4.01. Interpolation 
This is bad
* No adaptive jitter buffer. High-latency connections get suboptimal feel.


We need to have adaptive everuthing, if high lag then high interp or somethign. Idk 
4.1 Fixed gameplay simulation
Both the server and every client target:
60 simulation ticks per second
Therefore:
constexpr uint32_t kSimulationHz = 60;
constexpr double kFixedDeltaTime = 1.0 / 60.0;
The server simulates authoritative reality at 60 Hz.
The client simulates:
* Local movement prediction.
* Remote interpolation.
* Predicted projectiles.
* Replicated projectiles.
* Loose-object physics.
* Animation state.
* Effects timing.
* Input processing.
At the same fixed 60 Hz gameplay step.
Todo 7 18 2026 i feel like computers are gonna get good enough to handle 120hz or 240hz+ tick rate, or even serverless where its just clients 1:1 agree with each other, so eventually i want to do that, move to variable tick/serverless architecture, but for now i just want this to freakin work lois
________________


4.2 Matching tick rate does not mean matching tick number
A client and server both simulate at 60 Hz, but they do not necessarily execute the exact same numbered tick at the same physical instant.
Example:
client currently predicts tick 10,006
server currently processes tick 10,001
The client may be several ticks ahead because:
* The client predicts immediately.
* Packets require time to reach the server.
* The server processes the request after arrival.
* Server responses require time to return.
Every packet that depends on simulation time must include a tick number.
For example:
uint64_t clientSimulationTick;
uint64_t serverSimulationTick;
The network system maintains an estimate of:
client tick
server tick
estimated tick offset
round-trip time
one-way client to server latency estimate
The client does not constantly force its local tick to equal the latest received server tick.
Instead, it estimates which server tick corresponds to its current local simulation time.
________________


4.3 Rendering is separate
Rendering is not locked to 60 FPS.
A client may render at:
30 FPS
60 FPS
144 FPS
240 FPS
500 FPS
The gameplay simulation remains 60 Hz.
DONT TIE ANTTHING IMPORTANT TO FRAME RATE BC if its higher frame rate then higher simulation and thtst not good
Rendering interpolates LINEARLY AND SMOOTHLY between the previous and current simulation states.
Conceptually:
while (accumulator >= fixedDeltaTime)
{
    simulateTick(fixedDeltaTime);
    accumulator -= fixedDeltaTime;
}


float renderAlpha = accumulator / fixedDeltaTime;
renderInterpolatedWorld(renderAlpha);
Therefore:
simulation rate ≠ rendering rate
A fast monitor produces smoother rendering without changing gameplay timing.
________________


5. Simulation rate versus sending rate
Simulation and network transmission are different systems.
An entity can simulate at 60 Hz while being transmitted at 10 Hz.
Example:
server tick 1:
simulate grenade


server tick 2:
simulate grenade


server tick 3:
simulate grenade
send projectile snapshot


server tick 4:
simulate grenade


server tick 5:
simulate grenade


server tick 6:
simulate grenade
send projectile snapshot 
todo 7 18 2026, this means sending it out to clients? or it gets sent to the server?
7 18 2026 1010 explained
* means server sends it to relevant clients. Client-to-server input transmission is a separate rate.
* Reliable does not mean instant. It means sent promptly, retransmitted until acknowledged, and deduplicated.
* The grenade simulated six times.
Only two snapshots were transmitted.
Clients continue simulating between received snapshots. Linear interpolation between them 
Snapshots correct the client’s simulation instead of directly driving every rendered frame.
________________


6. Default rate model
These values are starting targets, not permanent hardcoded rules.
Authoritative server simulation:     60 Hz
Client prediction simulation:        60 Hz
Loose-object simulation:             60 Hz
Projectile simulation:               60 Hz
Player input sampling:               60 Hz
Input command transmission:          up to 60 Hz, bundled
Player state snapshots:              1–60 Hz
if SUPER far = 1 hz, if super close = 60hz
Nearby important object snapshots:   15–60 Hz
Projectile correction snapshots:     10–60 Hz
Medium-distance NPC snapshots:       5–10 Hz
Far NPC snapshots:                   1–5 Hz
close npc snapshots: 30-60hz
Reliable gameplay events:            immediately
Coordinator heartbeat:               much slower, such as every few seconds, like 5, 10, 15 secs idk, heartbeat shows this server still alive keep reserving our spot for this server 
These rates must be configurable.
The simulation must not be rewritten when a transmission rate changes.
________________


7. Input commands
Clients do not continuously send trusted positions as commands. Oh how i wish they could. Eventually i wnat to do it like that, serverless/authorityless. But thats later. Justmake ti work client/server way first.
Clients send player intent.
THIS IS PSUEDOCODE NOT EXACT 7 18 2026 PROB MAKE IT EXACT TODO
Also todo make the stuff clients send as small as possible, smallest bytes possible
This generic input command may contain:
struct InputCommand
{
    uint32_t commandSequence;
    uint64_t clientSimulationTick;


    float moveX;
    float moveY;


    float lookYaw;
    float lookPitch;


    bool jumpPressed;
    bool dashPressed;
    bool downDashPressed;
    bool freezePressed;


    bool attackPressed;
    bool attackHeld;
    bool reloadPressed;


    uint8_t requestedWeaponSlot;
};
The command says:
At client tick 10,000,
I was attempting to move in this direction,
look in this direction,
and perform these actions.
It does not say:
My final position is definitely here.
My dash definitely succeeded.
I definitely hit another player.

________________
8. Input sequence numbers
Every input command has an increasing sequence number.
Example:
command 5001
command 5002
command 5003
command 5004
Sequence numbers let the server determine:
* Whether a command is new.
* Whether it is duplicated.
* Whether commands were lost.
* Which commands have already been processed.
* Which prediction state the client may discard.
The server includes the last processed input sequence in player snapshots.
uint32_t lastProcessedInputSequence;
When the local client receives this value, it knows:
The server has processed everything through command 5004.
The client may remove commands 5004 and earlier from its prediction history.
________________


9. Input packet bundling
Inputs are generated at 60 Hz.
They may be transmitted in packets containing multiple recent commands.
Example packet:
struct InputCommandPacket
{
    uint32_t packetSequence;


    InputCommand commands[3];
    uint8_t commandCount;
};
A packet may resend a small number of recent input commands.
Example:
packet A:
commands 5001, 5002, 5003


packet B:
commands 5002, 5003, 5004


packet C:
commands 5003, 5004, 5005
This provides lightweight redundancy.
If packet A is lost, commands 5002 and 5003 may still arrive in packet B.
The server ignores duplicate command sequences.
This is useful for time-sensitive movement commands that should not wait for reliable retransmission.
________________


10. Network channel types
Not every message should use the same delivery semantics.
The transport exposes logical channels.


7 20 2026 heres this
* P0 — Build real transport channels
* * IGameTransport currently only exposes:
* * send()
* poll()
* connected()
* close()
* * That is a good start, but it does not yet express the full protocol requirements.
* * Add logical channels:
* * Channel        Used for
* Unreliable sequenced        Movement and projectile snapshots
* Reliable ordered        Join, map change, spawn, death, inventory
* Reliable event-deduplicated        Damage, explosions, effects, projectile destruction
* Control        Ping, ACKs, connection migration, disconnect
* * Also add:
* * Packet sequence
* Latest received sequence
* 32- or 64-bit ACK bitfield
* Loss measurement
* Reliable retransmission queues
* Queue limits
* Priority
* Congestion response
* Fragmentation/reassembly only where unavoidable
* Per-channel bandwidth metrics
* * You already have reliable event acknowledgements, but that mechanism needs to become a complete reusable transport facility rather than being added event by event.
10.1 Unreliable sequenced
Use for rapidly replaced state:
* Player snapshots.
* Projectile correction snapshots.
* Look direction.
* Velocity updates.
* NPC transforms.
* Ping measurements.
Properties:
A newer packet replaces an older packet.
Late packets may be discarded.
Occasional loss is acceptable.

________________
10.2 Reliable ordered
Use for state transitions that         MUST ABSOLUTELY arrive in order:
* Join acceptance.
* Spawn.
* Death.
* Respawn.
   * TODO THIS ISNT INSTANT RESPAWN WE NEED TO 1000% MAKE THIS ISNTANT RESPAWN ON CLIENT/SERVER ARCHITECTURE IT DOES A FAKE RESPAWN RIGHT NOW 7 18 2026  1001
* Inventory changes.
* Weapon equip confirmation.
* Map changes.
* Match-state transitions.
* Chat.
* Server settings changes.
Properties:
Must arrive.
Must remain ordered.

________________
10.3 Reliable unordered or event-deduplicated
Use for events that must arrive but do not necessarily need global ordering:
* Confirmed explosion.
* Confirmed damage result.
* Projectile destruction.
* Effect spawn with a unique ID.
* Administrative notification.
Every event has a unique ID so duplicates can be ignored.
________________


10.4 Deaths and respawns
Ok so 7 18 2026 im noticing a issue that has to do with death and respawns. Go hard on this and make sure that it just loads teh same stuff everu single time when u die/respawn.


Grenade works on first life, breaks secondlife. Something works first time u join, breaks next time. Acnt have that.

#### Per-life equipped weapon agreement

After each respawn, the server must preserve and reapply the previously
equipped item when it remains owned and allowed by the new life/loadout. If it
is no longer valid, the server selects the documented valid default and
replicates that selection so the HUD and input mapping agree. The player must
not need to re-equip a still-valid weapon manually. Client and server must
agree on equipped item identity before an attack can be accepted; stale local
selection from an earlier actor generation is discarded. A legal post-respawn
attack must not be rejected because native slot state was lost. Validate
repeated deaths and respawns without manual re-equip and record actor
generation, resolved loadout, selected item ID, hotbar mapping, equip
acknowledgement, and attack result.

Journal evidence from `logs/2026-10-16/20261016_134002/events.jsonl`: the
server emitted 26 `weapon.attack.weapon_not_equipped` rejections (21 for
`force_punch`, 5 for `rocket_launcher`). The rocket-launcher rejects report
`actor_weapon_set=1`, `client_slot_ignored=3`, server equipped native slot 0,
and requested native slot 7. Rejections occur shortly after logged death
events, followed by an accepted equip for logical slot 3/native slot 7. This
matches the user's post-respawn report, but the rejection records do not
include actor generation, so causation is not yet proven.

#### Equip and attack identity contract

This contract clarifies the generic `AttackRequest` and supersedes examples
that treat a slot number as weapon identity. The server validates the stable
weapon definition ID and, if inventory can contain duplicates, the owned item
instance ID. It compares the requested item with authoritative equipped-item
history at the validated attack tick and spawn generation. A hotbar index is
only a client-facing selection position; it may map to different items in
different weapon sets and must not decide attack authorization.

An equip request identifies the owned item/instance. The server returns or
replicates the accepted equipped identity and a monotonic equip revision tied
to the actor's current spawn generation. The client may predict the visual
switch, then reconciles to the accepted identity. On respawn, inventory and
equipped identity are initialized by the authoritative loadout policy and
published before attacks from that life are eligible. Delayed input or attack
requests from an earlier spawn generation cannot equip or fire an item in the
new life.

Equip and attack diagnostics must connect player and actor generation,
request ID, client and validated server tick, requested definition/instance
ID, optional hotbar index, authoritative equipped definition/instance ID and
equip revision, weapon-set/mode allowlist, and stable rejection reason.
Accepted events carry the identity needed to join the sequence. Log state
transitions and bounded summaries, not every input tick.

Migration acceptance is in
[`../weapons/weapons.md`](../weapons/weapons.md) under “Authoritative
direction: data-defined items, components, and identity.” Wire-format changes
must follow the router's multiplayer/networking route and
[`../../workflows/runtime-scenario-validation.md`](../../workflows/runtime-scenario-validation.md),
and preserve one deliberate compatibility boundary. Do not address
disagreement by copying another magic slot number into more files.

#### Reproducible scenario: equip, fire, die, respawn, fire again

This is the canonical regression scenario for the reported weapon-slot and
per-life equip failure. It exercises normal player input, weapon-set and
inventory owners, authoritative server validation, death/respawn, replication,
and the real dev-loop journal. It is a scenario specification, not a claim
that the current runner evaluates its assertions.

**Setup and preconditions**

- Start one identified dev-loop run and dedicated server through the selected
  launch mode/preset. Wait for server logger readiness, room registration,
  client connection, matching map identity, and map/spawn readiness.
- Use a test weapon set where the Rocket Launcher's hotbar position differs
  from its definition's legacy native slot. Record the set ID and both
  positions; do not edit slot numbers to make them match.
- Spawn one deterministic NPC through the normal server-authoritative command
  and profile path. The test profile declares its loadout, aim behavior, and
  enough damage to kill the player through normal attacks.
- Capture executable/build, run ID, client/server PIDs, session/map identity,
  weapon-set ID/revision, and `EVENTS_JSONL_PATH`.

**Steps**

1. Snapshot actor generation, health, owned item IDs, equipped definition and
   instance IDs, equip revision, and hotbar mapping.
2. Equip Rocket Launcher using its hotbar position. Wait for server acceptance
   and snapshot client prediction plus authoritative state.
3. Aim at the test NPC and fire through `agent.shoot`. Wait for server
   attack/projectile/damage result; muzzle flash, local ammo display, and
   command return do not prove the shot was accepted.
4. Let the NPC kill the player through its normal attack path. Wait for
   authoritative death and the next spawn generation. Issue no equip command
   during death or respawn.
5. Before any manual input that could select a weapon, snapshot the new life's
   inventory and equipped identity on both client and server.
6. Aim and fire again with the retained/reapplied Rocket Launcher selection.
   Wait for authoritative attack result and NPC health/result state.
7. Repeat death/respawn/fire for at least three lives. Repeat with a second
   set that places the same definition at a different hotbar position. Finally
   submit one invalid/unowned identity and confirm a reasoned rejection.

**Required event chain and assertions**

Correlate scenario/request ID, client/server PID, actor ID and spawn
generation, command receipt/resolution/completion, equip request and
acknowledgement, equipped definition/instance IDs, equip revision, weapon-set
ID/revision, hotbar position, attack request ID, validated attack tick, server
result/rejection reason, authoritative ammo/cooldown, and result replication.
A legal post-respawn shot must be accepted without manual re-equip. A
stale-generation or unowned item must reject without mutating the new life.
Every request must end in success, rejection, timeout, or cancellation; missing
evidence fails the scenario. Log equip transitions, attack attempts/results,
spawn-generation changes, and bounded state snapshots, not every tick.

**Runner status (2026-10-17):** `devscripts/dev-loop.py --scenario-file` now
ensures a live run (reusing a matching run or launching with an optional
per-scenario map), queues command steps through the daemon, waits for the game's
execution-complete record, evaluates assertions from the live journal, appends
`scenario.started`/`scenario.step`/`scenario.assert`/`scenario.finished`, and
returns nonzero unless passed. See section 17 of
`docs/specs/dev-loop/dev-loop.md`. Earlier "queues only" language is superseded.

**2026-10-17 result:** with `equippedWeaponId` preserved across respawn and the
attack validator authorizing on that stable id, the lifecycle passes with real
runtime evidence:

- reduced scenario `devscripts/scenarios/priority2_equip_respawn_v1.json`
  (run `20261017_002823`): Rocket Launcher attacks accepted before/after
  `respawn_all`, no manual re-equip.
- full multi-life **NPC-kill** scenario on a known-good map
  (`devscripts/scenarios/priority2_multilife_npc_kill_v1.json`, weapon set 5,
  hotbar slot 3; run `logs/2026-10-17/20261017_010820/events.jsonl`):
  27 NPC-caused deaths (`server.death.transition`, hitscan), 27
  `weapon.spawn.equipped_applied` re-applies of `rocket_launcher`, 5/5 attacks
  accepted (`accepted=true`, `weapon_def_network_id=8`, `client_slot=3`) without
  any manual re-equip, `weapon.attack.weapon_not_equipped` = 0.
- second weapon set (`devscripts/scenarios/priority2_multilife_npc_kill_set3_v1.json`,
  set 3, hotbar slot 1; run `20261017_010704`): 25 NPC deaths, 6/6 attacks
  accepted at `client_slot=1`, `weapon.attack.weapon_not_equipped` = 0.
- each run ends with an invalid identity (`equipweapon not_a_real_weapon`) that
  is rejected (`weapon.equip.command_rejected`).

The player was made one-hit lethal with the self-only `healthme 1` command so the
NPC's normal attack path produces the deaths. `npc_spawn` seeds hostile NPCs.
Fast-death races can reject an individual shot as not-alive; the scenarios wait
for a fresh respawn before each shot and require a majority of accepted shots.

### Reusable networking scenario catalog

Keep scenarios as versioned, repeatable entries linked from the owning
networking specification. At minimum, the catalog should cover: (1) start,
leave once, and rejoin the same registered server; (2) equip/fire across
repeated death and respawn; (3) client/server map and spawn agreement; and
(4) prediction/reconciliation under controlled latency, loss, and low render
rate. Each scenario records its launch preset, seed, roles, map and config
revisions, exact inputs, waits/assertions, expected event chain, timeout and
failure interpretation. Share setup and event assertions where possible so
each scenario exercises ordinary owners rather than a test-only gameplay
path. A scenario command returning `queued` is not a pass; only the matching
scenario verdict in the fresh journal is.


________________


11. Generic request architecture
Gameplay systems send generic requests.
They do not create unique networking paths for every individual weapon or ability. THERE IS JUST 1. IDEALLY 1 REQUEST FOR EACH FUNCTION. AND MORE IDEALLY 1 REQUEST HANDLES EVERYTHING but idk how to do that 7 18 2026
Examples:
InputCommand
AttackRequest
ReloadRequest
EquipRequest
RespawnRequest
InteractRequest
ServerCommandRequest
There should not ever ever ever be:
GrenadeLauncherPacket
RocketLauncherPacket
ShotgunPacket
RevolverPacket
RevolverAimPacket
RevolverReloadPacket
NPCReloadPacket
All weapons use AttackRequest.
All (insert function) use (function)Request.
The server reads the weapon definition and executes the correct reusable systems.
The serevr DOES NOT have different logic, neither does client. Client and server both use the same exact functions for logic and physics. The logic supersedes both client and server. The both just call the functions. 
________________


12. AttackRequest
THIS IS THE 1 DEFINITION OF AttackRequest 7 18 2026


Also todo do we need pendingattackrequests? In the code it sas taht, also “mpSendAttackRequest” it says that but i thought it was just 1:1 with spec? Idk whatever 
As long as we have it somewhere 


struct AttackRequest
{
    uint32_t requestId;


    EntityId claimedPlayerId;
    WeaponId weaponId;


    uint64_t clientSimulationTick;
    uint32_t inputCommandSequence;


    glm::vec3 aimOrigin;
    glm::vec3 aimDirection;
    glm::vec3 predictedMuzzlePosition;


    uint32_t deterministicSeed;
};
The client sends:
I attempted to use this weapon
at this tick
from this approximate origin
in this direction.
The client immediately predicts its local attack and may attach bounded
candidate claims for target/contact, predicted damage, projectile contact, or
explosion results, as defined by
[`contact-authority.md`](contact-authority.md). A claim describes what the
client observed; it is not trusted merely because the client sent it. The
server validates it against mapped historical state and adopts plausible
results as canonical so small client/server simulation differences do not
turn visible hits into misses.

The client never has authority to declare a target dead, award score, mutate
shared health, or set authoritative ammo/projectile state. The server applies
the accepted result through the shared owner and publishes the same outcome to
all clients. Final projectile/explosion state remains server-owned while its
presentation and contact are predicted immediately on the client.


7 20 2026 update
* The target should become:
* * InputCommand
* AttackRequest
* ReloadRequest
* EquipRequest
* RespawnRequest
* InteractRequest
* * For weapons:
* * AttackRequest
*     ↓
* server finds WeaponDefinition
*     ↓
* Hitscan | Projectile | Melee
*     ↓
* Damage + Knockback + Explosion
*     ↓
* generic confirmed events
* * Delete the old packet handlers only after every weapon passes the generic path.
* * This must work for:
* * Revolver
* Shotgun and AA12
* Rocket launcher
* Grenade launcher
* Swordsword
* Godball
* NPC attacks
* Every life after respawning, not only the first life
* * Your weapon spec explicitly requires one generic request and shared reusable systems rather than weapon-specific networking.
________________


13. Client prediction
The client predicts actions that need immediate feedback.
Examples:
* Movement.
   * I move instantly on my screen, replicate to others after validated 
   * Also do that for other plaurs, because we use same functions everywhere, client and server use smae functions, it should be fine, minimal corrections needed 
* Jump.
* Dash.
* Down dash.
* Freeze.
* Weapon recoil.
* Muzzle flash.
* Fire sound.
* Predicted ammo display.
* Predicted weapon cooldown.
* Projectile spawn.
* Projectile movement.
* Explosion visual.
* Local rocket-jump impulse.
* Local hitmarker.
* Local collision response.
Prediction exists to make the game feel immediate.
Prediction does not make the client authoritative.
Every predicted object or action stores:
request ID
client tick
prediction status
associated server entity ID, once confirmed
Prediction states:
enum class PredictionStatus
{
    Pending,
    Confirmed,
    Rejected
};

________________
14. Server validation
The server validates requests against authoritative state.
For an attack, the server checks:
* Does the player exist?
* Is this connection authenticated as that player?
* Was the player alive at the relevant tick?
* Was the weapon equipped at the relevant tick?
* Was sufficient ammo available?
* Was the cooldown complete?
* Was the player reloading?
* Is this request ID new?
* Is the requested tick plausible?
* Is the direction finite and valid?
* Is the muzzle position plausible?
* Is the requested action physically possible?
* Is the packet too old to evaluate safely?
The server should not reject reasonable actions because of tiny harmless differences.
The server should reject:
* Impossible firing speed.
* Impossible velocity.
* Impossible range.
* Thick-wall shots unsupported by rewind state.
* Duplicate requests.
* Extremely stale requests.
* Invalid numbers such as NaN or infinity.
* Requests from dead or disconnected players.
* Requests for unavailable weapons.
________________


15. Historical state and tick-specific validation
The server must not validate every delayed request only against the server’s current state.
Example:
client tick 481:
grenade launcher equipped
client fires


client tick 490:
client switches to shotgun


server receives AttackRequest for tick 481
while the current weapon is now shotgun
The server should determine which weapon was equipped at tick 481.
It should not reject the attack merely because the player switched weapons afterward.
The server maintains a short history buffer for relevant authoritative state:
struct PlayerHistoryFrame
{
    uint64_t serverTick;


    glm::vec3 position;
    glm::vec3 velocity;


    float lookYaw;
    float lookPitch;


    WeaponId equippedWeapon;


    bool alive;
    bool dashing;
    bool frozen;


    CollisionPose collisionPose;
};
The history window only needs to cover a limited recent period.
For example:
250–500 milliseconds
The exact value remains configurable. Also prob should work based on ticks
________________


16. Server-side rewind for hits
For hitscan and melee validation, the server may reconstruct where players were when the attacker fired.
Flow:
1. Client sends attack tick.
2. Server maps client tick to estimated server tick.
3. Server loads historical target transforms for that tick.
4. Server performs authoritative hit test.
5. Server restores current simulation state.
6. Server applies confirmed damage.
This means the shooter is evaluated against what was reasonably visible when they fired, rather than only where the target is when the packet arrives.
The server should bias toward accepting plausible hits when:
* The target was visibly hittable on the shooter’s predicted screen.
* The request arrived within the allowed rewind window.
* The shot does not pass through blocking world geometry.
* The weapon timing and range are valid.
________________


17. Server simulation order
Every authoritative server tick uses a defined order.
Example:
1. Receive and decode incoming packets.
2. Authenticate packet ownership.
3. Add input commands and requests to queues.
4. Process connection and join state.
5. Process player input commands.
6. Validate requested gameplay actions.
7. Simulate player movement.
8. Simulate loose objects and projectiles.
9. Generate collision and impact events.
10. Resolve explosions.
11. Resolve damage and knockback.
12. Resolve health, death, and respawn.
13. Update gamemode and score.
14. Build snapshots and reliable events.
15. Send outgoing network data.
16. Record history required for rewind and debugging.
Every system should know which phase it belongs to.
This prevents results from depending on accidental function-call order.
________________


18. Client simulation order
Every client simulation tick uses a matching predictable order.
Example:
1. Poll input.
2. Create InputCommand.
3. Create gameplay requests from edge-triggered input.
4. Apply local movement prediction.
5. Apply local weapon prediction.
6. Simulate predicted and replicated loose objects.
7. Consume incoming server events.
8. Reconcile local predicted player state.
9. Reconcile predicted projectiles.
10. Update remote interpolation targets.
11. Update gameplay animation state.
12. Record prediction history.
13. Queue outgoing input and requests.
Rendering happens separately after simulation.
________________


19. Shared gameplay code
Client and server call the same reusable simulation functions EVERY SINGLE TIME WITHOUT FAIL NO EXCEPTIONS THERE ARE NO DEUPLICATES THERE ARE NO  DOUBLE WRITE THERE IS NO RE DEFINING FUNCTIONS THAT ALREADT EXIST
Examples:
simulateCharacterMovement(...)
simulateLooseObject(...)
generateSpreadDirections(...)
calculateExplosionFalloff(...)
calculateKnockbackImpulse(...)
performHitscanTrace(...)
performMeleeQuery(...)
These functions receive explicit state and configuration.
They do not know whether they are running on:
* Client.
* Listen host.
* Dedicated server.
* Replay.
* Testing environment.
For example:
LooseObjectStepResult simulateLooseObject(
    LooseObjectState& state,
    const LooseObjectConfig& config,
    const PhysicsWorld& world,
    float fixedDeltaTime);
This function does not:
* Send packets.
* Deduct ammo.
* Apply final damage.
* Spawn graphical effects.
* Decide authority.
* Contain grenade-launcher-specific logic.
Authority is handled by the caller.
________________


20. Player movement prediction
When the local player presses movement input:
client captures input
client immediately simulates movement
client stores command in prediction history
client sends command to server
server simulates same command
server sends authoritative player snapshot
client reconciles
The local player should not wait for a server round trip before moving.
Also dont make client  wait for server to confirm that other plaures were hit by a rocket. Just instant predict it and correct quietly after, like the server tick after 
Also hi 7 20 2026 heres this 
* P0 — Complete movement prediction and reconciliation
* * The final movement path must be:
* * client sends input sequence
* client predicts movement
* server runs same movement function
* server acknowledges last processed sequence
* client rewinds to server state
* client replays unacknowledged inputs
* visual model smooths correction
* * The current packet still carries client position and velocity values. That can be used as diagnostic/prediction information, but authoritative movement must eventually be derived from input commands, not accepted transforms.
* * Required additions:
* * Increasing input-command sequence
* Bundles containing recent redundant inputs
* lastProcessedInputSequence in snapshots
* Prediction-state history
* Replay of unacknowledged commands
* RTT-aware validation windows
* Proper dash, freeze, down-dash and knockback replay
* Packet loss and reordering handling
* * Until this works, international latency will create more movement disagreements than necessary.
________________


21. PlayerSnapshot


This is psuedocode not final todo 7 18 2026 
struct PlayerSnapshot
{
    EntityId playerId;


    uint64_t serverTick;
    uint32_t lastProcessedInputSequence;


    glm::vec3 position;
    glm::vec3 velocity;


    float lookYaw;
    float lookPitch;


    PlayerMovementState movementState;


    float health;
    bool alive;


    WeaponId equippedWeapon;
};
The local player uses this for reconciliation.
Remote players use it as an interpolation target.
________________


22. Local-player reconciliation
The local client keeps a history of:
input command
predicted state before command
predicted state after command
When an authoritative snapshot arrives:
1. Find the state associated with lastProcessedInputSequence.
2. Compare predicted state with server state.
3. Replace historical base state with authoritative state.
4. Replay all unacknowledged inputs after that sequence.
5. Produce corrected current predicted state.
6. Smooth the visible transform when appropriate.
Conceptually:
state = authoritativeSnapshot.state;


for (const InputCommand& command : unacknowledgedCommands)
{
    simulateCharacterMovement(state, command, fixedDeltaTime);
}
This allows the local player to remain responsive while respecting the server.
________________


23. Movement correction levels
Corrections use error thresholds.
Small error
Example:
predicted position differs by 1 meter
Action:
smoothly blend the visible model toward corrected state
Do not visibly snap.
This is for ordinary prediction drift only. If the server actually corrects a
movement report, apply that correction immediately at any distance and show
the server-disagreement effect for that correction.
________________


Medium error
Example:
predicted position differs by 30 meters
Action:
perform a faster correction
replay remaining input
show optional disagreement diagnostics

Maybe show server disagree effect idk  7 18 2026 
A bigger one?


________________


Major error
Example:
client predicts being on the opposite side of a wall
client predicts impossible velocity
client fell far outside the valid map
Action:
replace state with authoritative state
clear invalid prediction
snap or very rapidly correct
The gameplay collision state must be corrected immediately even when the visible model is smoothed.
Show the server-disagreement effect for every actual server correction, even
when the corrected distance is small. The effect size and sound may scale with
the correction amount.
This is for like, deaths taht didnt happen
Shots taht didnt actuallt damage u, 
Positions that are greater than liek 100m in correction required 
With big sound
Bigger correction needed = bigger effect + sound 
________________


24. Remote-player interpolation
Remote players are not normally predicted from their private input.
Their snapshots arrive periodically.
The client keeps a short interpolation buffer.
Example:
snapshot server tick 100
snapshot server tick 102
snapshot server tick 104
The renderer displays a slightly delayed point between known snapshots.
render time = estimated server time - interpolation delay
This produces smooth movement despite packet spacing and jitter.
Use linear interpolation as the initial standard:
renderPosition = lerp(
    olderSnapshot.position,
    newerSnapshot.position,
    interpolationAlpha);
Rotation should use appropriate angular interpolation.
________________


25. Remote extrapolation
If a new snapshot is slightly late, the client may extrapolate briefly using known velocity.
Extrapolation must be limited.
Example:
maximum extrapolation: 100 milliseconds
After the limit:
* Stop extending the motion.
* Hold or gradually slow.
* Wait for authoritative state.
* Do not let the player travel indefinitely based on old information.
An optional uncertainty sphere around an extrapolated remote position may show
where the client does not know the actor's exact current location. Keep this
uncertainty display distinct from the server-disagreement correction effect in
section 74: uncertainty means a fresh authoritative position has not arrived;
disagreement means the server has corrected or rejected a prediction.
________________


26. Projectile replication
Authoritative projectiles are simulated by the server at 60 Hz.
ENSURE ITS 60HZ 
DEBUG LOG SPEC TODO NEED TO MAKE BETTER 7 18 2026 BUT NEED TO LOG EXACT WHY ITS NOT AT 60HZ RIGHT NOW AND THEN FIX 
Clients also simulate them at 60 Hz using the same projectile and loose-object physics.
The server sends:
* Projectile spawn event.
* Periodic projectile correction snapshots.
* Projectile impact event.
* Projectile explosion event.
* Projectile destruction event.
It does not need to send the complete projectile transform every server tick.
________________


27. ProjectileSpawned
Todo maybe move to looseobject? Because a projectile is just looseobject with like different values, like can explode, do damage, do knockback, has velocity has angular rotation etc
struct ProjectileSpawned
{
    EntityId projectileId;


    EntityId ownerPlayerId;
    WeaponId sourceWeaponId;


    uint32_t sourceAttackRequestId;


    uint64_t serverSpawnTick;


    glm::vec3 position;
    glm::vec3 velocity;
    glm::vec3 angularVelocity;


    ProjectileConfigId configId;
    uint32_t deterministicSeed;
};
The firing client matches sourceAttackRequestId to its predicted projectile.
Other clients create a new replicated projectile.
________________


28. Projectile correction snapshots
struct ProjectileSnapshot
{
    EntityId projectileId;
    uint64_t serverTick;


    glm::vec3 position;
    glm::vec3 velocity;
    glm::vec3 angularVelocity;


    bool sleeping;
};
The network snapshot is a correction target.
It is not directly assigned to the visual object every render frame.
Wrong approach:
projectile.position = newestNetworkPosition;
This causes visible jumping every time a packet arrives.
Correct approach:
simulate projectile locally every tick
compare with authoritative snapshot
correct error smoothly linearly when small
snap only when severely wrong

________________
29. Projectile reconciliation
Small error
Client grenade is slightly lower than server grenade.
Action:
Add a small correction velocity or position offset over several ticks.

________________
Medium error
Client grenade bounced differently and is one meter away.
Action:
Correct more strongly over a short interval.
Update velocity toward the authoritative velocity.

________________
Major error
Client grenade is across the map.
Server grenade is still near the shooter.
Action:
Replace simulation state with server state.
Clear invalid contact history.
Resume simulation from the authoritative state.
Correction should be linear and predictable before adding more complex smoothing.
________________


30. Deterministic inputs
EVERY SINGLE TIME the server and client should use the same:
* Weapon definition.
* Projectile definition.
* Collision shape.
* Gravity value.
* Friction.
* Restitution.
* Fuse duration.
* Spread seed.
* Fixed delta time.
* Collision rules.
THERE IS 0 EXCEPTIONS 
CLIENT = SERVER = CLIENT = SERVER = CLIENT = SERVER
No different functions
No different definitions no diffrent hardcoded values its just the config values thats it thats the 1 thign 
Random behavior must use explicit seeds.
The client must not generate an unrelated random spread pattern from the server.
Example:
uint32_t deterministicSeed;
The seed produces the same shotgun pattern or projectile spin on both sides.
Perfect bit-for-bit physics determinism is not required initially.
Periodic authoritative correction remains necessary.
________________


31. Collision authority
Clients may predict collisions for immediate feedback.
The server confirms final collision results.
Smooth linear  corrections if needed at all. 
For a projectile:
client predicts:
grenade touched wall and bounced


server determines:
authoritative contact point
authoritative bounce velocity
authoritative explosion or continuation
For local player movement:
client predicts:
weapon or body contacted wall
movement was blocked


server determines:
final legal transform
final velocity
Clients must not send:
I collided, therefore this result is final.
They send intent and simulate prediction.
________________


32. Damage authority
Only the server changes authoritative health. ONLY the seerver.
* 7 20 2026 i doooo want to, in the future, have a more client trusted architecture
* But for now , just do it in a way that works
* Make ti work first THEN break it
The client may predict:
* Hitmarker.
* Damage number presentation.
* Screen effect.
* Temporary reaction.
* Predicted death presentation, when desired.
But the server owns:
* Final damage amount.
* Final target.
* Health.
* Death.
* Kill credit.
* Score.
* Respawn eligibility.
If client and server disagree, use effectpart function to do a server disagreement effect, bigger effect for bigger disagreement 
A client never sends:
DamagePlayer(target, 500)
Instead, the server derives damage from:
validated attack
validated collision or hit
weapon definition
target body part
distance/falloff
authoritative game rules

________________
33. Knockback authority
Local knockback  MUST be predicted immediately.
Recorrect it later  IF NEEDED, BUT DO IT IMMEDIATELY
Ideally no recorrection is neede because AGAIN BOTH  CLIENT = SERVER = CLIENT = SERVE
Both use the same functions
Both dont even have functions 
Both literally just read the same functions from the same files
The functions for knockback, damage, movement, etc, tehse supersede client and server
Client and server are dumb in this way, in the way that the both just ask those files for thier functions and run them, and dont do anything else.
Examples:
* Rocket jumping.
* Grenade jumping.
* Recoil impulse.
* Being hit by a nearby explosion.
The client predicts the impulse so movement feels immediate.
The server calculates and applies the authoritative impulse.
When server state arrives:
small difference:
blend and continue


large difference:
replay movement from authoritative impulse


invalid prediction:
correct to server state
Remote-player knockback is PREDICTED, AND TREATED THE SAME, displayed from authoritative replicated state.
So small correction = small change
Medium = medium
Big = big
But still, its INSTANT 
________________


34. Health and death flow
Example:
1. Server confirms explosion.
2. Server calculates 80 damage to Player 2.
3. Server changes health from 100 to 20.
4. Server emits DamageConfirmed.
5. all other Clients update Player 2’s health presentation.
If health reaches zero:
0. predict death happens before sevrer confirms it. rollback if it doenst, WITH A HUGE SERVEDISAGREEMENT effect. becuase that should be part of the game its super cool and intersting 7 18 2026. 
1. Server marks player dead.
2. Server assigns kill credit to killer/aggressor/attacker
3. Server updates score/kills/deaths for plauers involved.
4. Server emits PlayerDied.
5. Clients play death effects.
6. Server determines respawn eligibility.
Clients do not independently finalize death.
________________


35. RespawnRequest
struct RespawnRequest
{
    uint32_t requestId;
    uint64_t clientSimulationTick;
};
Pressing Space may send a respawn request. 
PREDICT THAT THEYRE ABLE TO RESPAWN IMMEDIATELY, MAKE THIS SUPER CLIENT AUTHROITIVE
IF UR ALREADY DEAD, ITS CONFIMRED U DIED, WHY WAIT.
Its veru frustrating for me when i  press space to respawn instantlt but i cant instant respawn, i want instant respawn, no waiting, just trust client unless obviously wrong
The server validates:
* Player is dead.
* Respawn is permitted by the gamemode.
* Respawn delay is complete, when applicable.
   * There is 0 delay by default
   * I mean
   * 3 sec automatic respawn
   * But press space = instant respawn 
* Spawn location is valid.
   * Its just “spawnlocation” in the map
   * Pick one of them
The server sends:
struct PlayerRespawned
{
    EntityId playerId;
    uint64_t serverTick;


    glm::vec3 spawnPosition;
    glm::vec3 spawnVelocity;


    float health;


    InventorySnapshot inventory;
};
The respawn event resets authoritative and predicted transient state:
* Death state.
* Movement state.
* Animation state.
* Weapon pose state.
* Cooldown state when required.
* Effects attached to the old body.
* Prediction history associated with the old life.


This raw link is the link to the death/respawn spec, i think we might not need it? Just need to continue working on making this verison in this networking doc how it should be, 
It should be instant press space = i am spawneed, like as close to 0ms in real life as possible
This
* https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.luksvv2s1r88 
________________


36. Snapshot model
A snapshot represents an authoritative state at a specific server tick.
A world snapshot may contain:
struct WorldSnapshot
{
    uint32_t snapshotSequence;
    uint64_t serverTick;


    uint32_t acknowledgedClientPacketSequence;


    std::vector<PlayerSnapshot> players;
    std::vector<ProjectileSnapshot> projectiles;
    std::vector<LooseObjectSnapshot> looseObjects;
    std::vector<NpcSnapshot> npcs;
};
Large snapshots may later use:
* Delta compression.
* Entity interest management.
* Quantized coordinates.
* Snapshot baselines.
* Separate frequency groups.
Correctness comes before compression. Correct and working but inefficient beats compressed and broken.
________________


37. Snapshot IDs and ordering
Every snapshot has an increasing sequence number.
Clients discard snapshots older than the newest already processed snapshot.
Example:
received snapshot 201
received snapshot 203
received snapshot 202
Snapshot 202 is stale and may be discarded.
Reliable events remain separately deduplicated by event ID.
________________


38. Entity IDs
Every networked entity has a server-assigned ID.
Examples:
player ID
NPC ID
projectile ID
loose-object ID
effect event ID
explosion ID
damage event ID
Entity IDs are not raw memory pointers.
They must remain valid across packet transmission.
Conceptually:
using EntityId = uint32_t;
A generation value may later prevent reuse bugs:
struct NetworkEntityId
{
    uint32_t index;
    uint32_t generation;
};

________________
39. Request and event lifecycle
Every client request has a unique request ID.
Possible states:
pending
confirmed
rejected
timed out
Every server event has a unique event ID.
Clients store recently processed event IDs to reject duplicates.
Example chain:
AttackRequest ID 481
Projectile ID 9821
Explosion ID 15502
DamageEvent ID 19003
DeathEvent ID 19400
These IDs connect prediction to authoritative outcomes.
________________


40. Request rejection
The server returns an explicit rejection message.
struct RequestRejected
{
    uint32_t requestId;
    RequestType requestType;
    RejectReason reason;


    uint64_t serverTick;
};
Weapon-specific correction data may be included:
struct AttackRejected
{
    uint32_t requestId;
    AttackRejectReason reason;


    int authoritativeMagazineAmmo;
    int authoritativeReserveAmmo;
    uint64_t authoritativeNextFireTick;
};
The client then:
* Finds the prediction.
* Marks it rejected.
* Restores predicted ammo.
* Restores predicted cooldown.
* Removes or fades predicted projectile/effect.
* Corrects movement impulses caused by the rejected action.
* Records a disagreement diagnostic.
One trigger press must create one request.
The client must not repeatedly create new attack requests every tick while waiting.
________________


41. Edge-triggered versus held actions
Actions are classified.
Edge-triggered
Generated once when the button changes from up to down:
* Semi-automatic attack.
* Dash.
* Down dash.
* Freeze.
* Reload.
* Equip slot.
* Respawn.
Held
Represented while the button remains down:
* Automatic weapon fire.
* Charge attack.
* Jump.
   * Hold space down = attempt jump as much as u can
   * Client jumps everu frame they can/every tick? Idk how it works but it spams jump effect and its cool
   * But, dont send that spam to server, just send jumping = true 
* Continuous beam.
* Movement direction.
* Aim state.
An automatic weapon may generate attacks according to its local predicted cooldown while held.
Each generated shot still receives a unique request ID.
________________


42. Reliable event examples
The server sends discrete events for things that occurred once.
7 18 2026 i dont understand, sends to all clients? Idk 
Examples:
AttackConfirmed
AttackRejected
ProjectileSpawned
ProjectileImpacted
ExplosionConfirmed
DamageConfirmed
PlayerDied
PlayerRespawned
WeaponEquipped
MapChanged
MatchStarted
MatchEnded
PlayerJoined
PlayerDisconnected
A snapshot answers:
What is the current state?
An event answers:
What happened?
Both are useful.
________________


43. Interest management
Not every client needs every entity at the same frequency.
The server determines relevance.
Initial example:
local player:
authoritative correction snapshots at high priority


players within 50 meters:
20–30 Hz


important projectiles nearby:
15–30 Hz


medium-distance players and NPCs:
5–15 Hz


far NPCs:
1–5 Hz


dormant objects:
on-change only
Simulation remains 60 Hz on the server.
Only replication frequency changes.
Critical events are not delayed merely because an entity is far away.
Example:
A distant player dies.
PlayerDied still arrives reliably.

________________
## Normative relevance and per-client budgets — 2026-12-01

Status: PROPOSED. This turns §43-45 into a testable contract.

- The server replicates only entities a client can perceive: default radius
  150 m plus visibility/room, with the local player, the objective, attacks
  that hit the client, and deaths always included regardless of distance.
- The per-tick snapshot entity list is built once; per-client relevance
  filtering happens before send. Sending every actor to every client is a
  defect, not a fallback.
- Per-client budgets: <= 30 snapshots/s, <= 64 KB/s snapshot bytes, <= 20 KB/s
  events, and <= 600 entities hard. The local player and nearby hostiles are
  never dropped to meet a budget.
- Degradation follows §45: far-actor rate, then cosmetics, then quantization,
  then medium-priority rate. Authoritative simulation is never reduced.
- Navmesh/visibility for relevance reuse the server's existing spatial data; a
  new per-client full scan is not allowed.

Evidence: `net.snapshot.budget` (good, 1 Hz: snapshots, bytes, entities,
truncated), `net.irrelevant.entities` (bad: an actor a client cannot perceive
was sent), `net.event.overrun` (bad).

Acceptance: on the acceptance run, every client is within the four budgets,
0 `net.irrelevant.entities`, and 0 `net.event.overrun`.

Current state (facts, 2026-12-01): `buildAndSendSnapshot` adds every spawned
player and every NPC (up to `SERVER_CHUNKED_SNAPSHOT_ENTITY_CAPACITY = 600`) to
one entity list and sends it to every player, once per server tick. No
relevance filter is applied, so the snapshot rate is the tick rate rather than
the 20-30 Hz the interest-management section describes.

Decision log: 2026-12-01 — relevance is normative; per-client budgets as above.
Context: user direction 2026-12-01; audit "all entities to all clients".

44. Priority model
Each replicating entity may receive a priority score.
Possible inputs:
distance from client
visibility
whether entity is attacking client
whether entity is a dangerous projectile
whether state changed recently
time since last update
gamemode importance
High-priority entities receive updates first when bandwidth is limited.
The system should avoid starvation by increasing priority as time since last update grows.
________________


45. Bandwidth degradation
When bandwidth or server load is constrained, reduce transmission before reducing authoritative simulation.
Preferred degradation order:
1. Reduce far-object snapshot frequency.
2. Reduce cosmetic replication.
3. Increase quantization or compression.
4. Reduce medium-priority snapshot frequency.
5. Preserve local player, nearby enemies, attacks, damage, and deaths.
The target architecture keeps server gameplay simulation at 60 Hz.
If the server physically cannot maintain 60 Hz, it must report the problem clearly rather than silently changing gameplay speed.


45.1 Lag-compensation goal
Lag compensation exists so players can interact fairly despite:
geographic distance
packet travel time
jitter
packet loss
different client and server tick positions
Lag compensation does not remove latency.
It determines which historical or current world state the server should use when validating an action.
The server remains authoritative.
The client sends:
what action was attempted
the fixed client action tick
the rendered server-world simulation tick
the input command sequence
the approximate origin
the direction
the relevant request ID
The server maps the client tick to an estimated server tick and selects the correct validation method for the action type.
These clocks have separate jobs: the client action tick orders discrete inputs
and measures weapon cooldowns; the rendered server-world tick selects the
historical target/world state for validation. Packet receive or processing time
is neither clock and cannot replace either one.
There must not be one universal rewind rule for every interaction.
Different actions require different treatment.
Every weapon action nevertheless follows the universal client-prediction and
server-referee contract in
[`contact-authority.md`](contact-authority.md#universal-weapon-prediction-and-match-target-2026-11-19).
Hitscan, projectile, explosion, melee, and physical-contact weapons predict
immediately on the initiating client. Their validation uses action-specific
historical state and shared resolvers; none waits for a server round trip
before showing provisional local feedback.
________________


45.2 Time mapping
Potential fix for `issue-058f36d86d25`; implementation remains gated on spec
review. Every latency-sensitive weapon request carries a persistent client
action tick, the existing rendered server-world tick, and the corresponding
accepted input-command sequence. Keep these time values distinct:
uint64_t clientActionTick;
uint32_t clientSimulationTick;
uint32_t inputCommandSequence;
The server maintains an estimate of:
client tick offset
round-trip time
client-to-server travel time
jitter
clock drift
`clientActionTick` is an input-event timestamp sampled from the existing
persistent local 60 Hz clock, not a second simulation or a second world. It
orders this player's discrete actions only; damage and world state still
advance on server simulation opportunities. Cooldown legality uses its
validated value. `clientSimulationTick` remains the rendered
server-world tick used for target/world rewind; it must not be repurposed as the
action clock.

All weapon and authored-move activations use this same generic attack-request
protocol. The request carries the stable request/item identity and the selected
action or move identity as data; the server selects a reusable execution path
from the validated definition. No weapon, melee mode, or NPC receives a
weapon-specific packet type. Mode 1 repeated physical-contact evidence uses
the shared melee contact-batch protocol, not a parallel weapon-specific attack
request.

For SwordSword Mode 2, the client recognizes the second primary-click edge when
it occurs within 30 validated client action ticks of the first and sends the
same generic attack request with the selected lunge action identity. The first
click starts its normal swing immediately; the second request starts the lunge
at its own validated action tick and replaces the earlier animation/action
according to the shared interruption rule. Already-confirmed contacts from the
first action remain valid. The server verifies the tick interval and legal
move/action identity; client prediction cannot set damage, contact, or impulse
outside the shared validators. The authored lunge impulse and reach are data on
the move definition, not packet behavior.

Current implementation facts: `MultiplayerContext::clientSimulationTick`
already advances from the client's fixed 1/60-second accumulator, but
`AttackRequestPacket.clientSimulationTick` is stamped from the rendered server
snapshot tick. `basedOnInputSequence` currently carries `nextMovementSequence`,
not the distinct input-command sequence. The `client_tick` on
`weapon.attack.local_request` is `mpContext.tick`, which increments once per
`mpTick` update and is not the fixed 60 Hz action clock. The required
`clientActionTick` plus its validated input-sequence mapping are not currently
present in the attack request; do not infer action-time legality from those
existing fields. A packet change must preserve explicit protocol compatibility
and versioning.

Conceptually:
validatedClientActionTick =
    validateClientActionTick(
        clientActionTick, inputCommandSequence, serverIngressTime)
estimatedServerWorldTick =
    mapClientSimulationTickToServerTick(
        clientSimulationTick, connectionWorldTickOffset);
The validated action tick is for ordering and rate validation; cooldown legality
is compared in the validated client-action domain. The server validates
monotonic action-tick progression against accepted input sequence and
server-observed packet ingress times, allowing configured transit jitter but
never allowing a client to fast-forward its action clock. Rebase only at
session/life boundaries with an explicit generation.

The world may advance more slowly than the local action clock under overload.
For a 0.75-second cooldown, if 45 validated client action ticks pass while
only 15 server-world ticks pass, the shot is cooldown-legal. Queue its unique
request and apply it at the next authoritative simulation opportunity; do not
reject it because the world tick or packet-processing tick has not advanced 45
times. This gameplay queue is distinct from the transport receive queue and
does not increase server tick throughput.

Queue requests by validated action tick, input-command sequence, then request
ID as a deterministic tie-break. The idempotency key is
`(player_id, spawn_generation, request_id)`. A retry of a pending request
remains the same request and must not create another shot. Keep the queue
bounded. If temporarily at
capacity, apply explicit backpressure and leave the same request pending or
retryable; never silently discard it or turn backlog into a cooldown rejection.
Retain the action and target history required by queued requests. If a request
is invalid or required history truly cannot be retained, return a terminal
reason (`action_tick_invalid`, `history_expired`, etc.) and visibly reconcile
the provisional client result. Report capacity, oldest age, pending count, and
history retention.

Clamp the separate hit-validation tick to retained target/world history and
report when it is clamped. Do not allow a client to request arbitrary ancient
world states.
The server logs:
requested client tick
estimated server tick
current server tick
rewind amount in ticks
rewind amount in milliseconds
whether the value was clamped

________________
#### Weapon request ordering under server load

The validated client action tick, not packet receive, packet processing, or
server-world tick, determines whether a weapon request was legal when fired.
A server that is behind may receive several requests during one simulation
tick. It queues and deduplicates them by request ID and input sequence, then
resolves them in validated action-time order at authoritative simulation
opportunities. Retransmitting one request never creates another shot.

Weapon cooldown remains a gameplay rule. Compare each request's validated
client action tick with the weapon's authoritative next-allowed action tick.
When a request is accepted, compute its next-allowed action tick from that
request's validated client action tick plus the configured fire interval in
60 Hz ticks, never from its later processing tick. Reject as `cooldown` only
when it was not yet ready in that action-time domain.
A request that was legal but reached processing late must remain queued; low
server Hz or packet backlog alone is never a cooldown rejection. Use the
separate rendered server-world tick and bounded history for hitscan, melee, and
explosion contact; fast projectiles use historical launch validation and the
bounded fast-forward policy in section 45.6. Invalid action clocks or genuinely
unavailable validation history have explicit terminal reasons. Never bypass
fixed-tick simulation, grant extra shots, or silently extend the configured
fire interval to compensate for low server Hz.

The client predicts fire according to its local weapon cooldown in the same
60 Hz action-time domain and sends one unique request per edge-triggered shot
or generated automatic-fire shot. It does not wait for acceptance to show
provisional local effects. Pending requests are queued/retransmitted with the
same identity, not recreated as new shots. The server returns a queued/pending
receipt followed by exactly one terminal accepted/rejected result. Cooldown
decisions report validated action tick and next-allowed action tick. Timing
diagnostics also report rendered world tick, server receive/process tick, queue
delay/depth/age, measured server Hz, RTT/jitter, and whether the reason was a
true cooldown, invalid action clock, validation failure, or backlog.

Queueing changes request ordering and delivery tolerance; it does not execute
damage, explosions, or knockback outside the authoritative simulation phases.

Proof events use the existing request/result chain plus bounded queue events:

- `weapon.attack.queued`: request ID, client action tick, input sequence,
  receive tick/time, queue depth/oldest age, and reason `server_tick_backlog`.
- `weapon.attack.result`: the same request ID, validated action tick, process
  tick, weapon, target when present, accepted flag, and stable terminal reason.
- `network.combat.cooldown_reject`: only when validated action tick is before
  next-allowed action tick; include both values. This event is forbidden when
  backlog is the only reason the request is late.
- `hit.claim.accepted` / `hit.claim.rejected`: request, weapon, target and
  generation, rendered-world/pose tick and hash, and first validation gate.
- `net.prediction.damage.rollback`: request, weapon, target, server result
  event, and exact reason; never a generic uncorrelated `HIT REJECTED`.

Acceptance indicators: zero requests silently dropped or made terminally
`cooldown`-rejected solely by server backlog; each unique request has one
terminal result or remains explicitly pending/retryable; each accepted contact
applies damage at most once; all client rollbacks have a correlated server
reason. Queue count, oldest age, history coverage and server Hz are reported
alongside the decision so overload remains visible.

Review gates before implementation: agree a per-player and global queue memory
cap, queue-age/history-retention bound, per-tick processing budget, and pending
receipt/retry wire behavior. Derive limits from configured maximum weapon fire
rate and the supported backlog window; keep overflow retryable with the same
request identity. Review packet size and protocol-version compatibility for
the new action tick/sequence fields. These values must be explicit in the spec
before the source phase begins.
________________

45.3 Historical state buffer
The server maintains a bounded history of state required for validation.
History may include:
player root position
player velocity
body-part collision poses
look direction
equipped weapon
alive/dead state
movement state
dash state
freeze state
spawn generation
moving-platform transforms
important world-door or obstacle states
Conceptual frame:
struct PlayerHistoryFrame
{
    uint64_t serverTick;


    glm::vec3 position;
    glm::vec3 velocity;


    float lookYaw;
    float lookPitch;


    CollisionPose collisionPose;


    WeaponId equippedWeapon;


    bool alive;
    bool dashing;
    bool frozen;


    uint32_t spawnGeneration;
};
History is stored once per authoritative server tick.
History retention must be configurable.
Initial target:
casual maximum history:
250 milliseconds


competitive maximum history:
150–200 milliseconds


development maximum:
configurable for testing
The existence of longer history does not mean every action is permitted to use all of it.
Each action category has its own maximum rewind.
________________


45.4 Hitscan weapons
Hitscan weapons use server-side rewind.
Examples:
revolver
shotgun pellets
instant beam weapons
future rifles
Flow:
1. Client predicts the shot immediately.
2. Client sends AttackRequest with fire tick.
3. Server validates ammo, cooldown, weapon, and origin.
4. Server estimates the authoritative fire tick.
5. Server loads historical target collision poses.
6. Server performs the hitscan trace against those poses.
7. Server verifies blocking world geometry.
8. Server restores current state.
9. Server applies confirmed damage and knockback.
The server rewinds:
target collision poses
relevant moving blockers when history exists
attacker muzzle pose when required
The server does not rewind:
unrelated effects
visual particles
the entire current simulation
every loose object in the map
Each shotgun pellet uses the same rewind tick and deterministic spread seed.
The server must avoid counting the same pellet twice.
________________


45.5 Melee attacks
Melee uses a shorter and stricter rewind window than hitscan.
Melee attacks have:
windup
active window
recovery
moving collision volume
attacker movement
target movement
Flow:
1. Client sends melee request and attack-start tick.
2. Server validates the attack.
3. Server reconstructs attacker and target poses over the active window.
4. Server evaluates the melee volume at relevant ticks.
5. Server confirms the first valid or configured repeated contacts.
6. Server applies authoritative damage and knockback.
The server may evaluate several historical ticks:
active tick 1
active tick 2
active tick 3
...
Do not test only one static pose when the melee weapon moved through an arc.
Melee maximum rewind should normally be lower than hitscan because deeply rewinding close-range physical contact feels unfair to the defender.
Suggested initial maximum:
100–150 milliseconds


#### Melee prediction-first contact and referee validation

**DECIDED Melee policy:** Melee follows the universal weapon-prediction and
server-referee contract in
[`contact-authority.md`](contact-authority.md#universal-weapon-prediction-and-match-target-2026-11-19).
The local client predicts the action,
hit/grab contact, percent, and impulse immediately so the initiating player
sees one coherent result without waiting for a round trip. It submits the
candidate contact/result with its input sequence, mapped action tick, actor
generation, move-set definition/revision, action ID/instance, target ID,
contact data, and predicted impulse. Input commands preserve the order of
button press edges within a tick so “most recently pressed modifier wins” is
resolved identically by client and server; exactly simultaneous conflicts use
the move-set's JSON tie-break.

The server is the referee and shared-world publisher. It maps the requested
tick using section 45.2, uses the existing bounded history in sections 45.3
and 45.5, and rejects only when a documented plausibility check fails: the
move/revision is not allowed, the actor generation or match is invalid, the
hitbox did not overlap in the accepted historical active window, a shield or
hit limit blocks the result, the request is duplicated/stale, or the claimed
movement/contact/impulse exceeds the configured legal envelope. It must not
re-test a valid historical contact only against the newer present-day pose.
For an accepted candidate, the server records and replicates the same contact,
percent, and impulse as the canonical outcome for every client; it does not
substitute a second independently chosen hit result. This makes the server a
plausibility referee, not the first source of the attack outcome. The general
server-authoritative rules for inventory, match lifecycle, life loss, and
other modes remain in force.

On rejection or correction, send a reason and the authoritative state. Reuse
the shared correction policy: smooth small position errors and snap large or
lifecycle corrections. Show the existing server-disagreement effect for each
actual reconciliation, scaled by its magnitude, and log predicted versus
accepted/rejected target, tick, contact, percent, impulse, and the first
divergence. Accepted predictions must not receive a second impulse when the
replication arrives. The effect and diagnostics are evidence of correction,
not a second gameplay hit.

The policy remains bounded by the shared networking history and anti-abuse
limits. It does not let clients request arbitrary history, target through walls,
ignore shields, repeat a contact past the move's hit limit, or apply an
unbounded impulse. Do not introduce a Melee-only rewind window; use the shared
action-category policy. This is the desired contract, not a statement that the
runtime currently implements it.
________________
45.6 Fast projectiles
Fast projectiles include projectiles that travel far during one network round trip.
Examples:
rockets
very fast energy projectiles
high-speed launched objects
The server rewinds only the launch conditions.
Flow:
1. Client predicts projectile immediately.
2. Client sends attack tick, origin, and direction.
3. Server reconstructs the attacker muzzle at the estimated fire tick.
4. Server validates that the launch origin and direction were possible.
5. Server spawns the authoritative projectile.
6. Server simulates it forward from the accepted launch state.
The server may fast-forward the new projectile from the historical launch tick toward the current server tick.
Example:
estimated launch tick = 1000
current server tick = 1004


server spawns at tick 1000 state
server simulates projectile through ticks 1001–1004
projectile enters current world at its resulting state
Fast-forward work must be bounded.
Do not rewind the entire live world for every projectile simulation tick.
If historical collision geometry is required during fast-forward, use a limited historical query only for relevant dynamic entities.
Static world geometry does not need rewinding.
________________


45.7 Slow projectiles
Slow projectiles include:
grenades
slow energy balls
thrown objects
rolling explosives
The server validates the historical launch origin, then simulates the projectile forward authoritatively.
After launch, the projectile interacts with the current progressing authoritative world.
The server does not repeatedly rewind targets to the shooter’s original fire time whenever the projectile reaches them.
A slow projectile hitting a player one second later is evaluated at the authoritative impact time.
Flow:
historical launch validation
        ↓
authoritative forward simulation
        ↓
authoritative collision at impact tick
        ↓
damage/explosion at impact tick
This keeps projectiles understandable and prevents them from hitting where a target was long before impact.
________________


45.8 Projectile fast-forward limits
Projectile catch-up must be bounded to prevent one delayed packet from causing unlimited server work.
Configurable limits include:
maximum launch rewind ticks
maximum projectile catch-up ticks
maximum catch-up collision queries
maximum catch-up CPU time
If a request exceeds the supported limit:
clamp to oldest supported tick
or
reject with request_too_old
Do not silently spawn the projectile from an impossible position.
Log:
requested launch tick
accepted launch tick
catch-up ticks
catch-up duration
collision queries
final catch-up position
whether catch-up was clamped

________________
45.9 Explosions
Explosions use the authoritative projectile position and authoritative explosion tick.
Examples:
rocket impact
grenade fuse
grenade direct hit
explosive loose object
The server determines:
explosion position
explosion tick
targets inside radius
line of sight
damage falloff
knockback falloff
self-damage
death
The firing client may predict:
explosion effect
explosion sound
camera shake
self-knockback
temporary hitmarker
temporary remote reaction
Confirmed remote damage uses authoritative server evaluation.
For projectile explosions, do not rewind targets all the way back to the original fire tick.
Normally evaluate targets at:
authoritative explosion tick
A very small historical correction may be allowed to account for server processing and mapped tick error, but it must be bounded separately from hitscan rewind.
________________


45.10 Rocket jumping
Rocket jumping must feel immediate for the firing player.
Flow:
1. Client predicts rocket spawn.
2. Client predicts impact or explosion.
3. Client predicts local self-knockback immediately.
4. Server validates launch and explosion.
5. Server calculates authoritative self-knockback.
6. Client reconciles movement from authoritative state.
The client may predict:
horizontal impulse
vertical impulse
velocity change
movement after the impulse
The server owns:
whether the rocket existed
where it exploded
whether the player was in range
final impulse
final movement state
Small impulse differences should be corrected through input replay and smooth visual correction.
Large invalid rocket jumps must restore authoritative movement state.
Do not delay local rocket-jump movement until the explosion confirmation returns.
________________


45.11 Grenade jumping
Grenade jumping follows the same authority pattern as rocket jumping, but the grenade may:
bounce
roll
settle
move because of collision
explode from fuse
explode from direct impact
Both client and server simulate the grenade using the same loose-object physics.
The local client predicts:
grenade movement
bounce
fuse
explosion
self-knockback
The server confirms:
authoritative grenade path
authoritative explosion tick
authoritative explosion position
authoritative self-knockback
The server does not rewind the grenade explosion back to when the grenade was fired.
It uses the authoritative explosion state.
If client and server grenade paths differ:
small difference:
smooth projectile correction


medium difference:
stronger correction


major difference:
replace projectile state
Movement reconciliation then uses the confirmed explosion impulse.
________________


45.12 Player-to-player collisions
Player-to-player physical collision uses current authoritative simulation.
Do not deeply rewind players and physically resolve an old collision inside the current world.
Examples:
players body-blocking
players touching in a doorway
soft pushing
solid-player collision
player landing on another player
The local client may predict nearby physical interaction for responsiveness.
The server resolves the current collision using:
current authoritative player states
current velocity
current collision shapes
stable entity ordering
bounded depenetration
bounded impulse
The client then reconciles.
Historical player positions may be consulted for diagnostics or plausibility, but they should not normally be inserted into the current physical simulation.
This avoids:
players being pushed by old positions
retroactive body blocking
historical collision launching current players
large disagreement chains

________________
45.13 Damage, body parts, and historical poses
When rewind is used, damage must use the body part that existed in the accepted historical pose.
Examples:
head
torso
arm
leg
hand
foot
The server records:
historical target pose
body part hit
hit position
hit normal
distance
damage multiplier
final damage
Do not:
rewind the root position
but use current body-part transforms
That would create mismatched hitboxes.
Spawn generation must also match.
A request targeting spawn generation 4 must not damage generation 5 after the player has respawned.
________________


45.14 Fairness limits and failure behavior
Lag compensation must balance the shooter and defender.
It must not always accept whatever the shooter saw.
The server rejects or clamps actions when:
request is older than permitted rewind
client tick mapping is implausible
origin is outside historical muzzle tolerance
direction is invalid
weapon was not equipped
player was dead
ammo or cooldown was invalid
shot passes through blocking world geometry
target belongs to another spawn generation
required history is unavailable
Suggested behavior:
within rewind limit:
evaluate historical state


slightly beyond limit:
clamp to oldest permitted state when configured


far beyond limit:
reject as request_too_old
Every accepted or rejected compensated action logs:
action category
requested tick
accepted tick
rewind milliseconds
history source
target pose
result
clamp reason
reject reason
prediction difference
The permanent rules are:
Hitscan rewinds target poses.


Melee rewinds a short active window.


Projectiles rewind their launch, not their whole lifetime.


Fast projectiles may be boundedly fast-forwarded.


Slow projectiles collide at authoritative impact time.


Explosions use authoritative explosion position and tick.


Rocket and grenade self-knockback are predicted immediately.


Player-to-player physical collisions use current authoritative state.


The server owns final damage, knockback, death, and movement.


Every rewind is bounded, measurable, and weapon-category aware.



________________


46. Server tick overruns
The server measures each tick duration.
Target:
16.6667 milliseconds per tick
If a tick takes longer:
* Record the overrun.
* Do not use a wildly variable delta time.
   * Its 60hz
   * Its just 60hz
   * It doenst change
   * Idk wh
   * It doesnt change
   * It doenst care  about anything else any performance etc its just a fixed value of 60 do simulation 60hz  60 time s a second
   * It doesntcange doenst care about rendering it just goes 60 times a second 
* Continue fixed-step simulation.
* Limit runaway catch-up work.
* Report sustained overload.
* Reduce optional network work where possible.
* Preserve authoritative correctness.
Diagnostics should include:
current server Hz
average tick time
maximum tick time
number of overruns
entity counts
packet rates
bandwidth

________________
47. Connection architecture
The user-facing goal is:
paste code
click join
play
THATS it thats all
Nothing else no codes no 
No help menu
No port hosting
No nothing 
Users should not need to understand:
* IP addresses.
* ipconfig.
* Port forwarding.
* Router configuration.
* NAT.
* UDP hole punching.
* ICE.
* STUN.
* TURN.
* Relay routing.
Those systems are implementation details.


47.1 Worldwide networking goal
Players in any supported country should be able to:
open MiMITA
find or create a session
press Join
connect automatically
play without port forwarding
The player should not need to understand:
server regions
IP addresses
routing
NAT
ICE
STUN
TURN
relays
packet loss
authority placement
The infrastructure automatically selects:
best gameplay server region
best relay route
best coordinator endpoint
best snapshot rate
best interpolation delay
best matchmaking region
The worldwide goal does not mean eliminating geographic latency.
That is physically impossible.
The goal is:
minimize travel distance
avoid bad internet routes
keep local input immediate
keep remote players readable
recover from packet loss
choose fair authority placement

________________
47.2 Global infrastructure layers
Worldwide MiMITA infrastructure has separate layers:
global discovery and control plane
regional gameplay servers
regional relay edges
regional download/content mirrors
monitoring and health systems
Conceptually:
PLAYER
   ↓
nearest coordinator/API edge
   ↓
global session directory
   ↓
best gameplay region selected
   ↓
nearest relay edge or direct route
   ↓
authoritative gameplay server
These systems have separate responsibilities.
The coordinator discovers sessions.
The relay forwards packets.
The gameplay server simulates the match.
The content mirror distributes files.
Do not combine all responsibilities into one server process.
________________


47.3 Recommended global regions
Assuming sufficient money and player population, begin with region groups that cover major population and routing centers.
Suggested top-level regions:
North America East
North America Central
North America West


South America East
South America West, later


Western Europe
Central Europe
Northern Europe, later
Eastern Europe, later


Middle East


Africa North
Africa South
Africa West, later
Africa East, later


India


East Asia
Southeast Asia


Oceania
Example city-level deployment targets:
North America East:
Virginia, New York, Toronto, or Montreal


North America Central:
Chicago, Dallas, or Kansas City


North America West:
Los Angeles, Seattle, or San Jose


South America East:
São Paulo


South America West:
Santiago or Lima


Western Europe:
London, Paris, or Amsterdam


Central Europe:
Frankfurt or Warsaw


Northern Europe:
Stockholm or Helsinki


Middle East:
Dubai, Bahrain, or Riyadh


Africa North:
Cairo or nearby regional hub


Africa South:
Johannesburg or Cape Town


Africa West:
Lagos or Accra


Africa East:
Nairobi


India:
Mumbai, Delhi, or Chennai


East Asia:
Tokyo, Seoul, Hong Kong, or Taipei


Southeast Asia:
Singapore, Jakarta, or Kuala Lumpur


Oceania:
Sydney, Melbourne, or Auckland
The exact provider city matters less than measured real-player routing.
Do not choose regions only because a cloud dashboard labels them geographically close.
Measure actual:
RTT
jitter
packet loss
route stability
regional capacity

________________
47.4 Region identifiers
Every infrastructure location receives a stable region ID.
enum class RegionId
{
    NorthAmericaEast,
    NorthAmericaCentral,
    NorthAmericaWest,


    SouthAmericaEast,
    SouthAmericaWest,


    EuropeWest,
    EuropeCentral,
    EuropeNorth,
    EuropeEast,


    MiddleEast,


    AfricaNorth,
    AfricaSouth,
    AfricaWest,
    AfricaEast,


    India,


    EastAsia,
    SoutheastAsia,


    Oceania
};
Do not identify regions only through display strings.
A server record contains:
struct RegionDescriptor
{
    RegionId id;


    std::string displayName;
    std::string countryCode;
    std::string metroName;


    glm::vec2 approximateCoordinates;


    bool gameplayAvailable;
    bool relayAvailable;
    bool coordinatorAvailable;
};

________________
47.5 Client region probing
Before matchmaking or joining a public match, the client probes nearby regions.
A probe measures:
struct RegionProbeResult
{
    RegionId region;


    float latestRttMs;
    float smoothedRttMs;
    float jitterMs;
    float packetLossPercent;


    float routeStabilityScore;


    bool reachable;
    uint64_t measuredAt;
};
The client should probe several plausible regions, not every server in the world continuously.
Example for a Michigan player:
North America Central
North America East
North America West
Europe West
Example for a player in Malaysia:
Southeast Asia
East Asia
India
Oceania
Middle East
Probe packets must be:
small
rate limited
unauthenticated or minimally authenticated
safe against amplification abuse

________________
47.6 Region score
Do not choose a region using ping alone.
Region selection should account for:
median player RTT
worst-player RTT
jitter
packet loss
route stability
server load
available capacity
server health
required gamemode resources
Conceptual score:
float regionScore =
    medianLatencyScore     * 0.30f +
    worstLatencyScore      * 0.25f +
    jitterScore            * 0.15f +
    packetLossScore        * 0.10f +
    routeStabilityScore    * 0.10f +
    availableCapacityScore * 0.10f;
The exact weights remain configurable.
The best region is:
the healthiest region that gives the fairest
acceptable connection to the whole lobby
Not necessarily:
the lowest ping region for the party leader

________________
47.7 Party and lobby region selection
When a party contains players from multiple countries:
1. Every client submits signed recent region probes.
2. Coordinator validates probe freshness and plausibility.
3. Coordinator calculates candidate region scores.
4. Coordinator removes unavailable or overloaded regions.
5. Coordinator selects the fairest remaining region.
6. Clients receive the region choice before joining.
Example:
Player A: Michigan
Player B: Germany
Player C: Brazil
Player D: Japan
Possible measurements:
Virginia:
A 25 ms
B 95 ms
C 130 ms
D 180 ms


Frankfurt:
A 105 ms
B 18 ms
C 190 ms
D 215 ms


Dallas:
A 35 ms
B 125 ms
C 115 ms
D 165 ms
Dallas may be selected because it produces the best compromise even though it is not best for any single player.
________________


47.8 Public matchmaking regions
Automatic matchmaking should first search within the player’s good regions.
Example search expansion:
0–15 seconds:
excellent regions only


15–30 seconds:
good neighboring regions


30–60 seconds:
playable wider regions


after 60 seconds:
worldwide regions when enabled
The player may choose:
Nearby only
Balanced
Worldwide
Recommended behavior:
competitive:
prefer nearby and fair regions


casual:
allow wider regions sooner


private friend lobby:
allow any chosen region


sandbox:
allow high latency with warning
Worldwide matchmaking should not silently place a player into a 250 ms competitive match when a closer match is likely to appear shortly.
________________


47.9 Dedicated authoritative gameplay servers
Official global matches should normally run on dedicated authoritative servers.
Each gameplay server runs:
the same 60 Hz authoritative simulation
the same validation
the same gameplay definitions
the same packet protocol
the same collision and weapon systems
The region changes only where the process runs.
There must not be:
Europe gameplay rules
Japan gameplay rules
Brazil gameplay rules
There is one game simulation.
A gameplay server should have:
stable CPU performance
sufficient upload bandwidth
low packet-processing latency
monotonic clock
health reporting
crash restart
metrics
log upload
DDoS protection

________________
47.10 Regional server pools
Do not assign every match to one giant server in a region.
Each region contains a pool:
region
├── server allocator
├── available gameplay workers
├── active gameplay workers
├── relay edges
└── health monitor
A worker may host:
one large match
or
several small matches
depending on measured CPU and bandwidth budgets.
The allocator selects a worker based on:
current CPU load
tick-time history
memory
network bandwidth
match size
gamemode
map
software version
health status
Never place a new match on a server already failing to maintain the 60 Hz tick budget.
________________


47.11 Match allocation flow
Public match creation:
1. Matchmaker forms a lobby.
2. Lobby region probes are compared.
3. Best healthy region is selected.
4. Regional allocator reserves a gameplay worker.
5. Worker creates a unique match session.
6. Coordinator issues signed join tokens.
7. Clients connect directly or through relay.
8. Worker installs initial match state.
9. Match begins after required clients are ready.
The reservation includes:
struct MatchAllocation
{
    MatchId matchId;
    RegionId region;
    ServerInstanceId serverInstance;


    NetworkEndpoint directEndpoint;
    RelayRouteId relayRoute;


    ProtocolVersion protocol;
    ContentManifestHash contentHash;


    uint64_t expirationTime;
};

________________
47.12 Relay edge network
Every major gameplay region should have relay capacity.
A player preferably connects:
directly to gameplay server
When direct routing is unavailable, unstable, or undesirable:
player
→ nearest relay edge
→ gameplay server
For long-distance routes, later architecture may support:
player
→ nearest regional edge
→ private or optimized backbone
→ gameplay region edge
→ gameplay server
This can avoid poor public internet routes.
The relay does not:
simulate gameplay
validate damage
own player state
run weapons
decide collisions
It only forwards authenticated encrypted packets.
________________


47.13 Anycast and nearest-edge entry
Global services may expose one logical hostname or network address.
The network routes the player toward a nearby healthy edge.
Example:
api.mimita.fun
relay.mimita.fun
The player does not manually select:
relay-17-singapore.mimita.fun
Nearest-edge entry is useful for:
login
session discovery
region probing
join-token requests
relay allocation
Gameplay packets still travel to the selected authoritative match region.
The nearest API edge is not automatically the gameplay authority.
________________


47.14 Coordinator architecture
The coordinator should be globally available but should not simulate matches.
Coordinator responsibilities:
accounts and temporary sessions
server browser
party and lobby records
matchmaking
region probe collection
match allocation
join tokens
relay assignments
server heartbeats
host migration coordination
Architecture:
global logical coordinator
        ↓
regional stateless API instances
        ↓
replicated shared session storage
Regional API instances should be disposable.
If one fails:
DNS or traffic routing sends players to another healthy instance
Do not require every request to travel to one Michigan VPS.
________________


47.15 Global data ownership
Separate globally persistent data from temporary match data.
Persistent data:
accounts
cosmetics
friends
settings
verified MMR
bans
ownership records
Temporary session data:
room codes
join tokens
party membership
server allocation
current relay route
server heartbeat
Authoritative live match state:
players
positions
projectiles
damage
score
gamemode
match timer
Live match state stays primarily on the gameplay server.
Do not write every 60 Hz position update into a global database.
________________


47.16 Content distribution
Worldwide players must download required content from a nearby content edge.
Content includes:
game updates
maps
models
textures
sounds
weapon definitions
animation definitions
mod packages
Use:
content hashes
immutable versioned packages
regional CDN caches
resume support
parallel downloads
compression
Join flow should not download a map from the individual host’s home computer when official or cached content exists.
Flow:
client detects missing hash
→ requests signed content manifest
→ downloads from nearest healthy mirror
→ verifies hash
→ installs session-safe copy
→ joins match

________________
47.17 Cross-region private lobbies
Friends may intentionally play across distant regions.
For private lobbies:
show candidate region results
show predicted connection quality
recommend fairest region
allow host override
Example:
Recommended region: North America West


Michigan: 72 ms
Tokyo: 98 ms
Sydney: 135 ms
Do not block the match solely because latency is high.
Warn clearly:
This is a long-distance lobby.
Some remote interactions may feel delayed.
Local movement will remain immediate.

________________
47.18 Cross-region competitive matches
Competitive matchmaking should use stricter limits.
Possible initial requirements:
maximum median RTT:
configurable


maximum worst-player RTT:
configurable


maximum packet loss:
configurable


maximum jitter:
configurable


server tick health:
must remain stable
Example initial targets:
preferred RTT:
under 80 ms


acceptable RTT:
80–140 ms


high-latency exception:
140–180 ms


above 180 ms:
normally avoid for verified competition
These are starting targets and require real testing.
Private matches may ignore these limits.
Ranked matchmaking should not.
________________


47.19 Network-quality classes
Every client connection receives a quality classification.
enum class ConnectionQuality
{
    Excellent,
    Good,
    Fair,
    Poor,
    Critical
};
Possible initial classification:
Excellent:
low RTT, low jitter, almost no loss


Good:
moderate RTT, stable route


Fair:
noticeable latency or jitter but playable


Poor:
frequent corrections or packet loss


Critical:
gameplay continuity cannot be maintained
This class controls:
interpolation buffer
snapshot frequency
cosmetic traffic
extrapolation limit
compression
warning UI
reconnection policy
The classification should use a rolling measurement window.
One bad packet must not instantly classify the connection as critical.
________________


47.20 Adaptive replication by connection
Different clients in the same match may receive different snapshot rates.
Example:
Client A:
30 Hz nearby player snapshots


Client B:
20 Hz nearby player snapshots


Client C:
15 Hz nearby player snapshots
with larger interpolation buffer
The server simulation remains 60 Hz for everyone.
Only transmission changes.
Priority order:
local authoritative correction
dangerous nearby projectiles
nearby opponents
damage and death events
gamemode-critical objects
distant players
NPCs
cosmetic effects
Reliable gameplay events must not be discarded to preserve cosmetic traffic.
________________


47.21 Adaptive interpolation by route quality
Remote interpolation delay should adapt to snapshot rate and jitter.
Conceptually:
interpolationDelay =
    expectedSnapshotInterval
    + jitterMargin
    + safetyMargin;
Stable connection:
small buffer
lower visible delay
Unstable international connection:
larger buffer
higher visible delay
smoother movement
Changes to interpolation delay should happen gradually.
Do not resize the buffer aggressively every packet.
The player should see smooth motion rather than the buffer itself moving back and forth.
________________


47.22 Route monitoring and migration
The game should continue measuring routes after the match begins.
Monitor:
RTT
jitter
packet loss
relay delay
server packet queue
server health
regional outage
If a route degrades:
1. Increase interpolation safety temporarily.
2. Reduce low-priority traffic.
3. Test alternate relay path.
4. Migrate transport route when beneficial.
5. Preserve the same gameplay session.
Transport-route migration should not require restarting the match.
Example:
direct path becomes unstable
→ switch to relay
→ connection ID remains valid
→ server keeps player session

________________
47.23 Gameplay server migration
A match may need migration when:
server is failing
region suffers outage
server tick health becomes critical
host authority disconnects
maintenance requires evacuation
Migration requires periodic checkpoints containing:
server tick
random state
players
health
inventories
projectiles
loose objects
NPCs
gamemode
score
timers
pending reliable events
Possible flow:
1. Select replacement server.
2. Transfer latest checkpoint.
3. Transfer recent event journal.
4. Pause or buffer new inputs briefly.
5. Restore authoritative simulation.
6. Issue new connection route.
7. Clients reconnect or migrate transport.
8. Replay buffered inputs.
9. Resume match.
Regional migration may increase latency, so prefer another healthy server in the same region first.
________________


47.24 Regional failure hierarchy
When infrastructure fails, use this order:
1. Another gameplay worker in same location.
2. Another location in same region.
3. Neighboring region.
4. Peer-hosted authority when supported.
5. End match with recoverable result.
Example:
Frankfurt unavailable
→ Amsterdam
→ London
→ Warsaw
→ peer authority
The exact order depends on measured lobby routes.
Do not hardcode one universal geographic fallback list.
________________


47.25 Capacity scaling
Every region reports:
available gameplay workers
active matches
average CPU
95th percentile tick time
memory
outbound bandwidth
relay bandwidth
queue time
failure rate
Autoscaling may:
start more gameplay workers
stop unused workers
add relay capacity
reject new matches from unhealthy pools
redirect matchmaking to neighboring regions
Scale before servers become overloaded.
Do not wait until authoritative ticks are already missing.
________________


47.26 Region population and consolidation
Not every region will have enough players at all times.
When a region has low population:
combine matchmaking with neighboring regions
keep relay and discovery available
run fewer gameplay workers
allow friend-hosted sessions
Example:
Africa East has too few queued players
→ compare Middle East, India, and Africa South
→ choose based on measured lobby quality
Do not permanently force a country into one predefined region.
A player’s best region can change by:
ISP
city
time of day
route outage
undersea cable issues
provider congestion
Measured networking wins over geographic labels.
________________


47.27 Country support and legal boundaries
A supported country requires more than a nearby server.
Support may depend on:
network reachability
payment and account availability
local laws
data-handling requirements
sanctions or service restrictions
content rules
age requirements
The networking system should represent availability separately:
struct CountryAvailability
{
    CountryCode country;


    bool accountServiceAvailable;
    bool matchmakingAvailable;
    bool gameplayAvailable;
    bool voiceAvailable;
    bool paymentsAvailable;
};
Do not make gameplay simulation itself country-specific.
Legal and service availability belongs to infrastructure and account policy.
________________


47.28 Security and DDoS boundaries
Public gameplay server addresses should be protected behind:
provider network filtering
rate limiting
packet authentication
connection tokens
relay shielding when appropriate
automatic attack detection
server replacement
Clients must not be allowed to cause unlimited work through:
fake join requests
oversized packets
invalid entity arrays
attack-request floods
reliable-message floods
region-probe floods
Dedicated official servers reduce the risk of exposing player home addresses.
Private peer-hosted sessions may still use relays to conceal host addresses.
________________


47.29 Global monitoring
Every region reports comparable metrics.
Required metrics:
connection success rate
ICE direct success rate
relay usage rate
join duration
RTT by country and ISP
jitter
packet loss
disconnect rate
reconnect success
server tick overruns
snapshot delivery delay
correction frequency
match migration success
regional capacity
Dashboards should answer:
Can players connect?


Where are connections failing?


Which region is overloaded?


Which routes have high packet loss?


Which ISP-to-region pairs are bad?


Are players correcting too frequently?


Can servers maintain 60 Hz?
This integrates with the debug logging specification.
________________


47.30 Worldwide testing matrix
Do not claim worldwide support from local testing.
Automated and real-player tests should cover:
same-city connection
same-country connection
same-continent connection
cross-continent connection
high stable latency
high jitter
packet loss
packet duplication
packet reordering
temporary outage
relay fallback
route migration
server migration
Example simulated network profiles:
Profile A:
30 ms RTT
2 ms jitter
0.1% loss


Profile B:
90 ms RTT
8 ms jitter
0.5% loss


Profile C:
150 ms RTT
20 ms jitter
1% loss


Profile D:
220 ms RTT
35 ms jitter
3% loss


Profile E:
temporary 2-second outage
followed by recovery
Test every major feature under each profile:
walking
jumping
dash
freeze
hitscan
melee
rocket
grenade
rocket jumping
grenade jumping
damage
death
respawn
map change
join in progress

________________
47.31 Worldwide success conditions
The worldwide architecture is successful when:
players never need manual port forwarding


a failed direct connection automatically tries relay


region selection considers the whole lobby


local input appears immediately


remote movement remains readable under supported jitter


replaceable packet loss does not corrupt state


important events are acknowledged or reconstructed


duplicate events do not apply twice


temporary connection loss enters reconnection


server overload is detected before gameplay silently slows


official matches run on healthy regional authority


content downloads come from nearby mirrors


regional outage has a defined fallback


global metrics identify country-specific failures
Suggested measurable targets:
connection establishment success:
greater than 99% where network access is supported


reliable event integrity:
no lost confirmed damage, death, spawn, or map transition


duplicate authoritative events:
0


server simulation:
60 Hz target with measured overrun limits


local input presentation:
same local simulation tick


unexpected match termination:
tracked by region, provider, ISP, and cause


reconnection success:
measured and improved continuously

________________
47.32 Best final global architecture
The long-term worldwide architecture is:
GLOBAL CONTROL PLANE
accounts
parties
matchmaking
session discovery
region selection
join tokens
server allocation


REGIONAL GAMEPLAY PLANE
60 Hz authoritative gameplay servers
regional match allocators
regional server pools
regional checkpoints


GLOBAL RELAY PLANE
nearest packet edges
direct-route fallback
IP separation
optimized long-distance routing


CONTENT PLANE
regional CDN mirrors
versioned assets
hash verification


OBSERVABILITY PLANE
global metrics
regional health
network-quality analysis
debug-log collection
The permanent rules are:
Players choose who they want to play with.


The infrastructure chooses where the match should run.


Geography suggests candidate regions.


Real measurements select the final region.


The server closest to one player is not automatically fairest.


Official global matches use regional authoritative servers.


Private matches may use peer authority.


Relays fix reachability and routing, not gameplay authority.


The gameplay simulation remains identical in every region.


Local input is predicted immediately.


Remote state is interpolated adaptively.


Critical events are delivered or reconstructed.


The internet may drop packets.


The match must not lose its truth because a packet was dropped.

________________


48. Server startup
User flow:
1. Open MiMITA.
2. click Play.
3. click online/community servers.
4. Select server settings. NPCs on/off, server name, map u want, gamemode u want, player limit, etc
5. Press Start.
6. Receive a server code. dont join server yet! 
7. Join the server as a client when u click "Connect to this server" button underneath the generated code. 
Starting the server launches or activates:
mimita.exe --server
The server process may remain running when the host client leaves the match.
If host leaves and stops the server, we need todo 7 18 2026 architecture where other players can become the host, hostmigration


48.1. PLAYERS HOST THEIR OWN SERVERS FIRST BEFORE CLOUD SERVERS


7 20 2026 update
* Self-hosted servers
* * This should come before building an enormous official cloud fleet.
* * Your spec already calls for a configurable coordinator, direct invites, community listings and a bundled dedicated server.
* * Required self-host package
* * Produce:
* * mimita-server.exe        Windows
* mimita-server            Linux
* Docker image             Linux hosting
* server-config.json
* * Configuration:
* * {
*   "name": "Sydney Movement Server",
*   "region": "oce-sydney",
*   "map": "funworld3",
*   "gamemode": "endless",
*   "max_players": 16,
*   "public": true,
*   "coordinator_url": "https://api.mimita.fun",
*   "require_relay": false
* }
* * Add:
* * Linux socket support rather than only Winsock
* Graceful restart
* Structured logs
* Crash restart
* Configurable ports
* Automatic coordinator registration
* Heartbeats
* Version and content hashes
* Password/protected-session support
* Ban list and admin permissions
* Server console
* Docker health check
* Server-browser metadata
* Signed mimita://join/... links
* * The inspected server is currently tied directly to Winsock and Windows process APIs, so Linux server portability remains significant work.
* * Open coordinator
* * Publish a small coordinator package that communities can run:
* * mimita-coordinator
* ├── room registry
* ├── server heartbeats
* ├── ICE signaling
* ├── join-token signing
* ├── TURN credential issuance
* └── server browser API
* * Clients can default to mimita.fun, while allowing:
* * coordinator_url=https://community.example
* * Direct IP joining should remain available as an emergency fallback.
* * That means MiMITA remains playable even if your company, website or primary coordinator disappears.!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
* 7 20 2026 the long term goal with networking is that, even if ALL servers are down, mimita.fun servers are down, i stopped working on it, etc etc. this game is STILL fully modifiable, still FULLY working online play, still FULLY code-able and fixable even from someone who doesnt really know what the are doing (like me) etc. 
   * Bc i wish sooooo bad 
   * Need for madness had open source multilpauer 
   * Like that would eb so fucking sicjkkkkkkk i wnana plau with people
   * And AND IN GAME
   * IN GAME SERVER BROWSER
   * AND OUT OF GAME NOTIFICATIONS
   * Discord
   * Email
   * Etc
   * EMAIL me bro 
   * When someoens online EMAIL me
   * When i open the game SHHOW ME HOW MUHCH PPL ARE ONLINE dude thats HUGE please
   * Like green dot, 3714 people are online, and like turquoise flashing dot, 31 people are in matchmaking queue RIGHT NOW!
   * Like u can join RIGHT NOW!!!
   * All should be in the game, the .exe the whatever, so even as a beginner who knows nothing, u can clearly see ok people are actually playing this and stuff 
48.2. Worldwide reliability proof 


Heres this 7 20 2026
* Worldwide reliability proof
* * Do not call it worldwide until automated tests prove it.
* * Your target test matrix should run every important mechanic under:
* * Profile        RTT        Jitter        Loss
* Local        30 ms        2 ms        0.1%
* Regional        90 ms        8 ms        0.5%
* International        150 ms        20 ms        1%
* Extreme        220 ms        35 ms        3%
* Outage        2-second disconnect followed by recovery                
* * Test:
* * Movement
* Dash, freeze and down-dash
* Hitscan
* Shotguns
* Melee
* Rockets and grenades
* Rocket/grenade jumping
* Death and instant respawn
* Rejoining
* Duplicate and reordered packets
* TURN fallback
* Route change
* Server restart
* Join-in-progress
* Map change
* * These profiles and success conditions are already clearly defined in the spec.
* * Release gates:
* * >99% supported-network connection success
* 0 duplicate damage/death/spawn events
* 0 permanently lost confirmed gameplay events
* 60 Hz authority maintained within measured limits
* automatic TURN fallback
* successful temporary-outage reconnection
* no manual port forwarding




48.3. People online at 2AM, u can play at any time


7 20 2026
* The “people online at 2 AM” part
* * Networking makes a match reachable. It does not create players.
* * The approximate population math is:
* * average concurrent players
* ≈ daily active players × average session minutes ÷ 1,440
* * Examples:
* * 2,400 DAU × 60 minutes ÷ 1,440
* ≈ 100 average concurrent players
* * 4,800 DAU × 30 minutes ÷ 1,440
* ≈ 100 average concurrent players
* * Because players are divided by region, gamemode and skill level, stable instant matchmaking usually requires more than the raw average.
* * To make low-population hours feel alive:
* * Use one broad casual/endless queue initially
* Expand matchmaking regions gradually
* Let players enter an NPC fighting lobby while waiting
* Keep public community servers visible
* Support join-in-progress
* Make rounds extremely short
* Avoid splitting the population across too many modes
* Run official always-on servers
* Let community servers cover countries where you have no official region
* * The strongest early structure is probably:
* * Endless = main global population pool
* Duels = fast opt-in matchmaking
* Competitive = added after sufficient population
* Private/self-hosted = always available


7 20 2026 bonus implementation order from AI thanks
* Exact implementation order
* Milestone 1 — Reliable online gameplay
* Finish generic AttackRequest.
* Delete legacy weapon packet paths.
* Finish input sequencing and reconciliation.
* Finish reliable/unreliable logical channels.
* Add packet authentication and encryption.
* Test every mechanic through death and respawn.
* Pass simulated 220 ms, jitter, loss and outage profiles.
* Milestone 2 — Worldwide private rooms
* Valid HTTPS coordinator.
* Short-lived signed join and TURN credentials.
* Multiple STUN/TURN endpoints.
* Automatic direct-to-relay fallback.
* Reconnect without losing player identity or match state.
* Real tests between Michigan, Europe and Australia.
* Milestone 3 — Self-hosted ecosystem
* Windows and Linux dedicated packages.
* Docker image.
* Server browser and heartbeats.
* Community coordinator package.
* Configurable coordinator URL.
* Direct and signed invite links.
* Version/content compatibility checks.
* Milestone 4 — Official global matchmaking
* Region probes.
* Party-aware region scoring.
* Matchmaker.
* Regional worker allocator.
* Official server pools.
* Regional relay edges.
* Global metrics and alerts.
* Rate limiting and DDoS boundaries.
* Regional CDN and content manifests.
* Autoscaling and regional failure fallback.
* Milestone 5 — 24/7 population
* One concentrated public queue.
* Waiting/practice lobby.
* Community-host incentives.
* Player acquisition and retention loop.
* Add modes only when concurrency supports them.
* * The fastest route is not “deploy servers in every country immediately.” It is:
* * one correct gameplay protocol
* → worldwide room-code beta
* → easy self-hosting
* → community servers supply regional coverage
* → official regional servers
* → global matchmaking
* * That converts the remaining system from unknown pieces into known, testable modules. The architecture is possible; the work left is now a finite queue rather than an unsolved problem.        


48.4. NO LOCALHOST
ALL WE 
* 7 22 2026 1218 all we do is just the same 
* 1 single function, room code joining function, hats all we do
* We dont do localhost, juts call coordinator 
* Like i knowwwwww its ugh 
* But its fine
* Coorndiator its like 0.000001 usd to make 1 room it dont matta
* 2026 10 16 0334 jorj update - idk what  i reallt truly meant by this? i meant like, dont do localhost as in, dont write/maintain code that only serves like a local purpose. like dont do localhost "server" and then say its online when  ppl across the world cant connect to me bc its just a local thing. this relates to greater move of, i want to make this entire project client/server, so there is not a single thing taht can even exist without being able to be sent back/froth across client/sevrer, bc really at the core of it its just sending packets and data etc over the internet so u can put whatever however in those 


________________


49. Initial server settings
Initial settings include:
server name
map
gamemode
maximum players
public or password-protected
NPCs enabled or disabled
public listing enabled or disabled
Initial practical maximum:
16 players
The architecture should avoid assumptions that permanently limit it to 16.
Larger capacities can be developed after correctness and profiling.
Do not claim 999 players are supported until they have been measured and tested.
________________


50. Server code
The coordinator creates an easy-to-type server code.
Avoid confusing characters:
O
0
I
l
1
Y
Example:
ZMRJKLW
The code is only an identifier used to locate the active session.
It is not itself the private authentication credential.
Dont use the letter Y because developer’s keyboard Y key is broken.
________________


51. Coordinator responsibilities
The coordinator service stores temporary session discovery information.
Public session information may include:
{
  "code": "ZMRJKLW",
  "server_name": "MiMITA Server",
  "status": "online",
  "map": "funworldv3",
  "gamemode": "sandbox",
  "players": 3,
  "max_players": 16,
  "password_protected": false,
  "last_heartbeat": "2026-07-18T09:00:00-04:00"
}
Private connection information is not returned publicly.
The coordinator may assist with:
* Session discovery.
* Temporary authentication.
* ICE signaling.
* Exchanging connection candidates.
* Relay assignment.
* Server-list heartbeat.
* Join-token issuance.
The coordinator does not simulate gameplay.
________________


52. Join token
When a player requests to join a room, the coordinator creates a temporary signed join token.
The token may include:
session ID
player session ID
expiration time
permissions
random nonce
cryptographic signature
Conceptual result:
{
  "join_token": "signed-temporary-token"
}
The server accepts a joining connection only when the token is:
* Signed correctly.
* Intended for this session.
* Not expired.
* Not already consumed when single-use.
* Associated with the connecting player session.
This prevents random internet packets from impersonating players.
________________


53. Joining flow
1. Player enters server code.
2. Client contacts coordinator.
3. Coordinator checks server heartbeat.
4. Coordinator verifies capacity and access rules.
5. Coordinator issues temporary connection credentials.
6. Host and joining client exchange ICE information.
7. Clients attempt direct connection.
8. If direct connection fails, use relay when available.
9. Client opens transport connection to authoritative server.
10. Server verifies join token.
11. Server sends protocol and content requirements.
12. Client verifies compatible game data.
13. Server sends initial world state.
14. Client acknowledges world load.
15. Server spawns or queues the player.
16. Player enters gameplay.

________________
54. ICE and connection establishment
ICE tries available network routes.
Possible candidate types:
host candidate:
local network address


server-reflexive candidate:
public-facing route discovered through STUN


relay candidate:
traffic forwarded through a relay
Simplified explanation:
Both computers automatically test which route lets them exchange packets.
No user port forwarding should be required.
________________


55. Relay fallback
Connection preference:
1. Direct connection when it works safely.
2. Relay connection when direct connection fails.
Correctness and ease of joining come before minimizing relay cost.
Relay usage can later be reduced through:
* Better direct-connect success.
* Regional relay selection.
* Packet compression.
* Snapshot prioritization.
* Bandwidth measurement.
* Efficient protocols.
The player should not need to solve network configuration manually.

Temporary global direct-only test mode
The coordinator owns a repo-managed JSON policy for whether it issues TURN
relay credentials. When the policy is disabled, clients must discard any local
TURN credentials and must not gather or select relay candidates for new or
reconnected sessions. Keep room-code discovery, ICE signaling, and STUN
available so the test isolates relay fallback. Existing sessions may finish;
the policy applies to new negotiations. The feature remains enabled in code so
the operator can turn it back on through the same JSON setting.

Record the actual deployment activation time in UTC and America/New_York. The
operator requested a test start near 2026-11-02 08:34 EST; do not claim that
time as the activation unless the coordinator was actually switched then.
________________


56. IP privacy
A direct peer-to-peer connection may expose network address information to the participating peers at the transport layer.
A room code or hash does not inherently hide an IP address.
To prevent peers from learning each other’s public network addresses, traffic must go through a relay.
Therefore:
direct connection:
lower infrastructure cost
may expose peer network addresses


relay connection:
higher infrastructure cost
better address separation
The interface should not display player IP addresses.
Server administration should identify users by:
* Player name.
* Player ID.
* Session ID.
* Ping.
* Connection state, great, good, fair, poor, critical


56.1. Security!
Hi 7 20 2026
* Major security work
* Replace the current coordinator connection
* * The client currently defaults to:
* * http://107.191.48.226:3001
* * and the HTTPS path disables certificate-name, date and CA validation.
* * Before public release:
* * Use https://api.mimita.fun
* Require a valid certificate
* Never ignore certificate failures
* Sign short-lived join tokens
* Bind tokens to room, server, player and expiration
* Rotate signing keys safely
* Give TURN credentials short expirations
* Add API rate limits
* Add replay prevention
* Avoid logging complete secrets or SDP credentials
* Authenticate and encrypt gameplay packets
* * ICE discovers a route. ICE alone is not the gameplay-security layer.
* * Add authenticated encryption above the transport, such as:
* * Noise/DTLS handshake
*         ↓
* session keys
*         ↓
* AEAD-encrypted gameplay datagrams
*         ↓
* packet sequence prevents replay
* * The server must reject a packet before doing expensive parsing when its authentication tag is invalid.
* * Remove the single-point hardcoding
* * The current configuration defaults to one STUN address and one TURN address.
* * Production needs a returned endpoint list:
* * {
*   "stun": [
*     "stun-na-east.mimita.fun",
*     "stun-eu-central.mimita.fun",
*     "stun-ap-southeast.mimita.fun"
*   ],
*   "turn": [
*     {
*       "host": "turn-na-east.mimita.fun",
*       "priority": 10
*     },
*     {
*       "host": "turn-eu-central.mimita.fun",
*       "priority": 20
*     }
*   ]
* }
* * Clients should attempt multiple endpoints and report which route succeeded.


________________


57. Initial state synchronization
After authentication, the server sends a complete initial state.
This includes:
* Server configuration.
* Current map.
* Gamemode state.
* Current server tick.
* Player list.
* Player transforms.
* Health and life state.
* Inventories and equipped weapons.
* Active projectiles.
* Active loose objects.
* NPC states.
* Scores.
* Match timer.
* Relevant persistent effects.
* Version and content hashes.
The joining client must not enter normal incremental snapshot processing before the initial state is installed.
But also dont lag the joining players game if the state is slow to load. Just get them in there. And make load times as low as possible 7 18 2026 
________________


58. Join-in-progress behavior
Join behavior depends on gamemode.
Endless:
spawn immediately when state is ready


Casual round-based:
join immediately when safe, or wait for next short round


Competitive:
wait for a controlled round boundary


Spectator:
enter immediately as observer
A waiting practice space may exist, but it is still client/server gameplay. Like  the players taht are waiting to join canjust play a small mode vs NPCs in a lobby of some kind so theure not just sitting there doing nothing 
If an offline practice instance is shown while waiting, it runs through a private local server process rather than an unrelated local gameplay path.
________________


59. Content compatibility
Before joining, client and server compare:
network protocol version
gameplay schema version
map hash
weapon-definition hash
animation-definition hash
required asset manifest
mod list, when applicable
If required content differs:
1. Identify mismatched content.
2. Download the server-approved version when permitted.
3. Preserve the user’s existing file rather than silently deleting it. also notify them that their file was found not valid, renamed to (file name) at (location) and u are downloading the valid file (file name) and then u will join 
4. Load the matching version for this session.
5. Recheck hashes.
The server should reject incompatible gameplay data rather than allowing clients to simulate different weapon or physics rules.
________________


60. Reconnection
When connectivity is lost:
1. Client enters Reconnecting.
2. Client retains temporary session state.
3. Client attempts connection again.
4. Server reserves the player’s slot temporarily.
5. Valid reconnect token restores the player session.
6. Server sends authoritative recovery state.
7. Client clears invalid prediction history.
8. Gameplay resumes.
Reconnect data may preserve:
* Player identity.
* Team.
* Kills and deaths.
* Inventory.
* Session permissions.
* Position, where safe.
* Alive/dead state.
* Current match membership.
Initial slot reservation target:
60 seconds

________________
61. Reconnect attempts
Use bounded exponential backoff.
Example:
attempt 1 in 1 second
attempt 2 in 2 seconds
attempt 3 in 4 seconds
attempt 4 in 8 seconds
attempt 5 in 12 seconds
Cap the delay.
Do not continue forever without informing the user.
Display:
Connection lost.
Reconnect attempt 3/10…

________________
62. Disconnect behavior
Remote player disconnects
The server:
* Marks connection unavailable.
* Reserves session temporarily.
* Decides what happens to the player body.
* Notifies other clients when necessary.
* Removes the entity after timeout if reconnection fails.
Host client leaves
If the host only closes or leaves the visible client:
the separate server process may continue
The server is not automatically stopped unless requested.
Authoritative server process ends
All connected clients lose authority source.
Without migration support, the match ends.
BUT WITH MIGRATION SUPPORT WHICH WE TODO NEED TO ADD THE MATCH CAN KEEP GOING . 7 18 2026 so we need that 
________________


63. Host migration
Host migration is a later architecture.
It is not merely selecting the player with the lowest ping.
To preserve the match, another machine needs enough authoritative state to recreate the server.
This requires one of:
every client maintains a recoverable server checkpoint
or:
a selected backup host receives periodic authoritative checkpoints
Checkpoint state includes:
* Server tick.
* Random-number state.
* Players.
* Inventories.
* Health.
* Projectiles.
* Loose objects.
* NPCs.
* Gamemode state.
* Score.
* Match timer.
* Pending reliable events.
* Session permissions.
Only after checkpoint replication exists can exact-state host migration be promised.
Initial implementation may display:
Host connection lost.
Match ended because host migration is not available yet.
Later flow:
Host left. Picking next best host…
New host: PlayerName
Restoring match…

________________
64. Server browser
A public server may post a heartbeat to the coordinator.
The server browser can display:
* Server name.
* Server code or Join button.
* Map.
* Gamemode.
* Player count.
* Maximum players.
* Password-protected status.
* Ping estimate relative to the person browsing servers. 
* Date/time listed.
* Version compatibility.
The authoritative server still runs on the host or dedicated machine.
The server browser is discovery, not gameplay authority. 
The server browser simulates NO gameplay. Its a 1gb ram 20gb memory VPS its for website mostly so it cant do that stuff uet. 
________________


65. Portable and self-hosted discovery
Long-term survival goal:
MiMITA should remain playable if mimita.fun disappears.
Support may include:
* Open-source coordinator.
* Configurable coordinator address.
* Direct connection invites.
* Community server listings.
* Portable signed connection invites.
* Dedicated-server executable bundled with the game.
Possible invite:
mimita://join/v1/...
A decentralized public listing system is a separate future project.
It should not block implementing reliable client/server gameplay now.
________________


66. Dedicated server
The same authoritative server simulation should run in:
mimita.exe --server
or a dedicated package such as:
mimita-server.exe
The dedicated server:
* Has no rendering requirement.
* Runs the same 60 Hz gameplay simulation.
* Loads the same gameplay definitions.
* Uses the same packet protocol.
* Uses the same validation.
* Produces the same snapshots and events.
* Does not create a new gameplay code path.
________________


67. Server console commands
Initial commands:
server_help
server_info
server_stop
server_restart
server_leave
server_map
server_help
Lists available commands and usage.
server_info
Displays:
server code
server name
map
gamemode
uptime
current players
maximum players
connection type
server tick rate
snapshot rates
bandwidth
Player information example:
Jorj1357         0 ms (host client)
Builderman      42 ms
Quickscoper     71 ms
Do not display player IP addresses.
server_stop
Stops the authoritative server and disconnects clients with a clear reason. 
“Disconnected from (server id)
Reason: Host stopped server”
server_restart
Restarts using the same configuration and attempts to preserve the server listing and code where safe.
“Host restarted server. Attempting to reconnect to server (id)... (attempt N/N)”
server_leave
Leaves the visible client while allowing the separate server process to continue.
server_map
Displays current and available maps or requests a controlled map transition.
Server_map_list
Lists all maps available , in number form
So like
Funworld… 1
Chainofjudgement… 2
Aabbtest… 3
Writing server_map 2 means “I request this server’s map be changed to Chainofjudgement”
So all plauerrs are gonna change to be on the map Chainofjudgement
________________


67.1 One-command local server preset start and rejoin

A local server preset is a named setup of server settings such as map,
gamemode, player limit, startup NPC policy, and whether the host client should
join. A terminal alias may expand to that preset command. For example,
`config/command-aliases.json` currently maps `ss` to
`server_start_preset sandbox_1`.

The short command is meant to perform the same setup as the GUI buttons for
starting a server: apply the selected JSON preset's settings, launch the
dedicated server, connect the local host client as soon as the local gameplay
server is ready, and register the room with the coordinator in parallel. The
room code appears when registration finishes and is used by remote clients; it
does not gate the local host's gameplay. It must not require menu navigation or
manual room-code copying.
The command is a shortcut through the GUI's server setup behavior, not a
separate local-only server path. It must not require the player to repeat
Leave to recover from stale state.

After a player leaves, `server_leave` disconnects that player but leaves the
server process running. The server is the clubhouse; the client is the player
inside it. Leaving takes the player out, not the clubhouse down. `ss` must
follow this contract:

1. If the player is connected to any server, host or client, do nothing and
   print a clear message such as `You're already in a game.`
2. If the player is disconnected and the existing `ss` sandbox server is
   healthy and has the expected identity, rejoin it whether its coordinator
   room code is already published or still pending.
3. If no suitable sandbox server exists, start one and connect the local host
   client as soon as its local gameplay loop is ready. Coordinator registration
   proceeds in parallel and must not block local gameplay.
4. When starting a new server, apply the selected preset settings and register
   it with the coordinator in the background. The local host may use the
   existing direct UDP client/server protocol to reach that same machine; this
   does not replace coordinator registration or remote room-code/ICE joins.
   When reusing a server, verify its process and preset identity, then connect
   locally without waiting for a fresh room lookup. The server remains
   authoritative and gameplay commands use the normal network protocol.
5. If a server has the wrong identity or ownership is unclear, do not join,
   disable identity checks, or stop that process. Explain the conflict.
6. Report success only after the client is connected. If disconnect is still
   completing, wait for it or explain that state; never ask the player to
   leave a second time as a workaround.

This is idempotent: each invocation either says the player is already in a
game or ends with one client connected to one intended sandbox server. Leaving
does not unregister or stop that server. Re-running `ss` after leaving should
reuse it when it is still healthy and registered, so it remains joinable.

### Shared start and existing-server reuse path

Preset commands and GUI start buttons share server settings and coordinator
registration. A local host client connects directly over the normal UDP game
protocol as soon as the local server loop is ready. Room registration and room
code publication continue independently so remote clients can join through
coordinator/ICE. Reuse verifies that the server is still running and matches
the selected preset before connecting locally.

Implementation status (2026-10-24): `launchServerPresetAndJoin()` and the GUI
Start Server button queue the local direct UDP connection immediately. The
dedicated server runs its authoritative loop while TURN credentials,
candidates, and coordinator room registration finish on a background worker.
The room-file handshake publishes the room code for remote joins without
replacing an active local connection. Server reuse still checks that its
process is alive and matches the selected map, mode, name, and port.

This implementation does not yet prove live join/rejoin behavior. The reuse
comparison is the currently available local preset identity; it does not
independently verify coordinator health before attempting a local join. The
user-visible `ss` sequence must still be exercised once in a real client and
journal before claiming it works end to end.

A localhost address means “this same computer.” It can connect a separate
client process to a separate server process using the client/server packet
protocol; it is not the old single-player architecture. The local host may use
that route for immediate gameplay while coordinator registration continues.
This does not prove that another computer can reach the server: remote clients
still use the registered room through coordinator/ICE. A localhost-only test
cannot count as external multiplayer acceptance. The regression
`docs/regressions/dev-loop/dev-loop-bypassed-REG-2026-09-27.md` still applies
to dev-loop scenarios that claim to validate remote room-code/ICE joins. Keep
room lookup failure separate from a wrong run/build identity. A run/build
metadata difference is warning-only and must not block the join; see
“Non-blocking runtime identity metadata” above. The exact user-reported text
“room identity not found” was not found as a literal in the inspected
command/network owners; capture the exact text and journal event during
reproduction.

`docs/specs/dev-loop/dev-loop.md` section 19.7 records the reported failure
and runtime evidence needed when this command is sent through the AI/dev-loop
path. Section 22 there documents the dev-loop's own command-line options.

### Non-blocking runtime identity metadata — 2026-11-24

Runtime `run_id` and expected `build_id` launch metadata are diagnostics, not a
connection gate. They are not ownership, authentication, protocol, or content
identity. A client must never reject, tear down, or refuse to spawn because the
server's runtime run id or expected build id differs from a value inherited in
the client environment.

When a welcome, join accept, or reconnect accept carries different runtime
identity metadata, the client emits one bounded
`network.server-identity-warning` event with `blocked=false`, the stage,
expected/actual run ids, expected/actual build ids, and whether run and build
differ. It then continues the normal join, map-sync, spawn, and gameplay path.
The warning must not change connection state or suppress map readiness.

Compatibility is decided by the transport protocol version, packet schema
validation, content/map identity, and explicit server authorization. A stale
`MIMITA_EXPECTED_RUN_ID` from a dev-loop or test harness is especially expected
after a local server restart or a GUI-created server; it must not make the
server unjoinable.

Process/preset ownership checks remain separate and may still block a client
from attaching to a knowingly different server. Pinned dev-loop test runs may
assert an exact run/build identity in their scenario verdict, but the runtime
itself records the mismatch as a warning instead of breaking the session.

## Connectivity FAQ — can other people join?

The project is client/server. “Local” is a transport scope, not a separate
single-player architecture.

### What does `127.0.0.1` mean?

`127.0.0.1` is loopback: “this same computer.” A separate local server and client
process can use it, but a player on another computer cannot.

### Am I hosting something other people can join?

- **Yes** when the server is registered with the coordinator and a public room
  code exists.
- **No** when the address is `127.0.0.1`, or when the room code starts with
  `LOCAL-`, or when coordinator registration failed.
- A local server must stay visibly marked **LOCAL ONLY / OFFLINE — remote
  players cannot join**. Do not display only a normal room code.

### How do I launch a public room-code server?

Use the normal server/preset path, for example:

```text
mimita.exe --server --mode sandbox --gamemode sandbox --map funworld3
```

Or use the in-game server start button / preset command:

```text
server_start_preset sandbox_1
ss
```

The server starts its local authoritative loop first; coordinator registration
runs in the background. The room code appears after registration succeeds. The
same room code must be shown in the room HUD and in the journal as
`network.room.registered` with a public code.

### How do I launch loopback-only dev mode?

```text
mimita.exe --server --bind 127.0.0.1:24632 --mode sandbox --gamemode sandbox
mimita.exe --client --connect 127.0.0.1:24632
```

The dev loop also provides this as mode `1`:

```text
python devscripts/dev-loop.py --launch-mode 1
```

This is for development only. It must not be described as public/online, and it
cannot be accepted as evidence that another computer can join.

### How do I join a public room?

```text
mimita.exe --client --room <ROOM-CODE>
```

Or use the online menu/server browser. Joining uses the coordinator and ICE; the
client must show the room code and current connection stage.

### What happens if the coordinator is unreachable?

- The local server may remain playable.
- The room becomes **LOCAL ONLY / OFFLINE**.
- Show a persistent, high-visibility in-game banner/tip and a terminal message.
- Emit bounded events:
  - `network.coordinator.offline`
  - `network.room.registration_failed`
  - `network.public-join-disabled`
- Do not show a public room code or say that remote players can join.
- Background retry may continue; a successful retry must emit
  `network.room.registered` and return the room to public status.

### What room am I in?

The room HUD and terminal status must show:

- current room code,
- public / LOCAL ONLY / OFFLINE state,
- current connection state,
- whether the server is registered with the coordinator.

Empty or stale room codes must not be presented as an active public room.

________________

68. Map changes
The server owns map changes.
Flow:
1. Server chooses next map.
2. Server emits MapChangePreparing.
3. Clients stop accepting normal gameplay input.
4. Server sends required map identity and hash.
5. Clients load and acknowledge.
6. Server resets world state.
7. Server sends initial map snapshot.
8. Server emits MapStarted.
9. Clients resume gameplay.
One client cannot independently change the authoritative map.
________________


69. NPC authority
NPCs are server-authoritative.
Npcs use the same functions that players use. Move, collide, shoot, aim, etc. the are just like practice bots. NO CUSTOM LOGIC FOR NPCS 
The server owns:
* NPC spawn.
* AI decisions.
* Navigation.
* Movement.
* Attacks.
* Damage.
* Health.
* Death.
* Loot or score effects.
Clients render and interpolate NPC state.
Clients must not each create unrelated local NPC worlds.
A private one-player server still simulates NPCs on its server process.
________________


70. NPC update rates
The server simulates NPC logic and physics at defined rates.
Important combat NPCs may require 60 Hz movement and collision simulation.
Expensive decision-making may run less frequently.
Example:
physics and combat resolution: 60 Hz
nearby AI decisions: 10–30 Hz
far AI decisions: 1–5 Hz
network snapshot transmission: based on relevance
Lower AI decision frequency does not mean the server stops simulating the entity’s physical movement.
________________


71. Effects replication
Effects are produced from named gameplay events.
Examples:
weapon fired
projectile trail started
projectile impacted
explosion occurred
player damaged
player died
dash occurred
freeze occurred
movement direction changed
Local client prediction may start effects instantly.
The server event confirms and replicates them to other players. 
Idk how to do this but need instant effects as well, like instant world hit effects and instant explosion effects nad sounds. No delays allowed. Matbe do like a servr disagree effect as well? Or like server unconfirmed hit effect for a little/ not sure 
Effects should use unique event IDs to prevent duplicates.
The effects system does not decide gameplay authority.
________________


72. Animation replication
The network does not need to transmit every bone every tick.
Transmit semantic animation state:
movement state
movement direction
grounded
vertical velocity
dash state
freeze state
weapon pose
attack event
reload state
death state
respawn generation
Remote clients reconstruct animation using the same animation system.
SAME ANIMATION SSTEM
THAT NPCS USE
PLRS USE
SERVER USERS
CLIENT USERS
Ok 
Server doesnt do animations, it just sas
Hi clients, at tick 2875, plr jorj1357 started moving, i confirmed it, so u all start simulating the animation using the same function that server has, client has, etc 
All u use that same function to simulate that plr’s animation, then when that plr stops moving, stop simulating that plr’s animation
Every respawn receives a new life or spawn generation ID so stale animation events from the prior body are ignored.
________________


73. Spawn generations
Entities that can die and respawn need a generation value.
Example:
struct SpawnIdentity
{
    EntityId playerId;
    uint32_t spawnGeneration;
};
Packets for generation 4 must not mutate the player after generation 5 has spawned.
This prevents:
* Old death events affecting the new body.
* Old weapon poses returning after respawn.
* Old freeze events attaching to the respawned player.
* Old projectile ownership references being confused.


73.1. Spawning plauer function
Its this 


 completeAuthoritativeSpawn is now the ONLY function that calls resetPlayerForSpawn. One spawn = one generation increment.


7 18 2026 1707 just use htis
Its just this 1 function
BC WE HAVE DEATH ISSUES AND UGH SO JUST USE HTIS 1
I ahvent tested if it works or not yet th o so ugh 


________________


74. Server disagreement feedback
Corrections should be measurable. Every actual server correction emits one
disagreement event; when its visual is enabled, it is shown once. Ordinary
prediction smoothing that the server did not correct remains quiet.
A disagreement event contains:
struct DisagreementEvent
{
    uint32_t eventId;


    EntityId affectedEntity;
    uint64_t serverTick;


    DisagreementType type;
    DisagreementSeverity severity;


    glm::vec3 predictedPosition;
    glm::vec3 authoritativePosition;


    std::string reasonCode;
};
Possible reasons:
attack_no_ammo
attack_cooldown
attack_invalid_origin
movement_impossible_velocity
movement_world_collision
projectile_position_mismatch
projectile_collision_mismatch
damage_occluded
stale_request
duplicate_request
Debug presentation may include:
* Directional sphere effect.
* Text label.
* Sound.
* Console log.
* Prediction error magnitude.
* Request and entity IDs.
Do not rate-limit distinct server correction events. Deduplicate retransmission
of the same event ID so one correction creates one visible effect.


The disagreement display is an intentional player-facing feature as well as a
debug aid. Showing a clear reason such as `attack_no_ammo` helps players
understand why a predicted action did not happen and helps developers identify
the failing network/gameplay stage. The effect can make the server's
authoritative decision feel present, like a referee responding in real time.
Its presentation must not change authoritative gameplay state.

### Per-reason disagreement display controls

`config/networkingconfig.json` should provide a global visual switch and
independent Boolean switches for disagreement reasons. A reason switch controls
only its player-facing effect, text, and sound; server validation, state
correction, and structured diagnostics continue when its visual is off. For
example:

```json
"disagreement_visuals": {
  "enabled": true,
  "by_reason": {
    "position_correction": true,
    "attack_cooldown": false,
    "attack_no_ammo": true,
    "damage_rejected": true,
    "projectile_mismatch": true
  }
}
```

Each `by_reason` value is a Boolean. `enabled: false` hides every disagreement
visual; when enabled, each reason uses its own value, with an omitted reason
following the global value until an explicit default is selected. The reason
keys must map to stable server reason codes rather than fragile display text.
Position correction and rejected attacks are separate categories, so a player
can keep position corrections visible while hiding expected cooldown
rejections. This configuration is a desired schema; the current networking
config loader reads only `disagreement_visuals.enabled`, and position-correction
effects currently remain visible even when that switch is off. Per-reason
switches have not yet been implemented or runtime-verified.

### Exploratory mode idea: the server as a boss

The player proposes a mode where the server is represented as a powerful
entity, possibly alongside a Blender-authored camera/entity that flies around
placing blocks. The mode could let players intentionally enable or disable
simulated poor networking, with disagreement events contributing to damage
against that server entity. This is an exploratory theme, not a decided game
rule. It needs design work on what a disagreement means as a combat event, how
network conditions are controlled, and how the mode remains fair and
reproducible. Ordinary production disagreement effects remain diagnostic
presentation only; accidental packet loss, bugs, or real corrections must not
become boss damage without an explicit mode-owned, server-authoritative rule.

The directional sphere, reason label, sound, severity, and live tick/heartbeat
feedback are presentation choices that can be tuned after the event and
per-reason controls are defined.
________________


75. Diagnostics and structured logs
Every important network flow should be traceable by IDs. see debug spec 
Example:
[ATTACK REQUEST]
client=2 request=481 tick=1000 weapon=grenade_launcher


[ATTACK ACCEPT]
client=2 request=481 projectile=9821 serverTick=1002


[PROJECTILE CONFIRM]
client=2 request=481 projectile=9821 positionError=0.04


[EXPLOSION]
projectile=9821 explosion=15502 serverTick=1182


[DAMAGE]
explosion=15502 target=4 amount=80 health=20
Logs should include:
* Connection ID.
* Player ID.
* Packet sequence.
* Request ID.
* Entity ID.
* Client tick.
* Server tick.
* Result.
* Rejection reason.
* Prediction error.
* Ping.
* Packet loss when available.
________________


76. Protocol versioning
Every connection begins with protocol negotiation.
struct ProtocolHello
{
    uint32_t protocolVersion;
    uint32_t minimumCompatibleVersion;


    uint64_t gameplaySchemaHash;
    uint64_t contentManifestHash;
};
Incompatible clients receive a clear reason.
Example:
Unable to join:
Your game uses network protocol 16.
This server requires protocol 18.
Do not attempt to decode incompatible packet layouts silently.


76.1. Network and game verrsioning
Ok s
* 7 21 2026 1429 idk where to put this exactly 


________________


77. Packet safety
Every packet must be validated before use.
Validate:
* Packet size.
* Message type.
* Version.
* Entity IDs.
* Array lengths.
* String lengths.
* Numeric ranges.
* Finite vectors.
* Sequence numbers.
* Authentication.
* Rate limits.
* State eligibility.
Never trust a packet simply because it came from an established connection.
________________


78. Authentication and passwords
Do not place server passwords directly in visible process arguments such as:
mimita.exe --server --password password12345
Use:
* Secure in-process configuration.
* Prompted input.
* Protected configuration storage.
* Salted password verification.
* Temporary join proofs.
The server does not need to store a plaintext password.
The coordinator should not expose private access information publicly.
________________


79. Rate limiting
The server limits request rates.
Examples:
maximum input packets per second
maximum attack requests per second
maximum chat messages per interval
maximum join attempts
maximum invalid packets
maximum server commands
Weapon cooldown remains the gameplay rule.
Network rate limiting is a separate abuse and stability boundary.
A client sending thousands of duplicated attack requests must not consume unlimited server work.
________________


80. Timeouts and heartbeat
Gameplay connections track:
last packet received
last valid input received
last acknowledged server packet
round-trip time
connection state
Possible connection states:
enum class ConnectionState
{
    Disconnected,
    ResolvingCode,
    RequestingJoin,
    WaitingForJoinAccept,
    NatNegotiating,
    Connecting,
    Synchronizing,
    Connected,
    Reconnecting,
    DisconnectPending
};
A temporary packet gap does not immediately destroy the player session.
A sustained timeout begins reconnection handling.
________________


81. Ping calculation
Ping is measured using timestamps or sequence acknowledgements.
Use a smoothed round-trip estimate.
Track:
current RTT
smoothed RTT
jitter
packet loss estimate
Display understandable ping in the scoreboard.
Do not use one abnormal packet as the permanent ping value.
________________


82. Packet acknowledgement
Packets may include:
uint32_t localPacketSequence;
uint32_t latestRemotePacketSequence;
uint32_t acknowledgementBitfield;
The acknowledgement bitfield reports receipt of recent packets.
This supports:
* Packet-loss measurement.
* Reliable message retransmission.
* Bandwidth diagnostics.
* Congestion decisions.
* Snapshot baseline selection.
________________


83. Congestion awareness
7 28 2026 we r gonan need either a dedicated serve or fullt go to p2p connections bc the vps is the 1 server we have that does  that
* OK BUT I WANT TO DO FULL P2P NO SERVER NEEDED ok…
* I wnat to do that so that this game exists and runs and works no matter where u are what ur doing  whatever server connections exist  no deidacetd server
* But thats later, once we have deidcated servers , then we can work on doing pure p2p bc we understand how it works and its wokring 
The server should avoid blindly increasing outbound traffic when a client’s connection is overloaded.
Track:
* Sent bytes.
* Acknowledged bytes.
* Packet loss.
* Queue growth.
* RTT change.
* Retransmissions.
When congestion rises:
* Preserve critical reliable events.
* Reduce low-priority snapshot rate.
* Avoid building an indefinitely growing reliable queue.
* Disconnect with a clear reason if the connection cannot maintain minimum gameplay requirements.
________________


84. File responsibility boundaries
Todo 7 28 2026 idk if this is actual accurate? Need to confirm that this is actually sttructure in the repo cuz i didnt write this part i thoguht files just get kinda made or not made 
network-protocol.h
Does:
* Define packet and event types.
* Define protocol version.
* Define serialization-safe data structures.
Does not:
* Open sockets.
* Simulate gameplay.
* Apply damage.
* Render effects.
________________


network-transport.h
Does:
* Define transport interface.
* Send and receive byte packets.
* Expose connection events.
* Expose reliability channels.
Does not:
* Understand weapons.
* Validate movement.
* Spawn entities.
* Apply gameplay rules.
________________


udp-transport.cpp
Does:
* Implement UDP transport.
* Handle packet addressing.
* Handle packet sequence and acknowledgement support.
Does not:
* Know about players or projectiles.
* Process gameplay packets directly.
________________


ice-transport.cpp
Does:
* Perform ICE setup.
* Gather candidates.
* Establish direct or relayed transport.
* Report connection state.
Does not:
* Authenticate gameplay.
* Simulate the server.
* Apply player state.
________________


client-network-session.cpp
Does:
* Manage client connection state.
* Send input and requests.
* Receive snapshots and events.
* Maintain tick synchronization.
* Route messages to client systems.
Does not:
* Decide authoritative damage.
* Own server player state.
* Contain weapon-specific networking branches.
________________


server-network-session.cpp
Does:
* Manage connected clients.
* Authenticate packets.
* Queue inputs and requests.
* Build snapshots.
* Replicate reliable events.
* Track acknowledgements and connection health.
Does not:
* Contain all gameplay simulation.
* Render anything.
* Generate client prediction.
________________


client-prediction.cpp
Does:
* Store input history.
* Simulate predicted state.
* Reconcile authoritative snapshots.
* Replay unacknowledged input.
* Track prediction errors.
Does not:
* Send raw socket packets.
* Decide confirmed death.
* Modify authoritative server state.
________________


server-validation.cpp
Does:
* Validate generic requests.
* Check state eligibility.
* Check timing and plausibility.
* Return accepted or rejected result.
Does not:
* Play effects.
* Render UI.
* Implement transport protocols.
________________


snapshot-system.cpp
Does:
* Select relevant entities.
* Build snapshots.
* Encode authoritative state.
* Apply frequency and priority rules.
Does not:
* Simulate entities.
* Apply damage.
* Read player input.
________________


network-reconciliation.cpp
Does:
* Compare predicted and authoritative state.
* Classify correction severity.
* Produce corrected state.
* Record disagreement events.
Does not:
* Decide server authority.
* Perform weapon-specific behavior.
* Open network connections.
________________


server-history.cpp
Does:
* Record recent authoritative states.
* Retrieve state by server tick.
* Support rewind validation.
* Expire old history.
Does not:
* Render replays.
* Permanently store full matches.
* Accept client claims without validation.
________________


85. Main architectural prohibitions
Do not create separate gameplay implementations for:
local
online
host
client
dedicated server
replay
Do not create weapon-specific networking systems.
Do not make rendering frame rate control gameplay timing.
Do not make snapshot transmission rate control simulation rate.
Do not trust client damage, health, death, or score.
Do not replace smooth simulated projectile motion with raw packet positions.
Do not use current server state when historical tick state is required.
Do not resend one button press as unlimited new requests.
Do not spawn duplicate effects when prediction becomes confirmation.
Do not let old-life packets affect a newly respawned player.
Do not expose IP addresses in normal UI.
Do not require port forwarding.
________________


86. Final target model
CLIENT
60 Hz fixed simulation
captures input
predicts movement
predicts attacks
predicts projectiles
predicts local effects
sends intent and requests
receives snapshots and events
reconciles to authority
renders at any FPS


SERVER
60 Hz fixed simulation
receives input and requests
validates them
simulates authoritative movement
simulates authoritative projectiles
applies damage and knockback
owns health, death, score, and match
sends snapshots at selected rates
sends critical events immediately


NETWORK
does not run gameplay
moves commands, requests, snapshots, and events
uses different channels and sending rates
handles sequencing, acknowledgement, reliability, ICE, and relay


SHARED GAMEPLAY SYSTEMS
are called by both client and server
use the same definitions
use the same fixed delta time
do not know whether they are local or online
do not decide network authority internally
The central rule is:
Both client and server simulate at 60 Hz.


They do not need to send every simulated tick.


The client predicts immediately.


The server owns the final result.
Snapshots correct simulation; they do not replace simulation.

### Actor identity in authoritative damage

Every player or NPC attack must reach the shared authoritative damage owner
with the attacker's real actor ID, actor kind, and team. NPC-to-player damage
must not be sent through a player-only path with attacker ID `0`; the server
must use the real NPC team for friendly-fire checks. With friendly fire off,
block damage only when both actor teams are known and equal. An NPC on the
opposing team can damage a player, and a same-team NPC remains blocked.

The `server.damage.applied` and `server.damage.rejected` journal events must
carry attacker ID/type/team and target ID/team so a rejected hit can be traced
to the responsible actor and policy decision.

## Contact authority (2026-10-29)

All hitscan, projectile, explosion, melee, deathball, and weapon-collision
contact now has one target contract:

- `docs/specs/networking/contact-authority.md`

The normative rule is one geometry query -> one `ContactCandidate` -> one shared
validation/damage resolver -> `applyActorDamage`. Weapon-specific code owns only
how geometry is found. It does not own final health, death, team policy, rewind
policy, duplicate policy, or a second damage formula.

Melee move-set identity is content-hash based. Process-local revision counters
are diagnostic only. A melee contact claim must send the per-target render tick
used for the hit, not `latestServerTick`.

The server and client journals are separate. A scenario journal is owned by one
client and records what that client observed plus server events it received.
The server writes its own audit journal. They are linked by run, server, and
client IDs, never silently merged.
### Weapon prediction accuracy target (2026-11-19)

- At least `99.99%` of eligible client-predicted damaging contacts must be
  accepted with the same target and exact total damage across the full
  supported RTT range. There is no lower accuracy target for higher RTT.
- Measure across NPC/NPC, NPC/player, player/NPC, and player/player for every
  configured weapon and supported network profile, not just melee or one
  favorable latency sample.
- Use the denominator and predeclared exclusions in
  [`contact-authority.md`](contact-authority.md#accuracy-targets-2026-10-29).
- Investigate every mismatch to its first divergent stage even when the
  aggregate rate remains above target.
- Late plausible contacts are accepted inside the bounded history/tolerance
  window. Only impossible, invalid, stale, duplicate, team-blocked, or
  wall-blocked contacts reject.
- There is no low artificial damage cap. `combat.max_authoritative_damage` is a
  representation/safety bound; weapon/action configuration owns gameplay damage.
### Authoritative server view (2026-10-29)

The `server_view [0|1]` client command enables the network debug overlay and the
authoritative-position ghost. While enabled, the overlay renders raw server
target positions and suppresses the local predicted capsule/replica capsules, so
the observer can compare the client view with the server view. This is
presentation-only and does not change gameplay or authority.

## World destruction authority (2026-10-30)

**Current status (2026-10-31): disabled by default** through
`config/destructible-world.json` `world.enabled: false`. The authority and
replication rules below are the re-enable contract. Actor damage, projectile
replication, and physical props continue normally. See
`docs/specs/destructible-world/destructible-world.md` section 72.

World-geometry destruction is a separate target contract from actor damage.
Actor-victim damage remains owned by `contact-authority.md`. World destruction is
owned by `docs/specs/destructible-world/destructible-world.md` section 71.

Normative rules:

- The server is authoritative for map-geometry cuts and fracture results.
- Clients replicate causes, not meshes. No map mesh or generated vertex list is
  sent for a cut.
- A cut cause carries target identity, ordered cut id, cutter shape, center,
  direction, radius, length, material, source identity, tick, and prediction key
  where applicable.
- The local shooter predicts immediately. The server validates and publishes the
  authoritative cause. Peers apply the same deterministic cut as soon as the
  cause arrives.
- Large cuts may show an immediate visual hole/decal and commit the
  collision/render geometry when the budgeted or asynchronous remesh completes.
  The authoritative cut result is identical; the immediate visual is only a
  latency bridge.
- Spawn, cut, and despawn order is reliable and ordered per target. A cut must
  not be applied before the target's spawn event.
- Match reset and map change despawn active map-derived entities and fragments;
  clients restore the authored map from the same data.
- If a client misses or rejects a cause, it must reconcile to the server's
  ordered cut history rather than inventing a divergent local history.

The 240 FPS and diagnostics requirements in the destructible-world spec apply to
the client receive/apply path as well as the server publisher.

## Vehicle authority and replication (2026-11-03)

The vehicle contract is owned by `docs/specs/vehicles/vehicles.md` section 14.
The networking rules that must not be duplicated or bypassed are:

- The server owns vehicle spawn/despawn, chassis motion, seat occupancy,
  drivetrain state, and the vehicle fixed tick.
- Reliable events create/remove vehicles and enter/exit seats.
- The chassis uses the existing physical-entity state replication. Vehicle
  visual state uses a compact unreliable packet at the established vehicle
  cadence.
- A seated actor's authoritative origin is the seat. Movement validation and
  correction bypass that actor while seated.
- Clients send the same vehicle actions through the shared input/action surface;
  they do not mutate server-owned vehicle state directly.
- Seated weapon use goes through the normal attack/contact authority. The
  vehicle path must not create a second muzzle, trace, damage, or knockback
  owner.
- A missing template or malformed vehicle spawn fails closed with a diagnostic;
  clients do not invent a fallback vehicle.

### Vehicle Arena car and ball prediction

Vehicle Arena builds on the vehicle authority above; it does not change the
server's ownership of vehicles, the physical ball, or match rules.

- The local driver predicts its own car control from sequenced input. Keep the
  input history needed to replay unacknowledged controls from an authoritative
  vehicle snapshot; reconcile the chassis and driving state to the server.
- A client may predict the immediate result of a local car-ball contact for
  responsiveness. Tag the prediction with enough stable identity to match the
  authoritative contact/result (vehicle, ball, and input/contact tick or
  sequence). The server simulates the contact in authoritative tick order and
  publishes the confirmed ball state and contact result.
- On confirmation, consume the matching prediction without applying its
  impulse a second time. On rejection or disagreement, restore/replay the
  affected prediction history from the authoritative state and correct the
  ball presentation. Do not allow local prediction to award goals or change
  score, phase, or reset state.
- When opposing cars contact the ball on the same or adjacent authoritative
  ticks (a contested 50/50), the server's ordered physical simulation decides
  the result. Both clients converge on that same ball state; neither client
  independently resolves a lasting winner.
- A confirmed goal and its reset are idempotent authoritative match events.
  Stale, duplicate, or reordered prediction/state packets cannot undo a goal,
  repeat a score, or restore pre-reset ball motion.
- For the first divergence, preserve the relevant input/contact identity,
  client prediction and server result, ball state before/after, tick, and
  correction magnitude through the bounded diagnostics contract in
  `docs/specs/debug-logging/debug-logging.md` and
  `docs/architecture/collision/collision.md`.

The Vehicle Arena mode rules and acceptance scenarios are owned by
`docs/specs/gamemodes/vehicle-arena.md`; this section owns prediction,
authority, ordering, and reconciliation.

## Coordinator unavailable during local hosting — 2026-11-05

A missing Wi-Fi connection or unreachable coordinator must not prevent a local
host from starting and joining its authoritative server. Show a clear
coordinator-unavailable notice and identify the room as local-only; do not imply
that remote players can discover or join it by room code until registration
succeeds. Keep the existing normal server/client protocol and background
registration behavior as the owner path.

## F3 server-Hz display request — 2026-11-05

The user requests the measured authoritative server simulation rate (Hz) in the
F3 debug overlay. Networking already identifies current server Hz as useful
diagnostic state. This request does not choose additional overlay metrics or
claim that the display has been implemented.

## Avatar identity and remote presentation direction — 2026-11-04

The user wants the selected actor/avatar to be what remote players see as well
as what the local player sees, with avatar choice and saved state behaving
consistently across clients and rejoin. Keep actor authority, avatar asset
resolution, and animation replication with their existing owners. The open
question about server/admin restrictions on avatar loading remains undecided.
## Roster identity and avatar authority

Every replicated match identity is assigned by the server roster. A recipient
specific packet must not fabricate or overwrite an identity slot to include a
recipient that is not in that roster. Round modes must either assign a joining
active player a valid team and role before publication or leave it explicitly
unassigned until the next permitted roster boundary. Team `255` means unknown;
clients must not render an unknown identity as a confirmed enemy.

Roster repair is selected from the active mode/round owner, not a legacy
configuration field that may be empty while another authored field enables
rounds. Once assigned, a role-forced avatar becomes the server's player avatar
identity and is carried in authoritative actor snapshots so every client
converges on the same presentation.

The server also owns the selected avatar identity. It resolves the active mode
and role policy before accepting an avatar manifest change. A mode may disable
live avatar changes, constrain choices to a curated allow-list, or leave the
policy unspecified to preserve existing behavior. Rejections must include the
requested avatar, actor, mode/role policy, and reason in the canonical journal.
Mode-level allow/deny rules still apply while a newly joined actor is waiting
for its role assignment; the lack of a role does not bypass the active mode's
avatar policy.
Identity/avatar transition events are emitted when the resolved values change;
full actor snapshots are emitted only on explicit inspection requests.

## Authoritative collaborative world editing — 2026-11-05

The map editor uses the existing authoritative server process; it does not
create a client-local multiplayer world. Each edit request identifies the
session/project, base project revision, operation ID, author account ID, target
object/property, and requested value. The host validates the author's named
editor capability, validates the target and value, assigns a monotonic accepted
sequence, applies the change to authoritative project state, and broadcasts
the accepted operation. Clients do not write the host's project files.

Independent-property edits can merge against the latest accepted revision.
Two edits to the same property produce a visible conflict requiring the author
to reapply against the new revision or discard the pending edit. The server
never silently accepts stale property state as if it were current. The owner
may grant/revoke capabilities for geometry, chunks/generation, NPCs, weapon
overrides, interactions, undo, and publishing.

Every accepted edit is retained in an ordered session history with a stable
operation identity. Clients acknowledge their last accepted sequence. A gap
requests replay; if replay history has expired, the host sends a complete
revisioned snapshot. Heartbeats detect a stale connection but cannot prove that
the client received a particular edit. Rate and size limits apply to requests
and snapshots so editor traffic cannot starve the authoritative 60 Hz
simulation.

An editor may undo their own latest accepted operation. The project owner may
undo any accepted operation. Undo/redo are new ordered operations and preserve
the original event history. Each client keeps a rolling temporary recovery copy
of the latest confirmed revision and pending local edits. After disconnect, it
may reconnect from the confirmed revision or branch into a fork. Clean host
shutdown persists the live state as a recoverable draft/version.

World generation uses the host-approved project/version, zone seed, and
generator version. Clients may predict/generate nearby visual chunks locally;
the host decides canonical chunk identity and all authoritative edits. If a
client's generator version differs, it must load the compatible package or
receive canonical chunk data before claiming agreement.

Required runtime evidence is one host and two clients: accepted edit visible to
both; denied capability; independent-property merge; same-property conflict;
undo; sequence gap replay; snapshot fallback; disconnect recovery; and
revision/hash agreement after reconnect. Use the multi-client dev-loop
workflow, preserving each process's journal and exact build identity.

## Loading and reconnecting presentation contract — 2026-11-07

An initial join or game/map synchronization is **Loading**, with the current stage and total elapsed time visible to the client, until local readiness is reached. Initial loading, a slow step, or a watchdog wait must not be labeled Reconnecting. **Reconnecting** is reserved for an established session that the connection-health owner has judged lost. A reconnect transition must cite the previously established session and the observed loss condition.

The client reports total loading elapsed time in seconds and milliseconds, the current step, and completed-step durations. Stage boundaries use the existing owners and monotonic clock. Each step uses its existing watchdog; when it expires, explain which step stalled and offer Retry or Cancel. Do not add an unrelated global timeout or restart the session merely because a stage is still loading.

Measure loading from the user's action to client-ready and measure each owned stage separately. The product target is to minimize avoidable waiting across the repository; 0.01 seconds (10 ms) is an ideal measurement target, not a guarantee or universal gate. Optimize only after evidence identifies the waiting step. Preserve server/client run identity and inspect both per-process journals when diagnosing transitions.

## Current loading/reconnect loop evidence — 2026-11-08

Status: `NEEDS RUNTIME`.

Observed sequence from the direct Payload/FunWorld3 client:

- The client loads the requested map and starts a direct connection.
- `network.reconnect.resource-probe` reports `connection_state=Connecting`, then
  `Disconnected`, with `disconnect_policy=connection-failure`.
- `join_request_sends=0`; the server reports `players=0` and `packetsIn=0`.
- The server is stalled at roughly 0.2 Hz with 19 NPCs.

Cause: the client is not reaching a real join handshake because the server is
not servicing the connection within the client's timeout. The visible
"Loading / Reconnecting attempt #0" loop is a symptom of that server stall, not
proof of a token or room-code bug.

Ideal fix order:

1. Restore the 60 Hz server path (navigator stall first).
2. Re-test the same join. If it now connects, the loop was a downstream symptom.
3. If it still fails, trace in order: join request send, room code, session
   token/reconnect token, map sync handshake, and snapshot arrival.
4. Do not reload the map on every reconnect attempt; map load is part of the
   initial join, not the retry loop.

Acceptance: one client joins once, completes map sync, remains connected, and
does not emit repeated `Reconnecting` transitions while the server is live.

## 2026-11-14 — Packet schema split and live evolution

This section is append-only. It explains why the packet schema will be split and
how networking grows live. Hot-reload authority remains
`docs/specs/hotreload/hotreload.md`, `hotness-contract.md`, `state-domains.md`,
and `status.md`.

### Why split

`src/network/packets.h` is currently one header: about 79 KB, 93 structs, 33
constants, included by 47 source files (29 network, 5 game, 4 combat, 3 host,
the rest engine/duel/gamemode/gui/procedural/terminal). Editing one packet
rebuilds every one of those files. That is header fanout, not runtime fanout.

Split by topic so a change builds only the files that need that topic:

```text
src/network/schema/packet-ids.h        stable IDs + tombstones (one owner)
src/network/schema/packet-header.h     magic/version/header
src/network/schema/packet-session.h    hello/join/reconnect/welcome
src/network/schema/packet-chat.h
src/network/schema/packet-input.h
src/network/schema/packet-combat.h
src/network/schema/packet-snapshot.h
src/network/schema/packet-avatar.h
src/network/schema/packet-vehicle.h
src/network/schema/packet-gamemode.h
src/network/schema/packet-terminal.h
src/network/schema/packet-replay.h
```

`packets.h` may remain temporarily as an umbrella include. Remove it from each
file once that file includes only its domain. Do not change existing packet
IDs; IDs are tombstones and are never reused.

### Live evolution

- **Add/remove a packet type:** add an ID and a domain header plus a handler;
  unchanged domains do not rebuild. Removed IDs stay reserved.
- **Add/remove a field:** bump that packet/domain schema version. New readers
  default missing fields; old readers skip unknown fields. The game generation
  owns the schema, so the host does not parse payloads.
- **Add an actor type** (for example a monster with different behavior): add a
  game-owned behavior source, its schema/registry entry, and any resident state
  domain. It becomes part of the next `game.dll`; no EXE rebuild and no rebuild
  of unrelated handlers.
- **Session/join/reconnect/error policy:** game-owned and hot; the resident host
  keeps sockets, framing, encryption, reliability mechanics, peer/session
  records, and timeouts.
- **Handlers:** game-owned and hot; the host routes opaque
  `{channel, typeId, bytes}` only.

This extends to anything networking-related. The dream is that packet types,
fields, handlers, actor behavior, and networking policy can be added, removed,
or extended by saving code and activating the next generation, with packet IDs
preserved as tombstones and migrations validated at activation.

### Automation

Generate the domain headers, struct sizes, and the ID/tombstone registry from a
schema file (for example `config/hot-reload/packet-schema.json`) with a Python
generator. Do not hand-maintain duplicate ID lists or size asserts.

### C++ version

A newer C++ standard does not remove include fanout in this build. C++20 modules
are not worth the current toolchain/ABI risk. Split headers, forward
declarations, and generated schemas are the safe way to reduce rebuild fanout.

### Proof

Packet migration and live evolution follow the hotness contract: path events,
strict no-fallback, shadow parity, canary, and rollback evidence. See
`docs/specs/hotreload/hotreload.md` and the generated
`build/hot-reload/status.json`.

## Live hot-server boundary (2026-11-14)

The dedicated server is hot. The current cold networking seam is only the
OS/socket/ICE primitive adapter: bind/listen, send/recv, UDP/ICE library,
framing/encryption primitive, and OS timers.

All networking behavior is hot game code:

- packet IDs, schemas, layouts, encode/decode;
- every packet handler and validation path;
- server loop/session orchestration, join, reconnect, disconnect, retry;
- session health, map sync, spawn authority, combat validation;
- lag compensation and historical-state sampling policy;
- snapshot policy, timeout, outage, and error behavior.

Resident state is not resident code. Session/player state may be host-owned;
the code that interprets it must still be replaceable. The server initially
uses the same whole-game `game.dll` as the client. A later server split is
allowed only after measured build/activation or isolation evidence justifies it.

The authoritative live-development contract is
`docs/specs/hotreload/hotreload.md` §11.

## Packet registry codegen (2026-11-16)

- `devscripts/packet_registry_codegen.py` parses every `PACKET_*` in
  `src/network/packets.h` and scans the actual inbound dispatch branches in
  `src/network/multiplayer-tick.cpp` and `src/network/server-packets.cpp`.
- It also scans active sources for packet references and combines them with
  `build/source-manifest.json` ownership. Unknown names remain `unknown`; the
  generator never invents a `resident` default.
- It generates `src/host/generated/packet-registry-v1.h` plus
  `config/hot-reload/packet-ledger.json`, including source file, line, owner,
  handler expression, and inbound/outbound classification.
- `config/hot-reload/packet-schema.json` is deprecated and ignored by the
  generator. Add or move packet handling in code, then run
  `python devscripts/packet_registry_codegen.py`; `--check` is the drift gate.

**`R-PACKET-GATE-01` — one generated packet-routing owner** (server inbound
gate, `isKnownPacketType`)
- The server accepts an inbound type only when the generated registry records a
  real dispatch branch for it (`serverInbound(type)`). A handwritten numeric
  range or name list is not a second routing authority.
- Good: a packet type present in the registry with a server dispatch branch
  reaches its handler; `packet_registry_codegen.py --check` passes.
- Bad: a type routed by the registry is dropped before dispatch by a separate
  list, or a tombstone/unhandled type is accepted.
- Evidence: `PACKET_SHOP_REQUEST` (87) was routed but absent from the
  hand-maintained allowlist, so the server dropped every shop request before
  the handler. `issue-8e6813073ea0`, `issue-f671d8d149fd`.

## Single authority and packet split (2026-11-14, normative)

All MiMITA networking code is hot and replaceable. Only external mechanisms are
cold: libjuice and its callbacks/threads, OS socket/WSA syscalls, OS timers, and
process/window/loader lifetime. Any file under `src/network/` that implements
MiMITA policy or protocol behavior belongs in `game.dll`, including the server
loop/session orchestration, ICE wrappers, join/reconnect/retry policy, snapshot
policy, movement validation, lag compensation, server browser, coordinator
client, and all packet handling.

### Networking hot/cold boundary (normative)

The resident host may own OS handles, callbacks, threads, timers, and opaque
agent handles. It must not own MiMITA protocol decisions, session decisions, or
peer policy. A resident source is not permission for resident behavior.

| Part | Owner | Hot or cold | Boundary |
|---|---|---|---|
| Packet IDs, schemas, encode/decode | `game.dll` | Hot | Schema changes validate and default at activation |
| Client/server packet handlers and validation | `game.dll` | Hot | Exactly one authoritative inbound path per role |
| Join, reconnect, session health, timeout, disconnect | `game.dll` | Hot | Consumes resident transport events |
| Room registration, room code, local-only status | `game.dll` | Hot | Coordinator transport remains a mechanism |
| Snapshot build, publish, apply, interpolation | `game.dll` | Hot | Resident only sends/receives bytes |
| Movement validation, lag compensation, rewind | `game.dll` | Hot | Fixed-tick and server authority preserved |
| Server session orchestration and server policy | `game.dll` | Hot | Accept/reject, player slots, peer lifecycle, send policy |
| ICE negotiation policy | `game.dll` | Hot | STUN/TURN choice, SDP, candidates, retry, timeout, state policy |
| ICE listener policy | `game.dll` | Hot | Pending-peer admission, expiry, publication, peer mapping |
| Server scheduler/pump | `resident` | Cold | Bind/listen, receive/send, sleep, timers, process lifetime |
| Raw socket/WSA syscalls | `resident` | Cold | Handle lifetime and non-blocking loops |
| libjuice agent/callbacks/thread | `resident` | Cold | External library; queues bounded raw events |
| Transport/session capability layout | `resident` | Cold | Versioned ABI; changes require an EXE build |
| ICE CLI probe and UDP echo diagnostics | tool | Cold | Not normal gameplay networking |

#### Diagnostic tool exclusion

`src/network/ice/ice-server.cpp` and `src/network/udp-echo.cpp` are development
and diagnostic tools. They are not production networking policy, not normal
client/server networking paths, and not Cutover-1 hotness evidence.

This means:

- They may remain cold or tool-owned in the source-owner map.
- A cold guard result for them is not a Cutover-1 networking gap.
- Their coldness must never justify keeping a production join, reconnect,
  ICE negotiation, listener, room, snapshot, or session decision resident.
- They must not be used as the only journal path for a live networking proof.
- If either path becomes user-facing or normal gameplay, it loses this
  exclusion and needs its own owner, specification, and hotness proof.
- A change to code linked into the EXE still requires an EXE build/restart even
  when the path is diagnostic.

A generation swap is an intentional transport event, not a disconnect. The
resident side keeps the socket, ICE agent, callback thread, and queued events.
The new generation reattaches by stable connection/session ID, drains pending
events, and continues the same room. It must not destroy a live agent merely
because the old game generation unloaded. The required journal evidence is
`network.hotswap.suspend`, `network.hotswap.resume`, generation activation in
the same PID, and no `Reconnecting` transition caused only by the swap.

The current source-owner map is implementation state, not a revision of this
boundary. If a source contains policy listed as hot above, it must be split or
moved; do not reclassify the policy as permanently cold to match the current
file boundary.

There is exactly one authoritative inbound path:

- Server: `MimitaNet::processServerPacket` owns every server packet type.
  `dispatchInboundMessage` must not contain a second packet switch. The 722
  `dispatchServerCommand` surface is separate and may remain.
- Client: `mpTick` -> `processPacket` owns every normal client packet type.
  `dispatchInboundMessage` is not a normal client path and must not be described
  as client packet coverage.

The old `client_dll = 12` ledger came from the compatibility dispatcher
overrides, not from real client coverage. A truthful ledger records direction,
server handler, client handler, probe handler, and coverage
(`handled`, `ignored`, `outbound_only`, `reserved`).

### Packet layout split

`src/network/packets.h` is an umbrella only. Packet IDs remain in the umbrella
until the generated `packet-ids.h` migration lands. Wire header and common
limits/enums live in:

- `src/network/schema/packet-header.h`
- `src/network/schema/packet-common.h`
- `src/network/schema/packet-input.h`
- `src/network/schema/packet-chat.h`
- `src/network/schema/packet-avatar.h`
- `src/network/schema/packet-session.h`
- `src/network/schema/packet-snapshot.h`
- `src/network/schema/packet-combat.h`
- `src/network/schema/packet-player.h`
- `src/network/schema/packet-gamemode.h`
- `src/network/schema/packet-physical.h`
- `src/network/schema/packet-vehicle.h`

`src/network/packets.h` remains an umbrella for those headers, packet IDs, and
the small set of still-unmoved structs. Domain headers preserve IDs, packing,
and field layouts. IDs are tombstones and are never reused. Field
changes bump the owning domain schema and provide documented defaults/migration
at activation. No packet behavior may depend on a cold resident duplicate.

Implementation note (2026-12-26, `issue-25f5d7eea1d8`). The generated/stable
packet IDs and tombstones now live in
`src/network/schema/packet-ids.h`; top-level session/player/combat structs live
in their domain headers (`packet-session.h`, `packet-player.h`,
`packet-combat.h`) and `validHeader` lives in `packet-header.h`.
`src/network/packets.h` is an umbrella with zero active compiler dependents
(measured 176 -> 0 in generation 1594); active consumers include only their
domain headers. Packet IDs, wire sizes, packing, and generated
`src/host/generated/packet-registry-v1.h` are unchanged (89 packets,
`packet_registry_codegen.py --check` passes). Runtime check: isolated run
`20261226_032041` joined and applied 6934 snapshots with 0 missed across
generation 1594 -> 1595. The measured graph and remaining floors are recorded
in `docs/architecture/headers/header-hygiene.md` (R-HEADER-USAGE-01) and the
issue.

## Server scheduler boundary (Option A)

For the server, "all networking hot" means all MiMITA networking behavior is
replaceable. The resident scheduler may still own the blocking receive, send,
sleep, socket lifetime, and worker/thread mechanism. The generation owns the
packet decisions and session behavior that consume those mechanisms.

This boundary is intentional and documented so "hot" is not claimed for the
OS loop. Moving the scheduler into the DLL is Option B and requires a measured
justification; it is not a prerequisite for adding/removing packet types,
fields, handlers, session policy, or ICE policy live.

## Existing owners and reuse map — initial join and packet regressions

| Responsibility | Existing owner to extend | Reuse contract |
|---|---|---|
| Client connect state and inbound packets | `mpTick` → `processPacket` in `src/network/multiplayer-tick.cpp` | Keep one authoritative client dispatch path. |
| Join-request generation and connection status | `src/network/multiplayer-tick.cpp`, `src/network/multiplayer-packets.cpp` | Preserve existing join token, retry, and UI state owners. |
| Server packet dispatch, join validation, acceptance/rejection | `MimitaNet::processServerPacket` in `src/network/server-packets.cpp` | Keep one authoritative server dispatch path and existing server-owned policy. |
| Packet IDs, ownership, direction, and dispatch drift | `devscripts/packet_registry_codegen.py`, `src/host/generated/packet-registry-v1.h`, `config/hot-reload/packet-ledger.json` | Extend the generated registry; do not maintain another handwritten packet list. |
| Connection trace and paired journals | `devscripts/network_trace.py`, canonical `events.jsonl`, dev-loop run manifest | Extend this trace and use the exact host/client journals; do not add a second logger. |
| Automated network validation | `devscripts/dev-profiles/networking-validation.json`, `devscripts/network_trace.py`, and root dev-loop `game_build.py` | Run focused trace and packet-registry regressions on every whole-game DLL build; runtime join proof still uses the pinned root dev-loop host/client path. |

### R-NET-JOIN-01 — Existing-server join reaches a proved outcome

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | every client join to an existing server over supported transports | `networking.md`; client `mpTick` → `processPacket`; server `MimitaNet::processServerPacket` | - | 2026-12-08 |

The join attempt MUST progress from client connect request through transport,
hello/join request, server receipt and validation, one explicit acceptance or
rejection, client receipt and application, required map readiness, and
authoritative spawn. A rejection MUST expose a stable reason. A missing stage
MUST be identified as the first missing event in the paired client/server
journals. The client MUST NOT remain indefinitely in the generic
`WaitJoinAccept` state: the existing initial-connect timeout
(`timeouts.connect_timeout_ms`) starts only after a server is ready to accept
joins. When the client launches a local child server, it MUST remain in the
`Creating room...` phase and MUST NOT dispatch a client connect request or
consume the connect timeout while that server is starting. Slow or incremental
terminal/startup output is progress, not a failed connection. Only an observed
child-process exit/startup failure or a timeout after
`network.server.local-gameplay-ready` may become a terminal connection error.
After readiness, a stalled acceptance stage must expose the first missing
event and offer its defined retry or cancel action.

Pending confirmed-damage presentation belongs to its connection session.
Leaving, replacing, or tearing down that session discards queued damage
presentation; no old damage event may be applied or flushed into the next
session. Authoritative health is recovered from the new session's snapshots.

Numbers: `timeouts.connect_timeout_ms` and existing retry limits in
`config/networkingconfig.json`; no additional unconfigured timeout is allowed.

Good events: ordered client/server join events from
[`network-event-contract.md`](network-event-contract.md), with matching
connection/attempt correlation; `network.client.first-packet.received`;
`network.client.join.accepted` or `network.client.join.rejected`;
`network.client.map.ready_sent` / `network.server.map.ready_received`;
`network.server.spawn.assigned` / `network.client.spawn.applied`.

Bad events: an acceptance send failure without a surfaced terminal result;
server receipt with no validation outcome; accepted server join without client
receipt/application; a stalled stage without its watchdog outcome; mismatched
run/build identity treated as a successful join; or repeated acceptance that
creates duplicate player sessions.

Falsifier: a pinned host/client run reaches the reported `WaitJoinAccept`
state without identifying the first absent or failed stage, or claims a
successful join without client map readiness and authoritative spawn.
Pending: `issue-91d829eed477`.

### R-NET-JOIN-STARTUP-01 — Server creation and playable join regression

The isolated dev-loop server-join regression MUST launch a real loopback
server and client from the same pinned artifact. The server must publish
`network.server.local-gameplay-ready` before client launch. The client must
accept the join, send map readiness, apply the authoritative spawn, and apply
an authoritative snapshot. The server must receive map readiness and assign
the spawn. Both processes must still be alive at the verdict. Startup exit,
missing events, rejection, or timeout fails the run and retains its journals
and startup output for diagnosis. A process launch or connected socket alone
cannot pass.

Good events are the readiness, join, map, spawn and snapshot events listed
above, from the run's own PIDs. Bad evidence is an early process exit,
process.crash, or missing stage. Run the regression on vehicle_match / rl_arena
to cover the reported startup failure. The existing isolated run controller
owns execution and cleanup.

Decision 2026-12-20, issue-84b3d602c5ba. Extend the existing isolated
controller with an opt-in join integrity profile. A log-only check could pass
without launching a client. A separate launcher would duplicate process
ownership. Verify that removing any required event or exiting either process
prevents an online verdict.

For a Community Browser hosted launch, the GUI must obtain the current
host journal identity through the process environment. The game DLL's
StructuredLogger is a forwarding bridge and does not own the journal path.
Launch the child with a distinct server journal and the same run ID, then
restore the parent's environment. Fail launch if the host journal path is
unavailable or the server journal directory cannot be created. The
`network.gui-server.launch` event must name both journals and the server
instance. A browser-path regression must observe that instance's readiness
and the playable join stages. A direct-connect run alone does not cover this
launch path.

Decision 2026-12-20, issue-84b3d602c5ba. Browser launch events contained empty
journal paths because the game logger bridge has a separate, uninitialized
singleton. Read the host-exported Win32 environment identity for the child
launch and preserve the parent values. Reading the bridge getter cannot
identify the resident journal.

Run against the current published artifact from the repository root.

```powershell
python devscripts/dev-loop.py --start-test-run --test-headless --test-profile server-join-regression --test-launch-mode 83
```

An online result records `join_integrity` in the run manifest. Stop that
isolated run with `--stop-test-run <run-id>` after inspection. A failed
startup is cleaned up automatically and retains its manifest and journal.

### R-NET-JOIN-NOTICE-01 — Public-server notice joins the existing path

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | new public room notice, K/click JOIN, server readiness | `server-browser.cpp`, `notifications.cpp`, `engine-tick.cpp`, `gui-main.cpp`, `server-ice.cpp`, `coordinator-server/server.js` | - | 2026-12-27 |

A newly listed public room MAY produce one concise instant-text notice with
host, server name, mode, map, player count, lock/full/incompatibility state and
one JOIN action. The notice MUST carry a stable `notice_id` and its action MUST
be attached to the rendered notification; queued notice text alone is not an
action. `K` activates only the most recently rendered, still-actionable JOIN
notice. Terminal, chat, focused GUI text, map-editor text, password popup and
pause-menu input MUST NOT trigger or be stolen by JOIN; a visible JOIN action
owns K before the update prompt's K-dismiss. Click and K MUST enter the same
shared pending-connect queue as browser joining, without a second join transport
or duplicate ICE/connect request. Stale, withdrawn, full, incompatible, own-room
or initial-snapshot rooms MUST NOT be joinable from the notice. Servers MUST be
listed only after their ICE listener is published and coordinator-ready; full
and protocol/schema incompatibility are rejected before SDP exchange where
metadata proves them, with server capacity still final. Failures MUST terminate
with a specific reason and clean disconnected state; terminal errors MUST NOT
retry with backoff. Successful joins MUST prove server registration, map
readiness, authoritative spawn and first post-spawn snapshot; runtime
`build_id`/`run_id` differences remain non-blocking warnings. Discord announces
only ready, opted-in rooms once, with optional role mention and explicit
`allowed_mentions`, never on `/ice/host` before readiness.

Good events: `network.server.joinable`, `network.server-announcement.queued`,
`ui.server-notice.displayed`, `ui.server-notice.activated`,
`network.client.connect.requested`, `network.server.player.registered`,
`network.client.map.ready_sent`, `network.client.spawn.applied`,
`network.client.join.playable`, `network.server-announcement.withdrawn`,
`network.client.join.failed`, `network.client.join.cancelled`. Existing
`network.client.join.accepted/rejected` and server join/map/spawn events remain.
Bad events: actionless/duplicate notice, hidden/stale K activation, K stolen from
text, duplicate connect for one notice, wrong room, accepted without server
registration/map/spawn/playable, indefinite retry, premature listing/Discord.

Decision 2026-12-27, `issue-5d4d90ca6366`: reuse the existing pending-connect and
coordinator/ICE path; share one queue owner with the browser; preserve text input
and make K/click join at least as fast as browser join. Context
`ctx-ccad8e0d014d`.

### Packet coverage and automatic validation

Every active packet ID in the generated registry MUST have explicit coverage
status for its applicable direction and stages: encode/size contract (or a
documented raw-transport exception), outbound producer/send, inbound receive,
dispatch, validation, state application, and positive plus malformed/rejected
input. Intentionally ignored, outbound-only, reserved, and transport-owned
entries MUST carry a specific status and reason rather than appearing as
uncovered success. A packet ID with unknown owner, direction, or applicable
stage fails the coverage gate.

Networking validation MUST combine the packet registry drift check and focused
trace/registry regression checks with real host/client runtime scenarios for initial
join, rejection, map readiness, spawn, reconnect, and the networking behavior
affected by the change. Every root whole-game DLL attempt MUST run
`devscripts/quality/test_network_trace.py` and
`devscripts/quality/test_packet_registry_codegen.py`; the packet registry drift
check is also a build gate. This catches networking compiler-input changes
without relying on a path filter. These tests do not prove every packet's
runtime handler. Results MUST distinguish static coverage, isolated packet proof, real
transport/runtime proof, and human review. A synthetic packet check MUST NOT
claim the real join passed. An unexercised scenario is `NOT_COVERED`, never
`PASS`.

The existing `network_trace.py` remains the connection trace owner and MUST
report, for each pinned attempt, the first missing or rejected stage, both
journal paths, and the run/build/generation identities. Events are transitions
or bounded aggregates under the rate contract in
`network-event-contract.md`; packet coverage MUST NOT add unbounded per-packet
logging.

The exhaustive per-packet matrix remains required. A registry entry or a passing
trace test is not proof of encode/send/receive/dispatch/validation/application
and malformed-input coverage. Each unexercised packet stage remains
`NOT_COVERED` until its own check is implemented and run.

Decision log: 2026-12-08 — preserve the user's requirement that a client-created
server and every networking change receive regression coverage. Use the
authoritative packet registry, dispatch paths, event contract, trace tool, and
dev-loop profile as the single owners. Cover every packet with explicit,
reasoned status and applicable path checks; prove user-visible joins with real
paired host/client runs. Rationale: registry classification alone does not
prove encode through application, and synthetic tests cannot prove a real join.
The live startup trace identified one concrete ordering defect: the local
client connect started before server readiness. Defer that connect until the
existing `network.server.local-gameplay-ready` event while retaining the
visible `Creating room...` phase. On session teardown, clear client-side
confirmed-damage presentation queues before they can cross into a new session.
Context: `ctx-94ed6c2c9cd2`, `ctx-3fe5816ad506`; `issue-91d829eed477`.

## Decision log

### 2026-11-30 — Preserve legal attack requests across server tick backlog

Decision: distinct attack requests that were legal at their validated action
time must remain queued for the next authoritative simulation opportunity when
packet processing falls behind. Resolve them in validated action-time order,
deduplicate retries by request identity, evaluate cooldown against the
validated action time, and explicitly report queue delay/depth and requests
that exceed retained history. Keep damage and effects inside authoritative
simulation phases; bound queue capacity and per-tick work. Queueing is input
preservation and does not claim to restore 60 Hz throughput. Cooldowns remain
simulation-time based, not wall-clock based.

Rationale: the user's packet-550/20-Hz example describes discrete actions
arriving while the server is still processing older work. Treating packet
processing time as action time can make a late legal shot look like a cooldown
violation; unbounded catch-up can instead create burst work and stale history.
The existing `Weapon request ordering under server load` contract already
requires bounded, idempotent, action-time-ordered handling.

Evidence/context: `ctx-1fa3164447e1`; `issue-058f36d86d25`; live run
`20261201_021044` (server journal showed measured tick work over 16.67 ms under
99 NPCs). In the same run, client request 356 was rejected by the server's
cooldown 3.55 seconds after request 351 had been accepted; the server tick
advanced only 23 ticks in that interval. See issue evidence for the exact
journal events. This confirms the wall-clock extension.

### 2026-12-01 — Expire cooldowns on validated client action ticks

Decision: weapon cooldowns expire in the player's persistent, validated 60 Hz
client-action tick domain, not wall-clock time or the slower global server-world
tick. If 45 validated client action ticks pass while only 15 server ticks pass,
the next shot is ready and waits in the bounded request queue for authoritative
processing. Keep `clientActionTick` separate from
`AttackRequestPacket.clientSimulationTick`, which remains the rendered
server-world tick used for lag compensation. Preserve request identity across
queueing and retries; queueing does not make an overloaded server simulate
faster.

Rationale: the user confirmed the player's cooldown should be ready after 45
client ticks even when the world advances only 15 ticks, so shots do not
disappear because the server is behind. An explicit client action clock lets
the server preserve order without confusing action time, target rewind time,
and packet-processing time.

Evidence/context: `ctx-68391de4cf18`; `ctx-beeb76e8616c`;
`issue-058f36d86d25`; live run `20261201_021044`.

### 2026-12-05 — Persist collision and position-correction regression coverage

Decision: the Horde performance goal also requires a persistent, pinned,
visible-runtime regression for player-to-NPC contact that bounces or pushes the
player toward a wall, NPC containment beside closed blocks, and authoritative
versus replicated position agreement. Record every fixed tick in the
human-recorded scenario path, reuse existing containment and server-disagreement
events, and fail on actor penetration, stuck recovery loops, stale replicated
state, or repeated large position corrections. Prove the check rejects
controlled failure mutations before relying on it for future candidates.

Rationale: the user reports repeatedly becoming stuck in a wall after running
into an NPC and bouncing off, with many position errors, and asks for a durable
test whose future passes provide high confidence. A passing scenario supports
only its tested route, geometry, workload, and network conditions; the requested
99.99% is not a statistical guarantee without a defined sample plan.

Evidence/context: `ctx-8ac42aa2d330`; `issue-d9a6456bcf78`;
`docs/specs/dev-loop/scenario-input-recording.md`;
`docs/regressions/collisions/npc-wall-containment-REG-2026-11-03.md`.

## Threading boundary — 2026-12-06

Socket receive/parse and snapshot serialize/send MAY run off the main thread.
They MUST NOT mutate authoritative simulation state directly.

- An inbound packet MUST carry its tick/sequence and be applied exactly once, in
  deterministic tick order, on the sim thread.
- A worker that parses a packet MUST produce an immutable result for the sim
  thread to validate and apply; it MUST NOT write shared game state.
- Outbound snapshot serialization MAY read a published immutable snapshot; it
  MUST NOT read live mutable state while the sim thread is mutating it.
- Off-thread networking MUST NOT change the event envelope, ordering rules, or
  the evidence in `network-event-contract.md`.

Decision log: 2026-12-06 — network receive/send may be off-thread, but ordered
authoritative apply stays on the sim thread. Rationale: remove socket work from
the client frame and server tick without breaking determinism. Context:
`ctx-9bb848f71f7c`, `ctx-a3f94c7c9b85`.

## Chunked Luau snapshot reassembly — 2027-01-01 (issue-968b4a30abcf)

`PACKET_LUAU_SNAPSHOT` carries several independent snapshot kinds (client
project, interactions, world labels, motion policy, map vote, tool visuals,
session state, weapon definitions) over the reliable gameplay queue. Chunk
reassembly is per snapshot identity `(snapshotKind, eventSessionId, revision,
contentHash, totalBytes)`; different kinds MUST NOT cancel each other when
their chunks interleave. Within one kind, a newer identity may supersede an
older incomplete one with `luau.snapshot.superseded`, but completion is based
on unique byte coverage, not the sum of received chunk lengths: duplicate or
overlapping chunks are ignored/idempotent and never advance completion early
or corrupt the payload. A completed payload is applied only after its
`mapConfigContentHash` matches the advertised content hash; mismatch emits
`luau.snapshot.rejected` without applying. Reassembly state is bounded per
kind (one active incomplete snapshot per kind) and reset on reconnect/new
session. Good events: `luau.snapshot.received` + owner apply event
(`luau.remote_project.received`, `luau.map_vote.received`, ...), with no
`luau.snapshot.rejected`/`superseded` under normal late join or reconnect.
Bad events: interleaved kinds dropping an incomplete snapshot, duplicate
chunks causing early hash mismatch, or a late-joining/reconnecting client
missing the client project snapshot.
