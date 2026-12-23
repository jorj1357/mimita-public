# RPG creative authoring slices continuation handoff 5

## Identity

- Agent: `rpg-creative-cont` (continuation activation; prior handoff `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-4-handoff.md`)
- Date: 2026-12-22 UTC
- Branch: `codex/creative-studio`, shared dirty checkout `C:\mimita-v9`
- Latest published generation: `1513`
- DLL: `build/game/generation-1513/game-g1513.dll`, SHA-256 `585a72a4c3b321e0174f1156bff5ecca8b480677c3fb821dfe3624750bede559`
- Final changelog: `docs/changelog/2026-12-22/20261222_2230-rpg-creative-remote-npc-assigned-animation.md` (validated)

## Proven this activation

- **Slice 9 remaining live remote NPC assigned-clip playback (gen1513 run `20261222_222427`, 3 processes server PID 15620 / client-01 PID 19556 / client-02 PID 19512, all stopped cleanly).**
  - New standalone clip `remote_probe_wave` was created/saved/reloaded inside the engine on gen1511 via `mapeditor_create remote_anim_editor_probe`, `anim_editor 1`, `anim_new remote_probe_wave 60 1`, `anim_part leftArm`, `anim_scrub 30`, `anim_nudge rotation z 60`, `anim_save`, `anim_reload`. Events: `anim.editor.clip.created` (standalone true, duration 60, loop true, parts 6), `anim.editor.override.saved` (`content_hash` `a922068c4bda0a7cbeae5a4e4fcb99561df4b4c2b8bb7d1fdc9d1e7d8c60eae3`), `anim.editor.reloaded` (`found=true`, `standalone=true`). Saved override SHA-256 `A922068C4BDA0A7CBEAE5A4E4FCB99561DF4B4C2B8BB7D1FDC9D1E7D8C60EAE3`.
  - Remote replication implemented through the existing reserved snapshot wire byte (`vipReserved`, same 187-byte `CompactEntityData`) carrying the map `npc_presets` index (`255` none); client resolves that preset through the already-delivered authoritative map config. No new packet/header wire layout was added; no `packet-snapshot.h`/`player.h` header edit remains.
  - Server emits `npc.template.registry-synced` once per map session (`preset_count=1`) after syncing map `npc_presets` into `MimitaNpcTemplate`, spawns authored actor with high ID `1073741824` (`0x40000000` namespace), emits `npc.template.spawned` (`animation=remote_probe_wave`), `map-editor.actor.playtest.spawned` (`npc_id=1073741824`, avatar `abusivegirl3`, `behavior_profile=idle`), `server.npc.admitted`.
  - Server contact pose also applied `remote_probe_wave` (`contact_actor_1073741824`, ticks 1..47).
  - Both clients bound same actor ID `1073741824` avatar `abusivegirl3` and both emitted `anim.state.changed` with `assigned_clip=remote_probe_wave` and `anim.override.applied` for `actor=RemoteAnimProbe`, `avatar=abusivegirl3`, `clip=remote_probe_wave`, `parts=6`:
    - client-01: 14 applied events, first `clip_tick=6.0` then 1.0.
    - client-02: 8 applied events, `clip_tick=2.0`/`1.0`; first applied at t=44.77 after delayed lazy avatar mesh load.
  - Zero `anim.editor.clip_missing` in the gen1513 run. Persisted measurement report: `logs/2026-12-22/20261222_222427/remote_anim_probe_metrics.md` (`anim.override.applied` 50 rows across all processes incl. server, clip_tick min 1/max 47, parts always 6; `client.npc.avatar.bind` 15; `npc.template.registry-synced` 1).
  - Temporary map preset/actor was injected into `config/maps/grasslands.json` for the proof; file restored byte-identically to SHA-256 `C2220E664D02D1A9899B049EF55B954F14E58565B48FC6874550B3A8F06D2440`. Test clip override and empty `abusivegirl3` override dir were deleted; override root restored to `abusiveboy`, `monsternormal`, `README.md`. Local WorldProjects `remote_anim_editor_probe` remains outside repo.
- **Actor preview camera framing (gen1513 run `20261222_222703`, stopped cleanly).** Reopened `slice8_preview_probe`, selected `actor_9f9e989303db6884c34313430febe2b9`; `map-editor.actor.preview.rendered` reported `juggernautv1`, `cosmetic_count=6`, `model_loaded=true`, `part_count=6`, `animation=juggernaut_idle`. `agent.input key f down/up` emitted `map-editor.camera.focus` with `center=[12.1897,-70.6973,5.0046]`, `radius_m=0.5`, `distance_m=1.5`, `camera_pos=[12.1897,-69.2201,4.7441]` (camera 1.5 m on -Y side facing actor). Preview continued rendering after focus.
- **Debugging runs that shaped fixes:** `20261222_221406` gen1511 proved snapshot preset index/client decode but exposed missing dedicated-server template registry (round-reset flipped avatar `abusivegirl3`→`goblin`, `clip_missing`); `20261222_221819`/`20261222_221952` gen1512 proved template sync preserved appearance but exposed low authored actor ID `100` colliding with RPG/TDM roster/reset actor IDs; gen1513 high-ID namespace resolved both.

