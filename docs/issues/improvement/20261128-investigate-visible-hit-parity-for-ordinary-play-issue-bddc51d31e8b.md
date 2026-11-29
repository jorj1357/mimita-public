# issue-bddc51d31e8b: Investigate visible=hit parity for ordinary players and decide whether full ActorHitVolume extraction is needed

## Human report (verbatim, immutable)

> i think we have good what i see = waht i shoot right now but not totally sure so thats why it a issue


## User quote

### 2026-11-29T17:26:01.662Z — issue-intake

Via issue-intake; supports unspecified:

> We need to get rid of any like server disagreement issues about performance, I mean damage mismatch, like what I damage them with is what the server agrees I damage them with.

## Context

### 2026-11-29T17:27:50.410Z — issue-intake

reproduction: User reports hit/damage disagreement in playtest; exact weapon, target, mode, and paired journals unavailable.
expected_behavior: Client-visible/claimed contact and server-authoritative target, hit part, hit position, and applied damage reconcile or have an evidence-backed validation explanation.
acceptance: Paired pinned client/server journals correlate repeatable player and NPC hit claims with server decisions and damage outcome without unexplained mismatch.
paths: ['src/network/server-contact.cpp', 'src/network/server-damage.cpp', 'src/combat/weapon-fire-raycast.cpp', 'docs/specs/networking/visible-hit-volumes.md']
context_id: ctx-ca87f99c19c6
