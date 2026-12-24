# Decision record: World opacity depth order and editor presentation fix

Issue: `issue-f687662085cb`. Rule: `R-WORLD-OPACITY-01`
(`docs/specs/visuals/visuals.md`).

## Decision record

- Problem and observed evidence. On the legacy rpg2012 working map, authored
  opaque/near-opaque blocks such as `block_1`, `block_0ced...`, and `block_283...`
  carry opacity `0.9972222447395325`. The renderer classified every batch with
  opacity/tint alpha below `0.999` as transparent, so those blocks skipped depth
  writes and were sorted by batch-center distance in the transparent pass. The
  blue `ps2v2`/`bluebrick1` geometry behind them therefore appeared through them
  near the camera (baseline run `20261223_212702`, gen1536, screenshot
  `logs/2026-12-23/20261223_212702/client-01/screenshots/280339-repro-blue-through-nearopaque.png`).
  In addition, the editor camera-proximity bypass was applied only in base-mesh
  submission, while `setUniforms()` re-enabled fade for other world-shader calls.
- Options considered. (1) Editing authored rpg2012 map opacity or colors:
  rejected because it mutates user data and leaves every other legacy/imported
  map broken. (2) Per-call-site editor fade overrides: rejected because other
  world-shader callers could re-enable camera fade while authoring. (3) Keeping
  the `< 0.999` threshold and changing transparent sorting: rejected because
  opaque geometry would still skip depth writes and blend ordering would remain
  distance-based. (4) Chosen: one shared opacity classifier with an 8-bit alpha
  tolerance (`alpha >= 1 - 1/255 = 0.996078...` is opaque, matching what an
  8-bit framebuffer can distinguish from full alpha), used by sorting, blend
  state, depth writes, and diagnostics; plus one centralized editor bypass in
  `setUniforms()` for every world-shader caller.
- Why this option: it matches rendered opacity to depth-write behavior at the
  single renderer owner, preserves genuinely transparent (`< 0.996078`)
  blending, and requires no authored-map changes.
- Falsifiable check: a foreground batch at authored opacity `0.997222...` in
  front of rear blue geometry must hide that rear geometry near and far; a
  foreground batch at opacity `0.5` must still blend rear geometry;
  selected/unselected and X-ray overlay states must not alter opaque world
  fill; and `world-render.draw-summary` must report `editor_view=true`,
  `camera_proximity_fade_enabled=false`, `near_opaque_opaque_batches` counting
  the near-opaque batch, and `depth_write_opaque=true` /
  `depth_write_transparent=false`.

## Changed files

| Path | Change |
| --- | --- |
| `src/render/render-world-mesh.cpp` | shared `kOpaqueAlphaThreshold` and `isTransparentWorldBatch()` classifier for sorting, blending, depth writes and summary counts; centralized `MapEditor::active()` proximity-fade and camera occlusion bypass in `setUniforms()`/renderer setup; extended `world-render.draw-summary` with editor view, fade/occlusion state, opacity threshold, opaque/transparent/near-opaque visible batch counts, and depth state |
| `docs/specs/visuals/visuals.md` | added `R-WORLD-OPACITY-01` behavior rule and decision log |
- No user working-map edits. The user's working map was left untouched
  (`C:\Users\guita\AppData\Local\Mimita\WorldProjects\rpg2012\working\map.json`,
  observed size 81524, 66 blocks, mtime `2026-12-23T21:34:04Z`); tests used a safe
  copy at `C:\Users\guita\AppData\Local\Temp\opencode\MimitaDepthProjects\rpg2012depthcopy`.

## Build evidence

- Game DLL: shared build request `build-request-323debd3f2b7`, attempt
  `game-dll-20261223T224109548703Z-2254b2`, published **generation 1542** at
  `2026-12-23T23:02:06.575Z`, DLL `build/game/generation-1542/game-g1542.dll`, SHA-256
  `71f8dc52a45eff1cf83d447ad3ae35985b99471716e562dab8743b21e293b352`. The build
  log confirmed `src/render/render-world-mesh.cpp` compiled successfully (37.7s).