## Builds (root dev-loop only; postmortems read and appended to issue-848a5ba01470)

- Failed pre-compile attempt `game-dll-20261222T215817910739Z-4c8972` (request `build-request-8829159a32bc`): stale `config/hot-reload/packet-ledger.json`; fixed by `python devscripts/packet_registry_codegen.py` (`packets=89`, `--check` ok).
- Gen1511 request `build-request-ae182bff1c35`, attempt `game-dll-20261222T220105799734Z-112465`: 668.989 s (compile 639.947 s, link 5.028 s, 91 compiled/701 skipped), DLL SHA-256 `c634fc233b2832d347eb0ce40dad149ff60333892a599700188e3b19b44eef83`; postmortem compile/queue wait dominated by header fanout (`player-avatar-animations.h`/`server.h`), RAM min 758 MB.
- Gen1512 request `build-request-7842faab1165`, attempt `game-dll-20261222T221648873138Z-4c94aa`: 35.205 s (compile 20.454 s, link 3.269 s, 2 compiled/790 skipped), DLL SHA-256 `05c372a1749ce38de54b40198e17005aa15744134677d4a40b4bc228f86f990c`.
- Gen1513 request `build-request-8f27e6c1d2f7`, attempt `game-dll-20261222T222307137605Z-f71372`: 34.952 s (compile 20.443 s, link 3.683 s), DLL SHA-256 `585a72a4c3b321e0174f1156bff5ecca8b480677c3fb821dfe3624750bede559`.
- Post-build verifier `check-dashboard-launch.py` dashboard launch RPC `JSONDecodeError` / `post_build_verification_failed` is separate verifier/dashboard noise; publication and DLL SHAs verified directly in `build/game/current.json` / `ready.json`.

## Remaining limitations / unproven

- **Visual screenshots unusable:** `agent.screenshot` captured the desktop foreground app (REAPER window), not the game window, because test run window placement remained `dashboard_pending`. Saved `.bmp`/`.png` in runs `20261222_222427` and `20261222_222703` are NOT valid game visual proof. Human visual acceptance of remote clip playback and actor preview remains unclaimed.
- Client-02 remote avatar lazy load took ~44.8 s and the test actor was often moved/respawned by RPG map goblin/round-reset pressure; both clients' events prove the same actor clip owner, but a cleaner stationary-arena two-client visual run (with real game window screenshots) remains desirable.
- Per-actor cosmetic overrides, limb hierarchy editing, rig/model origin editing beyond avatar-owned cosmetics/preset/position/yaw remain open.
- Animation Editor remains incomplete: timeline markers/retime, dense per-key selection, custom rig/joint authoring, and general property keyframes via existing `MimitaPropertyTrack`/`TimelineDocument` are open. Do not mark entire Animation Editor complete; runtime playback proof exists for a new clip on two clients, but human visual review is unclaimed.
- Slices 4–7 rendering/depth/transparent ordering/material opacity/X-ray/live transforms, nested folders/copy-paste/executable script attachments; Slice 13 project-authored GUI/HUD/shop two-client persistence; Slice 14 reusable Luau client cosmetic effects remain open/unproven.

## Changed files this activation

- `src/network/server.h`
- `src/network/snapshot-chunks.cpp`
- `src/network/server-npcs.cpp`
- `src/network/multiplayer-tick.cpp`
- `src/network/server-physical-contact-actors.cpp`
- `src/entities/player-avatar-animations.h`
- `src/entities/player-avatar-animations.cpp`
- `src/entities/player-animation.cpp`
- `src/entities/player.cpp`
- `config/hot-reload/packet-ledger.json` (regenerated by codegen)
- `docs/specs/animations/animations.md`
- `docs/specs/entity-editor/entity-editor.md`
- `docs/changelog/2026-12-22/20261222_2230-rpg-creative-remote-npc-assigned-animation.md`
- `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-5-handoff.md`

Preserve all pre-existing unrelated dirty files and previous activation edits in these paths (they contain earlier slice work not part of this activation). All active edit leases released or none held; no new headers edited beyond `player-avatar-animations.h` (fanout 27, measured). Own test runs all stopped cleanly (`20261222_221318`, `20261222_221406`, `20261222_221819`, `20261222_221952`, `20261222_222427`, `20261222_222703`); unrelated runs untouched. Build postmortem suggestion for future: keep new animation-side-table declarations out of broad headers (dedicated small header or out-of-line) to avoid repeat 27+ TU fanout.
