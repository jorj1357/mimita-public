# Creator Studio contract expansion — 2026-12-04

## Goal and branch

Continued the user-authorized integrated MiMITA Creator Studio goal on
`codex/creative-studio`. The requested outcome remains one in-game application
with replay-based video editing, a music DAW, editable actor speech, Luau
world/code editing, a sandwich-shop world, same-process live fixes, and measured
240 FPS/60 Hz acceptance.

## Contract changes

- Added the integrated Creator Studio contract and acceptance checklist in
  `docs/specs/creator-tools/creator-studio.md`.
- Expanded the video specification to require a validated 60-second export
  from at least three distinct replays, camera keyframes, text/image layers,
  independently transformed imported audio, fade-to-black, crossfade/mix,
  white flash, and full stream decode.
- Replaced the long-term-only DAW direction with a DRAFT product contract for
  audio imports, beat/piano-roll editing, rational 1..9999 BPM, sine/square
  generation, licensed samples, independent speed/pitch, WAV, and MP3 128 kbps
  CBR exports. The prior music chooser extension list is treated as a candidate
  matrix and content decoding is required; extension presence is not proof.
- Added the in-game code/world editor contract, safe project-scoped Luau editor
  automation, and a source owner/gap map for the sandwich-shop acceptance world.
- Extended the Luau contract with an isolated editor context, upstream Luau
  0.748 as the first dependency/build spike target, and minimum server-owned
  capabilities that route NPC movement, item/profile transactions, and speech
  through existing owners.
- Specified ten-plus editable fictional voice styles and actor/NPC TTS evidence.
  Updated actor-chat to carry optional preset/model identity and playback timing,
  with text-only behavior when a matching local provider is unavailable.
- Added canonical Creator Studio event/API domains and stable voice preset IDs;
  added Creator Studio rows to the hotness matrix and its entry in the router.
- Reconciled older RPG/shop/world-override wording: Luau product direction is
  user-selected; dependency, owner, sandbox, and signed shared-script controls
  remain in force.

## Evidence and limits

- Source audit found existing reusable owners for `WorldProjectStore`, map
  editing and its plain-data module API, NPC `NavigationRequest` to
  `NpcNavigator`, and RPG profile `setGold`/`setItem`. The source search did not
  establish a generic atomic ingredient/reward transaction or NPC speech
  runtime. These gaps are recorded in the code-editor spec and the umbrella
  issue `issue-5534074d9309`.
- Official upstream research: Luau `0.748` is the latest published release
  observed on 2026-12-04 and is MIT-licensed. Its sandbox guide and C API require
  embedder-owned isolation, interruption, and memory accounting. This is a
  candidate integration target, not a vendored or built dependency.
- `python devscripts/check-reference-coverage.py`: 28 vehicle-control
  references consumed, 0 known gaps, 0 missing, 0 no-proof. This unrelated
  declared domain does not prove Creator Studio behavior.
- Markdown links: 15 edited/routed documents checked, 0 missing. The full-file
  whitespace scan found 32 trailing-space lines in existing `rpg.md` text;
  `git diff --check` reports no new whitespace errors in this change.
- No C++ feature implementation, compiler run, build, or Creator Studio runtime
  acceptance was performed in this spec phase. The live MiMITA process pair
  discovered during intake belongs to another task and was left untouched.
  All video, DAW, TTS, code-editor, sandwich-world, live-reload, and performance
  behavior remains unproven.

## Next implementation sequence

1. Review the DRAFT contracts with the replay/export, audio, NPC/profile,
   networking, GUI, project, and hot-reload owners; resolve codec/provider and
   project-data decisions.
2. Complete the Luau source/build spike and sandbox acceptance through the root
   dev-loop approval protocol. Add the interpreter/editor capabilities to the
   replaceable game generation, not resident code.
3. Implement and prove the in-app code editor and sandwich-shop loop through
   existing navigation/profile/chat owners, adding only missing generic owner
   operations.
4. Implement the DAW, TTS, and multi-replay video editor in the same app; prove
   exports and actor playback with full-decode/listening evidence.
5. Exercise valid and invalid live fixes in one `mimita.exe` PID, last-good
   rollback, and the full measured 240 FPS/60 Hz integrated workload. Keep human
   visual, listening, and interaction review separate from build and journal
   evidence.

## Files touched in this spec pass

- `docs/ROUTER.md`
- `docs/architecture/naming/canonical-names.md`
- `docs/specs/creator-tools/creator-studio.md` (new)
- `docs/specs/creator-tools/code-editor.md` (new)
- `docs/specs/creator-tools/video-editor.md`
- `docs/specs/creator-tools/mimita-daw.md`
- `docs/specs/live-voice-generation/live-voice-generation.md`
- `docs/specs/mods/luau-scripting.md`
- `docs/specs/npc-behavior/actor-chat-and-emotion.md`
- `docs/specs/hotreload/hotness-matrix.md`
- `docs/specs/gamemodes/rpg-vertical-plan.md`
- `docs/specs/gamemodes/rpg.md`
- `docs/specs/creators/npc-dialogue-and-shop.md`
- `docs/specs/world-projects/world-overrides.md`
- `docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md`