- Gen1542 initially could not start an isolated server because the existing cold
  EXE still had the old `World`/`CollisionMeshCache` layout (startup crash in
  `vector<CollisionTriangle>::push_back`). The cold EXE was rebuilt and published
  at `2026-12-23T23:23:29.341033Z` (`bc65184ee52e7e58465d6947d68aa565752bc515247cfa7e70984de9860ada6b`,
  source revision matching gen1542 `0ce27154038a260fe72550f4eff27081176a3e8ae2fe86993316fa16e086f09c`).
  No compilers/build scripts were invoked by this agent; all builds were driven
  through the root dev-loop/build approval process.

## Runtime evidence

- Isolated run **`20261223_232704`** pinned to gen1542 and the matching cold EXE,
  profile `rpg-grasslands`, launch mode 82 (Map Editor), map
  `rpg2012depthtest` (safe-copy-derived test map; removed after testing).
  Run stopped via `dev-loop.py --stop-test-run 20261223_232704` (`stopped`,
  pids 1868, 8840).
- Journal: `logs/2026-12-23/20261223_232704/client-01/events.jsonl` (persisted
  measurement report:
  `logs/2026-12-23/20261223_232704/measure-events-depth-order.md`, 11
  `world-render.draw-summary` rows).
  Final summary (`render_revision=33`): `editor_view=true`,
  `camera_proximity_fade_enabled=false`, `camera_occlusion_enabled=false`,
  `opaque_alpha_threshold=0.9960784316062927`,
  `opaque_visible_batches=15`, `transparent_visible_batches=1`,
  `near_opaque_opaque_batches=3`, `depth_test_enabled=true`,
  `depth_write_opaque=true`, `depth_write_transparent=false`, `batch_count=26`.
- Framebuffer captures from that run (`client-01/screenshots/`):
  - `4465-postfix-repro-nearopaque.png`: foreground grass at opacity
    `0.9972222447395325` hides the deliberately transparent blue `ps2v2` block
    behind it near the camera; no blue block appears through the foreground.
  - `41532-final-nearopaque-bluewall-near2.png`: foreground grass at opacity
    `0.9972222447395325` hides an opaque `bluebrick1` wall behind it near the
    camera (camera position `[37.921, 2.1176, 54.820]`, direction toward guide
    `[37.921, 0.6404, 55.0805]`); only overlay wire outlines/text remain visible.
  - `43957-final-nearopaque-bluewall-far.png`: same near-opaque foreground and
    bluebrick wall after backing the camera away to `[37.921, 8.6034, 54.820]`;
    bluebrick wall fill remains hidden.
  - `17054-postfix-bluewall-transparent-blend.png`: foreground opacity lowered to
    `0.5`; rear geometry and player blend through as expected.
  - `21997-postfix-selected-wall.png` and `22036-postfix-xray-on-wall.png`:
    selecting the hidden `bluebrick1` wall and enabling global overlay X-ray
    (`overlay.xray.changed {"depth_tested": false, "xray": true}`, t=189.35s)
    exposes overlay wireframes but does not reveal the opaque world fill.
- Baseline comparison: gen1536 run `20261223_212702` reproduced the blue geometry
  appearing through the near-opaque foreground
  (`logs/2026-12-23/20261223_212702/client-01/screenshots/280339-repro-blue-through-nearopaque.png`),
  while an opaque `1.0` foreground hid it.

## Limitations

- The user's live rpg2012 working project was not rewritten or used as a test
  target; runtime verification used a safe copy and controlled foreground/rear
  geometry with the same legacy opacity values and blue materials.
- Human visual acceptance of the user's exact report camera scene on the original
  workspace was not performed; only isolated framebuffer verification was done.
- Build-friction/resource observations from shared build retries are tracked in
  existing build-friction issues and are not duplicated here.
