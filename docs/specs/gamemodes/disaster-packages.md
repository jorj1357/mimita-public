# Disaster content packages

**Status:** DRAFT — desired behavior. This document does not authorize a
download service or automatic asset execution.
**Purpose:** define the per-disaster folder, manifest, hashes, versions, live
addition, and client asset continuity for expandable disasters.
**Audience:** mode-pack, distribution, world-project, networking, assets, and
moderation contributors.
**Does not:** replace the general world-project/package contract; it
specializes it for a disaster catalog.

## Scope / does not

This spec owns:

- the disaster folder layout;
- `config.json` and `manifest.json` roles;
- SHA-256 content identity and version comparison;
- live addition/reload at a safe boundary;
- client missing/old asset behavior, backup, and fallback;
- the rule that assets are data, not executables.

It does not own:

- the general content-addressed blob store or world-project export/import
  ([world projects](../world-projects/world-projects.md));
- public publication, discovery, or moderation
  ([distribution](../distribution/distribution.md),
  [moderation](../moderation/moderation.md));
- the disaster primitive runtime ([disaster primitives](disaster-primitives.md)).

## Existing owners / reuse map

| Need | Existing owner |
|---|---|
| Content-addressed blobs, hashes, cache, project versions | `docs/specs/world-projects/world-projects.md`, `src/worldproject/*` |
| Map config snapshot / asset paths | `src/gamemode/map-config.*`, `src/network/server-gamemode.cpp` |
| Custom map snapshot broadcast | `serverBroadcastMapConfigSnapshot()` |
| Package/export validation | `src/worldproject/*` |
| Disaster catalog | `src/gamemode/mode-pack-registry.*`, this catalog |
| Disaster packages | none; this spec is the owner |

## Folder layout

Canonical layout:

```text
config/disasters/<catalog-id>/<disaster-id>/
    config.json
    manifest.json
    models/duck.glb
    audio/duck_tick.mp3
    audio/duck_explode.mp3
    textures/face.png
    decals/scorch.png
```

Models/textures are authored with the existing model/texture editor; sounds use
the audio asset owner. The package references them by relative path and hash. A
creator should not need Blender for a simple duck/face/blockout asset.

A simple disaster with no assets may use a single file:

```text
config/disasters/<catalog-id>/<disaster-id>.json
```

The folder form wins when both exist. The catalog id is the mode pack's
`disaster_catalog` value.

## `config.json`

The runtime definition. It must not contain a local absolute path.

```json
{
  "schema_version": 2,
  "id": "exploding_ducks",
  "name": "Exploding Ducks",
  "description": "Rubber ducks fall, tick, and explode.",
  "duration_seconds": 45,
  "tags": ["explosion", "falling", "comedy"],
  "assets": {
    "model": "models/duck.glb",
    "tick_sound": "audio/duck_tick.mp3",
    "explode_sound": "audio/duck_explode.mp3"
  },
  "primitives": [
    {
      "type": "spawn_model",
      "model": "models/duck.glb",
      "count": 20,
      "physics": "dynamic"
    },
    {
      "type": "timed_fuse",
      "source": "spawned",
      "fuse_seconds": 5,
      "tick_interval_end_seconds": 0.1,
      "tick_sound": "audio/duck_tick.mp3"
    },
    {
      "type": "area_damage",
      "source": "spawned",
      "radius_m": 4,
      "damage": 80
    }
  ],
  "reward": { "survive_points": 100 }
}
```

## `manifest.json`

The manifest is the content identity and validation record.

```json
{
  "schema_version": 1,
  "disaster_id": "exploding_ducks",
  "version": "1.2.0",
  "content_hash": "sha256:...",
  "files": [
    { "path": "models/duck.glb", "sha256": "...", "bytes": 123456 },
    { "path": "audio/duck_tick.mp3", "sha256": "...", "bytes": 4567 }
  ],
  "created_utc": "2026-12-03T00:00:00Z",
  "author": "",
  "license": "",
  "min_game_schema": 2
}
```

Rules:

- Every referenced file appears in `files` with its own SHA-256.
- `content_hash` is the hash of the canonical file list + config hash.
- The server verifies the manifest before loading the disaster.
- A missing/mismatched file rejects that disaster, not the catalog.
- No executable, DLL, script, or archive is a valid disaster asset.
- License/author fields are preserved for distribution.

## Version and live addition

- Adding a valid folder or file under the catalog is a live content addition.
- The registry scans at startup and on a timer/hot reload.
- A new disaster becomes selectable only at the next intermission boundary.
- Do not swap a disaster definition while its round is active.
- Updating a disaster creates a new content hash; the old folder is retained as
  a backup until the client/server has successfully used the new one.
- A malformed new version leaves the previous valid version usable.

## Client join and asset continuity

For built-in assets shipped with the build:

- no download is needed;
- the client loads them directly.

For server-added assets:

1. At join, the client receives the active mode's disaster catalog manifest:
   disaster ids, versions, content hashes, and file hashes.
2. The client compares each manifest to its local cache.
3. Missing or old files are fetched from the server's content-addressed asset
   source, verified by SHA-256, and written atomically.
4. The previous local version is moved to a backup path, not deleted.
5. The client shows one tip with the backup path and the new version.
6. If a file cannot be fetched or verified, the disaster uses the authored
   fallback; the round must not block.
7. If the server and client disagree on the active hash, the server wins and the
   client reports the mismatch once.

The actual transport may reuse the world-project/content-addressed blob path.
Do not add a second download protocol in the disaster code.

## Asset safety

- Only allow data formats: `.glb`, `.png`, `.jpg`, `.wav`, `.mp3`, `.opus`,
  `.json`, `.txt`.
- Enforce file size and total package limits.
- Reject path traversal, absolute paths, symlinks, executables, and unknown
  formats.
- Verify every hash before use.
- No asset may run code or write outside its cache directory.
- A server-provided asset is not trusted until its hash matches the manifest.

## Live edit flow

```text
creator saves config/assets
  -> manifest hash changes
  -> registry validates
  -> catalog revision increments
  -> next intermission: new version may be selected
  -> active clients receive manifest/hash notice
  -> missing assets fetch or fallback
```

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `disaster.package.loaded` | folder validated | `catalog`, `id`, `version`, `content_hash`, `files` | package is valid |
| `disaster.package.reloaded` | live addition/update | `catalog`, `id`, `from_hash`, `to_hash`, `revision` | live content changed |
| `disaster.package.missing_asset` | file absent | `id`, `path`, `expected_hash` | fallback path |
| `disaster.package.backup` | old version moved | `id`, `path`, `reason` | backup exists |
| `disaster.package.client_sync` | client verified files | `id`, `version`, `files`, `bytes` | client is current |
| `disaster.package.fallback` | client uses fallback | `id`, `asset`, `reason` | round is not blocked |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `disaster.package.invalid` | schema/hash/path failure | `id`, `path`, `reason` | package rejected |
| `disaster.package.hash_mismatch` | content mismatch | `id`, `path`, `expected`, `actual` | integrity failure |
| `disaster.package.unsafe_file` | executable/traversal | `id`, `path`, `reason` | security rejection |
| `disaster.package.over_budget` | size/count cap | `id`, `bytes`, `cap` | content rejected |
| `disaster.package.version_conflict` | client/server disagree | `id`, `client_hash`, `server_hash` | server wins |
| `disaster.package.sync_failed` | fetch/verify failed | `id`, `path`, `reason` | fallback used |

### Accuracy indicators

- Every loaded file matches its manifest hash.
- A missing asset never stalls a round.
- A bad package never removes the last valid version.
- Client and server agree on the active hash before the disaster starts.
- Backup exists before the new version is used.
- No unsafe file type passes validation.

## Failure modes

- Missing manifest: fall back to `config.json` + computed hashes for local
  development; mark the package local-only.
- Bad file: reject the new version, keep the old.
- Client offline: use cache/fallback; never block the round.
- Server asset source unavailable: use built-in/fallback assets.
- Hash mismatch: quarantine the file, report, do not execute/render it.
- Package too large: reject before transfer.

## Acceptance

1. Add a folder with `config.json`, `manifest.json`, and one GLB; it loads live
   and is selectable next intermission.
2. A bad hash rejects only that package; the previous version still works.
3. A client missing the GLB fetches/verifies it, backs up the old file, and
   shows the backup path.
4. A client that cannot fetch uses the fallback and the round still runs.
5. An executable or path-traversal file is rejected.
6. Updating a package does not change an active round.
7. A JSON-only disaster with no assets works without a manifest.
8. The mode loop never stalls on content.

## Open decisions

- Whether the first implementation supports client download at all, or only
  built-in assets plus folder-validated local content.
- The exact package size/count caps.
- Whether the manifest lives inside `config.json` or a separate file (this spec
  prefers separate).
- How the server advertises the asset source.
- Whether the creator can sign a package.
- How old versions are cleaned up after a retention window.

## Related specifications

- [Survive the Disasters](survive-the-disasters.md)
- [Mode packs](mode-packs.md)
- [Disaster primitives](disaster-primitives.md)
- [World projects](../world-projects/world-projects.md)
- [Distribution](../distribution/distribution.md)
- [Model and texture editor](../creators/model-and-texture-editor.md)
- [Entity editor](../entity-editor/entity-editor.md)
- [Moderation](../moderation/moderation.md)

## Decision log

- 2026-12-03 — Canonical disaster folder is
  `config/disasters/<catalog>/<id>/config.json` with `manifest.json` and assets;
  JSON-only disasters are allowed; live additions apply at intermission; client
  missing/old assets fall back or fetch/verify with backup. Context
  `ctx-6914372d2adf`.
