# issue-216e509afae2: Author NPC dialogue and emotions per actor preset

## Human report (verbatim, immutable)

> for rpg editor the thing where npcs per actor preset get chats that they say and emotions and stuff


## Agent suggestion

### 2026-12-03T18:15:56.381Z — survive-disasters-specs

Spec pass 2026-12-03: NPC actor chat/emotion contract written at docs/specs/npc-behavior/actor-chat-and-emotion.md. It defines config/actor-chat/<actor-preset-id>.json phrase sets, emotion buckets/decay, event tags (disaster.jason, actor.hit, ally.death, hazard.near), token grammar ({self}, {self_obj}, {you}, {them}, {group}, {count}, {disaster}, {feeling}, {actor}), server-authoritative speech events, NPC chat bubbles, mode opt-in, and rate limits. Existing owners: chat bubbles in src/gui/hud/chat-bubble.*, player chat packets in src/network/schema/packet-chat.h, dialogue override domain in docs/specs/world-projects/world-overrides.md. Implementation is left for the NPC/chat owner; this is the contract.
