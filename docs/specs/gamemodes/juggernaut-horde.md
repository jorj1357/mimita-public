# Juggernaut Horde

**Purpose:** define the roster, round rules, reward feedback, NPC combat, and
acceptance requirements unique to Horde.
**Audience:** gameplay, NPC, networking, presentation, and mode contributors.
**Does not:** create separate actor, weapon, damage, or round-lifecycle systems.


`jugger_horde` is a separate selectable mode. It fills the normal
Juggernaut Fighter team to its current 96-actor capacity and fields four
Juggernauts. Humans join Fighters; NPCs fill open Fighter slots and all four
Juggernaut slots. A Fighter respawns on the next fixed update after death;
a dead Juggernaut stays out until the next match. Each Juggernaut kill of a
Fighter restores 10% of the Juggernaut's role maximum HP, capped at maximum,
for both human and NPC Juggernauts. Fighter kills grant no kill healing.

Fighters win when every Juggernaut is eliminated. Juggernauts win if at least
one survives until the authoritative active-match deadline at 300 seconds,
which is 18,000 ticks at 60 Hz. Elimination is evaluated before timeout on
the same tick, so a final Juggernaut death on the deadline wins for Fighters.
Horde Fighters reuse the Juggernaut Fighter role and actor preset: fast
`retrograd_fast` movement and forced 100-degree FOV. Juggernauts reuse the
Juggernaut mode role and `juggernaut_arcade` preset: `juggernaut` movement and
forced 50-degree FOV.
The mode reuses the shared team roster, actor lifecycle, kill credit, health,
and results owners. Team respawn delay, team kill-heal percentage, and a
configured timeout winner are general mode data rather than Horde-only logic.
The match HUD shows the authoritative time remaining at the top, starting at
`5:00` and counting down to `0:00`. Every match uses the shared visible
`3 → 2 → 1 → GO!` countdown. Results name the winning team, then the next
intermission and countdown start automatically. This cycle repeats indefinitely.

### Horde presentation and reward feedback

Horde uses the shared presentation settings declared for Juggernaut mode: damage numbers and hit effects off; world impacts, blood, killfeed, ragdolls, and hit flinch on; hit markers and hit sounds off; friendly outlines off; enemy outlines red at 25% opacity. Existing effect scales remain unchanged. `presentation.gold_reward_popup: true` shows the ordinary NPC reward popup; the authoritative reward remains +0 gold and +10 XP.

### NPC teams and combat proof

The human is a Fighter. Fighter NPCs target only Juggernaut actors, and Juggernaut NPCs target only Fighter actors. Friendly fire remains off. For any failure, inspect the same run's server and client `events.jsonl` from roster/team assignment through target selection, attack gate, firing, confirmed damage, and client receipt. A build or target-selection event alone does not prove the attack or damage worked.

### Networked Juggernaut LMG hit-regression case

Run the reported Juggernaut LMG scenario against a visible Fighter NPC under
both normal server tick rate and controlled server slowdown. Pin and log the
player's actual team and role: the current Horde config has
`juggernauts.players: false`, while the live report describes the player as a
Juggernaut and the cited run's server policy event reports attacker team 1.
Verify that assignment path before interpreting hit rules; this networking
case does not change the roster/team contract. Correlate
each local shot, predicted target/hit point, request ID, client action tick,
rendered server-world tick, input sequence, server queue receipt, cooldown
decision, hit-volume trace, damage application, and client reconciliation.

Use each weapon's configured fire interval in client action ticks. The
Juggernaut LMG currently has `fire_delay: 0.08` seconds, so its interval is
computed from that config (currently 5 ticks at 60 Hz). A shot at or after that
validated action interval waits in the queue for the next authoritative
simulation opportunity; slower world/packet-processing ticks alone must not
cause a cooldown reject. The separate 0.75-second case (45 client ticks while
15 server ticks pass) is the shared networking-spec example and applies to any
weapon with that configured delay, including the rocket launcher.

The current live LMG events cannot establish whether the request was ready in
client action time because the local event logs `mpContext.tick` (per-update
count), not the fixed client 60 Hz action tick, and the attack packet does not
carry the latter yet. Add that field and correlation before classifying the
specific sample as a false cooldown rejection. For a direct claim against a
living, visible NPC, any server rejection names its first validation gate and
the exact target pose/tick; a cooldown result is not presented as a hit miss.
Accepted claims apply damage once and the client must reconcile to that same
result. A genuine miss or invalid claim has a specific geometric or authority
reason.

Acceptance requires zero backlog-only cooldown rejects, zero silent or
unclassified predicted-hit rollbacks, exactly one terminal server outcome per
request (or an explicitly pending/retryable queue state), and matching target
health deltas for accepted hits. Record measured server Hz, action tick gap,
queue depth/age, RTT/jitter, weapon/config revision, actor teams/generations,
and both pinned journals. Queueing does not substitute for the server 60 Hz
performance target.

Related contracts: `../networking/networking.md` (validated client action tick
and request queue), `../networking/contact-authority.md` (claim reason and
damage agreement), and `../networking/visible-hit-volumes.md` (shared pose
trace). Issues: `issue-058f36d86d25` (cooldown queue) and
`issue-7451c3a8f6bb` (predicted-hit reconciliation). Current evidence in run
`20261201_021044` confirms a cooldown rejection presented as `HIT REJECTED`;
the separate `HIT MISS` event remains unclassified until request-correlated
evidence is captured.

### Smooth loading and performance acceptance

Initial joining is shown as Loading with the current loading step and total elapsed time (seconds and milliseconds) until the client is ready. Reconnecting is shown only after an established connection is actually lost. Each stage reports its duration and uses its existing watchdog; a stall names the stage and offers Retry or Cancel. The ideal target is 0.01 seconds (10 ms), measured per stage and improved toward; it is not a universal pass/fail limit. Horde investigations record server tick cost, NPC work, client frame time, snapshot age, and connection-state transitions in the same run before assigning a slowdown cause.
