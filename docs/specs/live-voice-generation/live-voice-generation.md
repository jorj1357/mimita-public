# Live Voice Generation

**Purpose:** specify editable text-to-speech voices for character dialogue,
gameplay lines, and creator projects.
**Audience:** audio, animation, dialogue, accessibility, replay, and moderation
contributors.
**Status:** DRAFT — target contract; runtime, voice source, and licensing review
pending.
**Does not:** replace live voice chat, grant permission to imitate a real
person, or require a network service for ordinary gameplay.

## Product goal

Players and creators can write text and have an in-game character speak it.
The generated line can play as spatial character audio and can optionally
appear as readable text above the character. Dialogue is editable and reusable
in replay and video projects.

## Authoring and playback

- Enter text in the in-game dialogue or creator interface.
- Choose an available voice preset and supported delivery controls such as
  speed, pitch, pause, emphasis, whisper, and emotion.
- Preview the line before adding it to an authored sequence or playing it.
- Choose whether the line is audible, displayed above the speaker, included in
  subtitles, or some combination of those outputs.
- Bind authored lines to an existing actor or animation event where needed.
- Record enough identity and timing information for replay and export to
  reproduce the line through the normal audio path.

Voice presets may describe qualities such as calm, nervous, angry, fearful,
soldier-like, or whispering. They must not imply endorsement, ownership, or
permission to impersonate a real person. Voice sources and licenses must be
documented before distribution.

### Editable preset library

The first usable library contains at least ten distinct, editable presets:

| Stable preset id | Starting style |
|---|---|
| `voice_neutral` | clear, natural middle range |
| `voice_bright` | high, bright tone |
| `voice_deep` | low, resonant tone |
| `voice_boy` | fictional boy-like character voice style |
| `voice_girl` | fictional girl-like character voice style |
| `voice_feminine` | feminine-presenting fictional character style |
| `voice_masculine` | masculine-presenting fictional character style |
| `voice_whisper` | quiet breathy whisper |
| `voice_shout` | projected yelling without clipping |
| `voice_creepy` | eerie, controlled character delivery |
| `voice_warm` | warm conversational/narrator delivery |

These are starting presets, not locked voices. Each preset can be renamed and
edited through supported controls for pitch, speed, volume, pauses, emphasis,
breathiness, rasp, and delivery/emotion. Save/reopen preserves the preset ID,
revision, values, and preview. All presets are labeled as fictional character
styles; `boy`, `girl`, `feminine`, and `masculine` do not claim the generated
voice is a real person or a specific person's age.

### Evidence contract

Good events, emitted on user action or generation completion:

| Event | Required fields | Proves |
|---|---|---|
| `voice.preset.created` / `.saved` | `preset_id`, `revision`, `content_hash`, `style_tags`, `provider_id` | Presets are editable, versioned project data |
| `voice.line.generated` | `actor_id`, `preset_id`, `preset_revision`, `text_hash`, `audio_hash`, `duration_ms`, `provider_id`, `result` | The chosen actor received a generated line with identifiable timing |
| `voice.line.played` | `actor_id`, `line_id`, `audio_hash`, `start_tick`, `duration_ms`, `caption_enabled` | Actor audio and optional caption use the shared playback path |
| `voice.line.exported` | `line_id`, `audio_hash`, `replay_id`, `export_job_id`, `start_ms`, `duration_ms` | Voice identity and timing survive replay/video export |

Bad events:

| Event | Required fields | Proves |
|---|---|---|
| `voice.generation.failed` | `actor_id`, `preset_id`, `text_hash`, `provider_id`, `reason` | Failure is explicit; text/caption remains available |
| `voice.preset.load.failed` | `preset_id`, `revision`, `reason`, `fallback_result` | The prior valid preset or text-only fallback remains usable |
| `voice.provider.unavailable` | `provider_id`, `offline`, `reason` | No silent upload or unrelated voice substitution occurred |
| `voice.audio.underrun` | `actor_id`, `line_id`, `buffer_ms`, `underrun_ms` | Speech playback timing failure is measurable |

Accuracy indicators:

- Ten or more stable presets load and remain independently editable; changing
  one preset does not alter another preset or an existing rendered line.
- Preview and actor playback use matching preset revision and audio hash.
- Generation failure never removes the source text or disables captions.
- The same actor line has matching audio hash and start timing in the replay
  journal and rendered video timeline within one audio buffer quantum.
- Voice generation and playback do not stall the game thread; frame/tick and
  audio-underrun results are recorded in the integrated workload.

## Runtime and privacy

The voice-generation interface is provider-neutral so platform-supported
on-device voices can be used where available. Generated text and audio stay
local by default. A future remote provider requires explicit user selection,
clear disclosure of what text is sent, and a separate privacy review.

If no compatible voice is available, keep the authored text usable as
subtitles and report that speech generation is unavailable. Do not block
gameplay or replay editing.

Generated lines use the shared audio routing and replay behavior. They do not
enter proximity voice chat unless the user deliberately chooses a supported
share action.

## Accessibility

Generated speech must have a text equivalent. Above-head text is optional,
readable at adjustable scale, and can be disabled independently of audio.
Provide volume and mute controls through the shared audio categories.

## Acceptance scenarios

1. Write a line, select a preset, preview it, and play it through an actor.
2. Disable speech but retain captions, then hide above-head text while keeping
   subtitles in the creator preview.
3. Save a line in a replay or video project and confirm timing and audio survive
   reopening and export.
4. Run without network access and verify that local text and any available
   local voice remain usable.
5. Create or edit all ten starting presets, save and reopen them, and verify
   each has a distinct configuration/hash and editable pitch/speed/delivery.
6. Have a player, NPC, and another supported actor speak arbitrary authored
   text with different presets; verify spatial audio and above-head text work
   together and can be independently disabled.
7. Exercise unsupported text/audio conditions and provider loss; the game
   continues, caption text survives, and no remote request occurs unless the
   user explicitly selected a disclosed remote provider.

## Related specifications

- [Video Editor](../creator-tools/video-editor.md)
- [Replay](../replay/replay.md)
- [Voice chat](../ingame-chat/voice-chat.md)
- [Accessibility and portability](../../architecture/accessibility/accessibility.md)
