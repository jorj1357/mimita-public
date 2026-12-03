# Actor chat and emotion

**Status:** DRAFT — cross-owner contract. Implementation is assigned to the NPC
and chat owners, not the Survive mode owner.
**Purpose:** let NPCs and bots speak short, authored, event-aware lines that all
clients see and hear consistently, driven by actor preset phrase files and a
per-actor emotion state.
**Audience:** NPC behavior, chat, GUI, audio, moderation, gamemode, and
networking contributors.
**Does not:** generate AI text at runtime, allow player-supplied NPC text, or
replace player chat/voice.

## Scope / does not

This spec owns:

- actor preset phrase files;
- per-actor emotion state;
- event tags that influence speech;
- server-authoritative line selection;
- NPC chat bubble/chat-line replication;
- rate limits and opt-in mode policy.

It does not own:

- player chat (`ingame-chat.md`);
- voice (`voice-chat.md`);
- moderation policy (`moderation.md`);
- animation/audio assets (their owners);
- arbitrary creator scripts (Luau is separate).

## Current state (facts)

- Player chat exists: `ChatMessageEventPacket`, `broadcastServerChatMessage`,
  chat history, and 3D chat bubbles.
- `ActorChatState` currently lives on `Player` and the bubble renderer consumes
  `Player` actors.
- There is no NPC chat state, no phrase data, and no emotion state.
- There is no runtime AI text generation.
- Modes can opt in through their mode data.
- The shared server notification path exists for server-wide messages, but actor
  speech is not a server-wide announcement; it belongs to one actor.

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Player chat packets | `src/network/schema/packet-chat.h`, `src/network/server-packet-chat.cpp` |
| Chat bubbles | `src/gui/hud/chat-bubble.*` (`ActorChatState`, `addChatMessage`, `renderChatBubbles`) |
| Chat history/window | `src/gui/hud/chat-history.*`, `chat-window.*` |
| Actor preset data | `config/actor-presets/*.json`, `src/config/*` |
| NPC identity/emotion hook | `ActorMatchDescriptor` / `ServerNpc` (no emotion field yet) |
| Server-to-all announcements | `docs/specs/networking/server-notifications.md` |
| Dialogue override domain | `docs/specs/world-projects/world-overrides.md` (`dialogue`) |
| Existing NPC dialogue/emotion issue | `issue-216e509afae2` |
| NPC speech/emotion runtime | none; this spec is the contract |

## Terms

- **Phrase set:** one authored JSON file per actor preset, with emotion buckets
  and event conditions.
- **Emotion:** a small numeric vector per actor (for example fear, anger,
  confidence) with decay and event gain.
- **Event tag:** a stable token such as `disaster.jason`, `actor.hit`,
  `ally.death`, `hazard.near`, `low_health`.
- **Speech event:** one server-authored line tied to an actor id.

## Data

```text
config/actor-chat/<actor-preset-id>.json
```

Example:

```json
{
  "schema_version": 1,
  "preset_id": "juggernaut_fighter",
  "emotion": {
    "fear": { "start": 0.0, "decay_per_second": 0.02, "max": 1.0 },
    "anger": { "start": 0.0, "decay_per_second": 0.02, "max": 1.0 },
    "confidence": { "start": 0.6, "decay_per_second": 0.01, "max": 1.0 }
  },
  "events": {
    "disaster.jason": { "fear": 0.45 },
    "actor.hit": { "fear": 0.12, "anger": 0.08 },
    "ally.death": { "fear": 0.20 },
    "survive.tick": { "confidence": 0.01 }
  },
  "buckets": {
    "calm": { "min_fear": 0.0, "max_fear": 0.3 },
    "afraid": { "min_fear": 0.3, "max_fear": 0.7 },
    "terrified": { "min_fear": 0.7, "max_fear": 1.0 }
  },
  "phrases": [
    {
      "bucket": "terrified",
      "tags": ["disaster.jason"],
      "weight": 10,
      "text": "{self} {feel} {disaster}. {group} are gone."
    },
    {
      "bucket": "afraid",
      "tags": ["hazard.near"],
      "weight": 5,
      "text": "{self_obj} do not like {them}."
    }
  ]
}
```

### Tokens

| Token | Meaning |
|---|---|
| `{self}` | I / we |
| `{self_obj}` | me / us |
| `{you}` | you |
| `{them}` | them |
| `{group}` | those two / those three / those four / those N |
| `{count}` | number |
| `{disaster}` | current disaster display name |
| `{feeling}` | current emotion word |
| `{actor}` | current target/nearest actor name |

