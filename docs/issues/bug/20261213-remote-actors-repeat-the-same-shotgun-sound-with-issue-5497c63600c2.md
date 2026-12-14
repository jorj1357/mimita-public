# issue-5497c63600c2: Remote actors repeat the same shotgun sound without per-shot variation controls

## Human report (verbatim, immutable)

> how to maek it so  other clients/actors  sounds have retrugger too like or edit how others sounds like cuz hearing so much shotgun sounds  its  frustrating  we might need like multilpe  sounds for it idk


## User quote

### 2026-12-14T15:22:41.066Z — sound-and-npc-issue-intake

Via sound-and-npc-issue-intake; supports unspecified:

> also addd to npc beoming lua issue like npcs dont rotate their weapons consistently enough liek they keep using the smae shotgun over adn over

## Agent suggestion

### 2026-12-14T15:22:41.472Z — sound-and-npc-issue-intake

Follow-up requirement: provide a JSON-authored, auditable sound-variation configuration for remote actors so repeated weapon sounds (especially shotgun fire) can use controlled variation instead of replaying the same sound every time. Inventory current sound selection/trigger owners and editable JSON fields; specify each field, defaults/ranges, and prove every field is consumed at runtime. Acceptance should show remote-shot sound variation across repeated shots, preserve the local shooter sound path, and provide events or a bounded measurement that confirms the selected sound variant and its triggering behavior. User wording is preserved in the appended quote.

## User quote

### 2026-12-14T15:23:00.900Z — sound-and-npc-issue-intake

Via sound-and-npc-issue-intake; supports unspecified:

> canu make a issue that we needt om aek it so remote sounds from other ppl  get a json for their sounds like the shotugn sounds htey keep using`n`nalso addd to npc beoming lua issue like npcs dont rotate their weapons consistently enough liek they keep using the smae shotgun over adn over

## Agent suggestion

### 2026-12-14T15:23:01.576Z — sound-and-npc-issue-intake

Correction for quote routing: the appended weapon-rotation text refers to issue-b3d7a9a0efb8 (Lua NPC behavior) and issue-2b0780a4d20c (dedicated random-weapon TDM). This sound issue owns only the remote-sound JSON/shotgun variation request. The complete user message is preserved here to maintain verbatim intake.

## User quote

### 2026-12-14T15:23:15.995Z — sound-and-npc-issue-intake

Via sound-and-npc-issue-intake; supports unspecified:

> canu make a issue that we needt om aek it so remote sounds from other ppl  get a json for their sounds like the shotugn sounds htey keep using

also addd to npc beoming lua issue like npcs dont rotate their weapons consistently enough liek they keep using the smae shotgun over adn over

## Agent suggestion

### 2026-12-14T15:23:16.732Z — sound-and-npc-issue-intake

The exact user message is now appended as one verbatim quote. Earlier partial quote entries are retained by the append-only issue system; they should be read as intake context only. The weapon-rotation requirement belongs to issue-b3d7a9a0efb8 and its linked TDM slice issue-2b0780a4d20c.

## Agent suggestion

### 2026-12-14T15:33:20.261Z — remote-sound-cold-handoff

SCOPE CLARIFICATION FROM USER (supersedes the earlier broad variation proposal): keep this implementation slice small. The user wants the remote actor sound to be editable in each weapon JSON, with a per-weapon option controlling whether remote actors play it. For shotgun, the concrete desired clip window is start_seconds=0.01 and end_seconds=0.02, so the sound is short and less annoying. Multiple sound variants are not required for this slice; do not expand into a sound variation system unless the existing owner requires it. The exact remote field name/schema must be chosen after tracing the current parser and playback path, then documented and proven as a consumed JSON field.

COLD-AGENT START HERE: Read docs/ROUTER.md; docs/specs/weapons/weapons.md; docs/architecture/live-development/hot-audio-contract.md; this issue. Inspect config/weapons/shotgun/config.json, src/combat/weapon-json-config.cpp, src/combat/weapon-audio.cpp, and src/network/multiplayer-shots.cpp around the remote shotgun playback call (current source observation: lines 801-805 hard-code shotgunshoot). Trace whether WeaponDefinition sound.start_seconds/end_seconds already reach the remote playback command or are bypassed. Make the smallest fix so remote actor sound selection and clip offsets come from the weapon JSON; add/verify an explicit remote-play control/config path if needed. Do not change NPC weapon choice here; it belongs to Lua NPC issue issue-b3d7a9a0efb8 and its dedicated rotation mode issue-2b0780a4d20c.

ACCEPTANCE FOR THIS SLICE: (1) editing shotgun JSON to start_seconds=0.01/end_seconds=0.02 changes the clip heard for a remote shooter; runtime evidence identifies weapon, actor/shot, and applied offsets or resulting playback duration. (2) the remote-play option is demonstrably consumed: enabled plays configured remote audio; disabled suppresses that remote sound without suppressing the local shooter's own sound. (3) no hard-coded shotgun sound/offset bypass remains on the relevant remote playback path. (4) every new/changed JSON field is documented, validated, and covered by the project control/reference coverage checks. (5) pinned real two-client dev-loop evidence and human audible review confirm short remote playback and preserved local audio. Build evidence alone does not close the issue.

## Agent suggestion

### 2026-12-14T17:22:05.481Z — remote-audio-outcome-and-editor-scope

USER-VISIBLE OUTCOME / DEFINITION OF DONE (adds an audio-editor authoring work package):

Before: Remote NPC/player gunfire keeps replaying the same long shotgun sound, so listening to repeated shots is annoying and weapon audio is not meaningfully editable for remote actors.

After: Each weapon's JSON controls whether remote actors play its configured sound and which clip window is used. For the shotgun, setting start_seconds=0.01 and end_seconds=0.02 makes the remote shot use that short clip window. In MiMITA's in-game audio editor, a creator can clone the existing shotgun sound, combine/layer it with other sound(s), preview and trim the result, save it as a new sound asset, and choose that asset in shotgun JSON. The original sound remains unchanged. Multiple-shotgun variants are a useful outcome of this workflow, not a requirement to invent random variation logic in the remote playback code.

Implementation breakdown for the cold owner: (A) remote weapon JSON -> remote playback path, including enable/disable and clip offsets, proved in a pinned two-client run; (B) audio-editor asset workflow -> clone existing sound non-destructively, combine/layer sounds, preview, trim, save/reopen, and expose the resulting asset for weapon JSON selection, aligned with docs/specs/creator-tools/mimita-daw.md. Preserve local shooter sound behavior. Keep NPC weapon-selection/rotation entirely in issue-b3d7a9a0efb8 and issue-2b0780a4d20c. If audio editor and remote playback need separate implementation owners, create/link a complete child issue rather than quietly dropping either part; the parent outcome is done only when both work packages have evidence or a reviewed split records the dependency and ownership.

Falsifiable editor proof: clone/retain source hash; combine two chosen sources; preview and trim; save and reopen with identical output hash; JSON selects the saved result; two-client playback uses the configured remote asset and 0.01..0.02 second clip window; local sound still works. Record runtime/editor events and human listenability review. The editor workflow is a requested target, not a claim that it exists today.