Phrase selection filters by:

- actor preset phrase set;
- current emotion bucket;
- active event tags;
- mode opt-in;
- cooldown;
- weight.

The server selects the line. Clients never roll their own line.

## Emotion

- Every actor (human or NPC) may have emotion state.
- NPCs use it for speech and optional behavior presentation.
- Emotion updates on stable events, not every frame.
- Values are clamped and decay.
- Event application is bounded and rate-limited.
- Emotion is replicated only if a client-visible presentation needs it; speech
  events already carry the chosen line.

## Speech events

Add a bounded actor-speech packet/event:

```text
PACKET_ACTOR_SPEECH
    eventId, eventSessionId
    actorId
    serial
    emotionBucket
    text[192]
```

Rules:

- Reliable event delivery, deduplicated by `eventId`.
- `actorId` identifies the speaker; the client resolves the NPC/Player body.
- One active speech bubble per actor, up to 3 stacked.
- Chat history shows the line with the actor name.
- The server rate-limits: per actor cooldown, per mode budget, and a hard cap on
  concurrent speech.
- No speech during countdown unless the mode explicitly allows it.
- Sanitize text; authored data only.

## Mode opt-in

A mode opts in with data:

```json
"actor_chat": {
  "enabled": true,
  "max_lines_per_minute": 12,
  "per_actor_cooldown_seconds": 6,
  "allow_during_countdown": false
}
```

Modes that do not opt in get no NPC speech.

## Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `actor.chat.selected` | server picks a line | `actor`, `preset`, `bucket`, `tags`, `phrase_id` | selection is authored |
| `actor.chat.sent` | speech event broadcast | `actor`, `serial`, `text_bytes`, `recipients` | line went out |
| `actor.emotion.changed` | bucket change | `actor`, `fear`, `anger`, `confidence`, `reason` | emotion is event-driven |
| `actor.chat.rate_limited` | line suppressed | `actor`, `cooldown_left` | budget held |

## Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `actor.chat.no_phrase` | no valid phrase | `actor`, `preset`, `bucket`, `tags` | content gap |
| `actor.chat.too_long` | text exceeds field | `actor`, `bytes` | content validation failed |
| `actor.chat.duplicate` | same serial shown twice | `actor`, `serial` | dedup failed |
| `actor.chat.spam` | budget exceeded | `actor`, `lines`, `window` | rate limit missing |
| `actor.chat.bad_token` | unknown token | `actor`, `token` | data error |
| `actor.chat.unauthorized` | client-originated NPC line | `actor` | authority violation |

## Accuracy indicators

- Max configured lines per minute per actor and per mode.
- Zero duplicate bubbles for one speech event.
- Every displayed line resolves to an authored phrase id.
- No line exceeds the packet field.
- NPC speech text is identical on all clients.
- Chat does not run on the fixed tick beyond the bounded selection phase.

## Acceptance

1. A Jason-tagged disaster raises fear; a high-fear NPC says a terrified line
   from its preset phrase file.
2. All clients see the same line above the same actor.
3. A calm NPC says a calm line.
4. A mode without opt-in produces no NPC lines.
5. Rate limits suppress spam.
6. A bad phrase file is reported and skipped; the mode still runs.
7. No client can inject an NPC line.

## Open decisions

- Emotion dimensions: fear only, or fear/anger/confidence.
- Whether speech is text only or also has voice/audio.
- Whether humans get emotion-driven speech.
- Phrase localization.
- Whether NPC speech can be muted separately from player chat.
- Exact rate limits and mode budget.

## Ownership / handoff

- Primary implementation owner: NPC behavior + chat/UI.
- Mode owner supplies disaster/event tags and opt-in data.
- Networking owner supplies the bounded speech event.
- Moderation owner reviews text policy and mute controls.
- Audio owner only if voice/sound is added.

## Related specifications

- [NPC behavior](../npc-behavior/npc-behavior.md)
- [Actor presets](../actor-presets/actor-presets.md)
- [In-game chat](../ingame-chat/ingame-chat.md)
- [Server notifications](../networking/server-notifications.md)
- [Moderation](../moderation/moderation.md)
- [Survive the Disasters](../gamemodes/survive-the-disasters.md)

## Decision log

- 2026-12-03 — NPC chat/emotion is a separate NPC/chat workstream; modes opt in;
  phrase files are per actor preset; server selects and broadcasts lines.
  Context `ctx-6914372d2adf`.
